/*
 * uci_engine.cpp - native UCI front end
 *
 * Why this exists: the UCCI engine only answers "ucci" (that is the ElephantEye
 * and XQWizard ecosystem protocol), so a plain UCI GUI gets no handshake and
 * the process exits silently. This mode speaks UCI natively, keeps search on a
 * worker thread so "stop" works, and reports MultiPV candidates.
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "app.h"
#include "../vendor/eleeye-official/eleeye/hash.h"
#include "../vendor/eleeye-official/base/pipe.h"

#ifdef _WIN32
  #include <windows.h>
#endif

static PositionStruct g_uciPos;
static int g_nMultiPV = 1;
static int g_nGoDepth = 20;
static int g_nGoTime = 1000;
static volatile bool g_bSearching = false;
#ifdef _WIN32
static HANDLE g_hThread = NULL;
#endif

static void UciOut(const char *szLine) {
  printf("%s\n", szLine);
  fflush(stdout);
}

static void PrintCandidates(const ThinkResult &res) {
  int idx[MAX_GEN_MOVES];
  int i, k, key, n, nShow, vl;
  char szMove[8];
  n = res.nCount;
  for (i = 0; i < n; i ++) {
    idx[i] = i;
  }
  for (i = 1; i < n; i ++) {
    key = idx[i];
    k = i - 1;
    while (k >= 0 && res.wvl[idx[k]] < res.wvl[key]) {
      idx[k + 1] = idx[k];
      k --;
    }
    idx[k + 1] = key;
  }
  nShow = g_nMultiPV < n ? g_nMultiPV : n;
  for (i = 0; i < nShow; i ++) {
    vl = res.wvl[idx[i]];
    if (vl > WIN_VALUE) {
      printf("info depth %d score mate %d multipv %d pv %s\n", res.nDepth,
          (MATE_VALUE - vl + 1) / 2, i + 1, MoveStr(res.wmv[idx[i]], szMove));
    } else if (vl < -WIN_VALUE) {
      printf("info depth %d score mate -%d multipv %d pv %s\n", res.nDepth,
          (MATE_VALUE + vl + 1) / 2, i + 1, MoveStr(res.wmv[idx[i]], szMove));
    } else {
      printf("info depth %d score cp %d multipv %d pv %s\n", res.nDepth, vl, i + 1,
          MoveStr(res.wmv[idx[i]], szMove));
    }
  }
  fflush(stdout);
}

#ifdef _WIN32
static DWORD WINAPI SearchWorker(LPVOID lpParam) {
  ThinkResult res;
  char szMove[8];
  (void) lpParam;
  SearchThink(g_uciPos, g_nGoDepth, g_nGoTime, res);
  if (res.mvBest == 0 && res.nCount > 0) {
    res.mvBest = res.wmv[0];
  }
  if (res.nCount > 0) {
    PrintCandidates(res);
  }
  if (res.mvBest != 0) {
    printf("bestmove %s\n", MoveStr(res.mvBest, szMove));
  } else {
    printf("bestmove 0000\n");
  }
  fflush(stdout);
  g_bSearching = false;
  return 0;
}
#endif

static void StartSearch(void) {
  if (g_bSearching) {
    return;
  }
  g_bSearching = true;
#ifdef _WIN32
  {
    DWORD dwThreadId;
    g_hThread = CreateThread(NULL, 0, SearchWorker, NULL, 0, &dwThreadId);
  }
#else
  SearchWorker(NULL);
#endif
}

static void StopSearch(void) {
  if (!g_bSearching) {
    return;
  }
  SearchStop();
#ifdef _WIN32
  if (g_hThread != NULL) {
    WaitForSingleObject(g_hThread, 5000);
    CloseHandle(g_hThread);
    g_hThread = NULL;
  }
#endif
  g_bSearching = false;
}

static void SetPosition(const char *lp) {
  char szFen[512];
  const char *lpMoves;
  int n, mv;
  char szMv[8];
  if (strncmp(lp, "startpos", 8) == 0) {
    strcpy(szFen, cszStartFen);
    lp += 8;
  } else if (strncmp(lp, "fen ", 4) == 0) {
    lp += 4;
    lpMoves = strstr(lp, " moves ");
    n = lpMoves != NULL ? (int) (lpMoves - lp) : (int) strlen(lp);
    if (n > (int) sizeof(szFen) - 1) {
      n = sizeof(szFen) - 1;
    }
    memcpy(szFen, lp, n);
    szFen[n] = '\0';
    lp += n;
  } else {
    return;
  }
  g_uciPos.FromFen(szFen);
  g_uciPos.nDistance = 0;
  g_uciPos.PreEvaluate();

  lpMoves = strstr(lp, "moves ");
  if (lpMoves != NULL) {
    lpMoves += 6;
    while (*lpMoves != '\0') {
      while (*lpMoves == ' ') {
        lpMoves ++;
      }
      if (strlen(lpMoves) < 4) {
        break;
      }
      memcpy(szMv, lpMoves, 4);
      szMv[4] = '\0';
      mv = COORD_MOVE(*(uint32_t *) szMv);
      if (mv == 0 || g_uciPos.ucpcSquares[SRC(mv)] == 0) {
        break;
      }
      if (!g_uciPos.MakeMove(mv)) {
        break;
      }
      lpMoves += 4;
    }
  }
  g_uciPos.nDistance = 0;
  g_uciPos.PreEvaluate();
}

static void ParseGo(const char *lp) {
  const char *p;
  int nDepth = 20, nTime = 0;
  if ((p = strstr(lp, "depth ")) != NULL) {
    nDepth = atoi(p + 6);
  }
  if (nDepth < 1) nDepth = 1;
  if (nDepth > 40) nDepth = 40;
  if (strstr(lp, "infinite") != NULL) {
    nDepth = 40;
    nTime = 0;
  } else if ((p = strstr(lp, "movetime ")) != NULL) {
    nTime = atoi(p + 9);
  } else if ((p = strstr(lp, "wtime ")) != NULL) {
    int nWhite = atoi(p + 6);
    int nMoveToGo = 20;
    int nInc = 0;
    if ((p = strstr(lp, "movestogo ")) != NULL) {
      nMoveToGo = atoi(p + 10);
    }
    if ((p = strstr(lp, "winc ")) != NULL) {
      nInc = atoi(p + 5);
    }
    if (nMoveToGo < 1) nMoveToGo = 20;
    nTime = nWhite / nMoveToGo + nInc;
  }
  if (nTime == 0 && strstr(lp, "infinite") == NULL) {
    nTime = 1000;
  }
  if (nTime > 0 && nTime < 30) nTime = 30;
  if (nTime > 30000) nTime = 30000;
  g_nGoDepth = nDepth;
  g_nGoTime = nTime;
  StartSearch();
}

static void SetOption(const char *lp) {
  char szName[64], szValue[256];
  const char *lpName, *lpValue;
  int i;
  lpName = strstr(lp, "name ");
  if (lpName == NULL) {
    return;
  }
  lpName += 5;
  lpValue = strstr(lpName, " value ");
  if (lpValue == NULL) {
    strncpy(szName, lpName, sizeof(szName) - 1);
    szName[sizeof(szName) - 1] = '\0';
    szValue[0] = '\0';
  } else {
    i = (int) (lpValue - lpName);
    if (i > (int) sizeof(szName) - 1) i = sizeof(szName) - 1;
    memcpy(szName, lpName, i);
    szName[i] = '\0';
    strncpy(szValue, lpValue + 7, sizeof(szValue) - 1);
    szValue[sizeof(szValue) - 1] = '\0';
  }
  if (strcmp(szName, "Hash") == 0) {
    int nMb = atoi(szValue);
    int nLog = 19;
    DelHash();
    while (nMb > 1) {
      nMb /= 2;
      nLog ++;
    }
    NewHash(nLog > 24 ? nLog : 24);
  } else if (strcmp(szName, "MultiPV") == 0) {
    g_nMultiPV = atoi(szValue);
    if (g_nMultiPV < 1) g_nMultiPV = 1;
    if (g_nMultiPV > 8) g_nMultiPV = 8;
  } else if (strcmp(szName, "Persona") == 0) {
    const Persona *q = PersonaFind(szValue);
    if (q != NULL) {
      PersonaSet(*q);
      PersonaInstall();
    }
  } else if (strcmp(szName, "Level") == 0) {
    PersonaUseRating(atoi(szValue));
    PersonaInstall();
  } else if (strcmp(szName, "Temp") == 0) {
    g_persona.nTemp = atoi(szValue);
  } else if (strcmp(szName, "Noise") == 0) {
    g_persona.nNoise = atoi(szValue);
  } else if (strcmp(szName, "Blunder") == 0) {
    g_persona.nBlunder = atoi(szValue);
  }
}

int RunUciEngine(int argc, char **argv) {
  char szLine[LINE_INPUT_MAX_CHAR];
  (void) argc;
  (void) argv;
  PreGenInit();
  NewHash(20);
  PersonaSet(*PersonaAt(0));
  PersonaInstall();
  g_uciPos.FromFen(cszStartFen);
  g_uciPos.nDistance = 0;
  g_uciPos.PreEvaluate();
  setvbuf(stdout, NULL, _IONBF, 0);

  while (fgets(szLine, sizeof(szLine), stdin) != NULL) {
    szLine[strcspn(szLine, "\r\n")] = '\0';
    if (strcmp(szLine, "uci") == 0) {
      UciOut("id name Xiangqi Persona Engine");
      UciOut("id author HumanLike project");
      UciOut("option name Hash type spin default 20 min 16 max 1024");
      UciOut("option name MultiPV type spin default 1 min 1 max 8");
      UciOut("option name Persona type string default steady");
      UciOut("option name Level type spin default 5 min 1 max 8");
      UciOut("option name Temp type spin default 30 min 0 max 100");
      UciOut("option name Noise type spin default 12 min 0 max 100");
      UciOut("option name Blunder type spin default 8 min 0 max 100");
      UciOut("uciok");
    } else if (strcmp(szLine, "isready") == 0) {
      UciOut("readyok");
    } else if (strcmp(szLine, "ucinewgame") == 0) {
      StopSearch();
      g_uciPos.FromFen(cszStartFen);
      g_uciPos.nDistance = 0;
      g_uciPos.PreEvaluate();
    } else if (strncmp(szLine, "setoption ", 10) == 0) {
      SetOption(szLine);
    } else if (strncmp(szLine, "position ", 9) == 0) {
      StopSearch();
      SetPosition(szLine + 9);
    } else if (strncmp(szLine, "go", 2) == 0) {
      ParseGo(szLine);
    } else if (strcmp(szLine, "stop") == 0) {
      StopSearch();
    } else if (strcmp(szLine, "ponderhit") == 0) {
      /* no pondering support */
    } else if (strcmp(szLine, "quit") == 0) {
      StopSearch();
      break;
    }
  }
  StopSearch();
  return 0;
}
