/*
 * proxy.cpp - human-like policy layer in front of a xiangqi engine
 *
 * Speaks UCCI to the GUI and UCCI or UCI to the backend. When the backend
 * reports several MultiPV candidates, the proxy re-selects among them with
 * persona sampling instead of always taking the engine's top move.
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "app.h"
#include "../vendor/eleeye-official/base/pipe.h"

#ifdef _WIN32
  #include <windows.h>
#else
  #include <unistd.h>
#endif

static void SleepMs(int nMs) {
#ifdef _WIN32
  Sleep(nMs);
#else
  usleep(nMs * 1000);
#endif
}

struct Cand {
  int mv;
  int vl;
  int nMpv;
};

static uint32_t g_dwSeed = 20261214;

static uint32_t NextRand(void) {
  g_dwSeed ^= g_dwSeed << 13;
  g_dwSeed ^= g_dwSeed >> 17;
  g_dwSeed ^= g_dwSeed << 5;
  return g_dwSeed;
}

// parse "multipv 3 ... score cp 25 ... pv h2e2" from one info line
static bool ParseInfo(const char *szLine, Cand &cand) {
  const char *lp, *lpPv;
  int nMpv = 0, vlScore = 0;
  char szMove[8];
  if (strncmp(szLine, "info ", 5) != 0) {
    return false;
  }
  lp = strstr(szLine, " multipv ");
  if (lp != NULL) {
    nMpv = atoi(lp + 9);
  } else {
    nMpv = 1;
  }
  lp = strstr(szLine, " score cp ");
  if (lp != NULL) {
    vlScore = atoi(lp + 10);
  } else {
    lp = strstr(szLine, " score ");
    if (lp != NULL) {
      vlScore = atoi(lp + 7);
    }
  }
  lpPv = strstr(szLine, " pv ");
  if (lpPv == NULL) {
    return false;
  }
  lpPv += 4;
  if (strlen(lpPv) < 4) {
    return false;
  }
  memcpy(szMove, lpPv, 4);
  szMove[4] = '\0';
  cand.mv = COORD_MOVE(*(uint32_t *) szMove);
  cand.vl = vlScore;
  cand.nMpv = nMpv;
  return cand.mv != 0;
}

static int PickFromCands(Cand *cands, int nCount) {
  int i, nBest, vlMax, nPick;
  double dSum, dW, dPick;
  const Persona &p = g_persona;
  if (nCount <= 0) {
    return 0;
  }
  if (nCount == 1 || p.nTemp <= 0) {
    nBest = 0;
    for (i = 1; i < nCount; i ++) {
      if (cands[i].vl > cands[nBest].vl) {
        nBest = i;
      }
    }
    return cands[nBest].mv;
  }
  if (p.nBlunder > 0 && (int) (NextRand() % 100) < p.nBlunder) {
    return cands[NextRand() % nCount].mv;
  }
  vlMax = cands[0].vl;
  for (i = 1; i < nCount; i ++) {
    if (cands[i].vl > vlMax) {
      vlMax = cands[i].vl;
    }
  }
  dSum = 0.0;
  for (i = 0; i < nCount; i ++) {
    dW = exp((double) (cands[i].vl - vlMax) / (6.0 + p.nTemp * 0.5));
    dSum += dW;
  }
  dPick = (double) (NextRand() % 1000000) / 1000000.0 * dSum;
  for (i = 0; i < nCount; i ++) {
    dW = exp((double) (cands[i].vl - vlMax) / (6.0 + p.nTemp * 0.5));
    dPick -= dW;
    if (dPick <= 0.0) {
      return cands[i].mv;
    }
  }
  nPick = cands[0].mv;
  return nPick;
}

static void TranslateOption(const char *szLine, char *szOut, bool bUci, bool &bHandled) {
  const char *lp;
  bHandled = false;
  szOut[0] = '\0';
  if (strncmp(szLine, "setoption ", 10) != 0) {
    return;
  }
  lp = szLine + 10;
  // our own options, consumed by the proxy
  if (strncmp(lp, "persona ", 8) == 0) {
    const Persona *q = PersonaFind(lp + 8);
    if (q != NULL) {
      PersonaSet(*q);
    }
    bHandled = true;
    return;
  }
  if (!bUci) {
    return;
  }
  if (strncmp(lp, "hashsize ", 9) == 0) {
    sprintf(szOut, "setoption name Hash value %s", lp + 9);
    return;
  }
  if (strncmp(lp, "threads ", 8) == 0) {
    sprintf(szOut, "setoption name Threads value %s", lp + 8);
    return;
  }
  if (strncmp(lp, "usebook ", 8) == 0 || strncmp(lp, "bookfiles ", 10) == 0) {
    bHandled = true;
    return;
  }
  bHandled = true;   // drop unknown UCCI-only options for a UCI backend
}

static void TranslateGo(const char *szLine, char *szOut, bool bUci) {
  const char *lpTime, *lpInc, *lpMoves;
  char szTime[32], szInc[32], szMoves[32];
  int i, j;
  strcpy(szOut, szLine);
  if (!bUci || strncmp(szLine, "go ", 3) != 0) {
    return;
  }
  lpTime = strstr(szLine, " time ");
  if (lpTime == NULL) {
    return;
  }
  i = 0;
  for (lpTime += 6; *lpTime != '\0' && *lpTime != ' ' && i < 31; lpTime ++) {
    szTime[i ++] = *lpTime;
  }
  szTime[i] = '\0';
  lpInc = strstr(szLine, " increment ");
  lpMoves = strstr(szLine, " movestogo ");
  szInc[0] = szMoves[0] = '\0';
  if (lpInc != NULL) {
    i = 0;
    for (lpInc += 11; *lpInc != '\0' && *lpInc != ' ' && i < 31; lpInc ++) {
      szInc[i ++] = *lpInc;
    }
    szInc[i] = '\0';
    sprintf(szOut, "go wtime %s btime %s winc %s binc %s", szTime, szTime, szInc, szInc);
  } else if (lpMoves != NULL) {
    i = 0;
    for (lpMoves += 11; *lpMoves != '\0' && *lpMoves != ' ' && i < 31; lpMoves ++) {
      szMoves[i ++] = *lpMoves;
    }
    szMoves[i] = '\0';
    sprintf(szOut, "go wtime %s btime %s movestogo %s", szTime, szTime, szMoves);
  } else {
    sprintf(szOut, "go wtime %s btime %s", szTime, szTime);
  }
  (void) j;
}

int RunProxy(int argc, char **argv) {
  PipeStruct console, engine;
  char szBackend[1024] = "";
  char szLine[LINE_INPUT_MAX_CHAR], szOut[LINE_INPUT_MAX_CHAR];
  bool bUci = false, bHandled;
  int i, nCount;
  Cand cands[64];
  const Persona *p = PersonaAt(0);

  for (i = 2; i < argc; i ++) {
    if (strcmp(argv[i], "--backend") == 0 && i + 1 < argc) {
      strncpy(szBackend, argv[++ i], sizeof(szBackend) - 1);
    } else if (strcmp(argv[i], "--proto") == 0 && i + 1 < argc) {
      bUci = (strcmp(argv[++ i], "uci") == 0);
    } else if (strcmp(argv[i], "--persona") == 0 && i + 1 < argc) {
      const Persona *q = PersonaFind(argv[++ i]);
      if (q != NULL) {
        p = q;
      }
    }
  }
  if (szBackend[0] == '\0') {
    printf("proxy: --backend PATH is required\n");
    return 2;
  }
  PersonaSet(*p);
  console.Open(NULL);
  engine.Open(szBackend);
  if (engine.nEof != 0) {
    printf("proxy: cannot start backend %s\n", szBackend);
    return 2;
  }
  printf("info string proxy ready, backend=%s proto=%s persona=%s\n", szBackend, bUci ? "uci" : "ucci", g_persona.szName);
  fflush(stdout);

  {
    bool bQuit = false;
    int nIdle = 0;
    for (;;) {
      // backend -> GUI
      while (engine.LineInput(szLine)) {
        if (strncmp(szLine, "bestmove", 8) == 0) {
          int mv = PickFromCands(cands, nCount);
          if (mv != 0 && nCount > 1) {
            char szMove[8];
            printf("bestmove %s\n", MoveStr(mv, szMove));
          } else {
            printf("%s\n", szLine);
          }
          fflush(stdout);
          nCount = 0;
          continue;
        }
        if (strcmp(szLine, "uciok") == 0) {
          printf("ucciok\n");
          fflush(stdout);
          continue;
        }
        if (strncmp(szLine, "option name ", 12) == 0) {
          printf("option %s\n", szLine + 12);
          fflush(stdout);
          continue;
        }
        if (strncmp(szLine, "info ", 5) == 0) {
          Cand c;
          char *lp;
          c.nMpv = 0;
          if (ParseInfo(szLine, c) && nCount < 64) {
            cands[nCount ++] = c;
          }
          lp = strstr(szLine, " score cp ");
          if (lp != NULL) {
            char szTail[LINE_INPUT_MAX_CHAR];
            strncpy(szTail, lp + 10, sizeof(szTail) - 1);
            szTail[sizeof(szTail) - 1] = '\0';
            strcpy(lp + 7, szTail);
          }
          printf("%s\n", szLine);
          fflush(stdout);
          continue;
        }
        printf("%s\n", szLine);
        fflush(stdout);
      }

      if (bQuit) {
        nIdle ++;
        if (engine.nEof != 0 || nIdle > 300) {
          break;
        }
        SleepMs(2);
        continue;
      }
      if (console.nEof != 0) {
        break;
      }

      // GUI -> backend, one line per iteration so backend output keeps flowing
      if (!console.LineInput(szLine)) {
        SleepMs(1);
        continue;
      }
      if (strcmp(szLine, "ucci") == 0) {
        if (bUci) {
          engine.LineOutput("uci");
        } else {
          engine.LineOutput("ucci");
        }
        continue;
      }
      if (strcmp(szLine, "quit") == 0) {
        engine.LineOutput("quit");
        bQuit = true;
        continue;
      }
      if (strcmp(szLine, "isready") == 0 || strcmp(szLine, "stop") == 0) {
        engine.LineOutput(szLine);
        continue;
      }
      if (strncmp(szLine, "setoption ", 10) == 0) {
        TranslateOption(szLine, szOut, bUci, bHandled);
        if (!bHandled && szOut[0] != '\0') {
          engine.LineOutput(szOut);
        }
        continue;
      }
      if (strncmp(szLine, "position ", 9) == 0) {
        nCount = 0;
        engine.LineOutput(szLine);
        continue;
      }
      if (strncmp(szLine, "go ", 3) == 0) {
        nCount = 0;
        TranslateGo(szLine, szOut, bUci);
        engine.LineOutput(szOut);
        continue;
      }
      if (!bUci) {
        engine.LineOutput(szLine);
      }
    }
  }
  printf("bye\n");
  fflush(stdout);
  engine.Close();
  console.Close();
  return 0;
}
