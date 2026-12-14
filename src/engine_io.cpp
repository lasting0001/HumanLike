/*
 * engine_io.cpp - protocol front end: one binary, both UCI and UCCI.
 *
 * The first command line decides the dialect:
 *   "uci"  -> UCI handshake and UCI style output
 *   "ucci" -> UCCI handshake and UCCI style output
 * Everything else (position/go/stop/quit) is shared.
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "app.h"
#include "params.h"
#include "../vendor/eleeye-official/eleeye/hash.h"
#include "../vendor/eleeye-official/eleeye/book.h"

#ifdef _WIN32
  #include <windows.h>
#endif

static PositionStruct g_ioPos;
static bool g_bUci = false;
static volatile bool g_bSearching = false;
static int g_nGoDepth = 20;
static int g_nGoTime = 1000;
static int64_t g_llGoNodes = 0;
static uint32_t g_dwMoveSeed = 1;
static uint32_t g_nGoCount = 0;
#ifdef _WIN32
static HANDLE g_hThread = NULL;
#endif

static uint32_t NextRand(uint32_t &dwSeed) {
  dwSeed ^= dwSeed << 13;
  dwSeed ^= dwSeed >> 17;
  dwSeed ^= dwSeed << 5;
  return dwSeed;
}

static void PrintCandidates(const ThinkResult &res, uint16_t mvChosen) {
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
  nShow = g_bUci ? g_nMultiPV : 1;
  if (g_bUci && g_persona.nTemp > 0 && nShow < 2) {
    nShow = 2;
  }
  if (nShow > n) {
    nShow = n;
  }
  for (i = 0; i < nShow; i ++) {
    vl = res.wvl[idx[i]];
    if (g_bUci) {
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
    } else {
      printf("info depth %d score %d pv %s\n", res.nDepth, vl, MoveStr(res.wmv[idx[i]], szMove));
    }
  }
  (void) mvChosen;
  fflush(stdout);
}

static bool BookMove(uint16_t &mvOut) {
  BookStruct bks[MAX_GEN_MOVES];
  int n, i, vl, nPick;
  uint32_t dw;
  if (!g_nUseBook || strcmp(g_szBookFile, "-") == 0) {
    return false;
  }
  n = GetBookMoves(g_ioPos, g_szBookFile, bks);
  if (n <= 0) {
    return false;
  }
  vl = 0;
  for (i = 0; i < n; i ++) {
    vl += bks[i].wvl;
  }
  if (vl <= 0) {
    return false;
  }
  dw = NextRand(g_dwMoveSeed) % (uint32_t) vl;
  nPick = n - 1;
  for (i = 0; i < n; i ++) {
    dw -= bks[i].wvl;
    if ((int) dw < 0) {
      nPick = i;
      break;
    }
  }
  mvOut = bks[nPick].wmv;
  return true;
}

#ifdef _WIN32
static DWORD WINAPI WorkerProc(LPVOID lpParam) {
  ThinkResult res;
  uint16_t mv;
  char szMove[8];
  uint32_t dwSeed;
  (void) lpParam;

  if (BookMove(mv)) {
    printf("info depth 0 score 0 pv %s\n", MoveStr(mv, szMove));
    printf("bestmove %s\n", MoveStr(mv, szMove));
    fflush(stdout);
    g_bSearching = false;
    return 0;
  }

  SearchThink(g_ioPos, g_nGoDepth, g_nGoTime, res, g_llGoNodes);
  mv = 0;
  if (res.nCount > 0) {
    g_nGoCount ++;
    dwSeed = (uint32_t) g_persona.nSeed ^ g_ioPos.zobr.dwKey ^
        (uint32_t) g_ioPos.nMoveNum * 2654435761u ^ g_nGoCount * 40503u;
    if (dwSeed == 0) {
      dwSeed = 1;
    }
    mv = (uint16_t) SelectMove(g_ioPos, res, dwSeed);
    if (mv == 0) {
      mv = res.mvBest != 0 ? res.mvBest : res.wmv[0];
    }
    PrintCandidates(res, mv);
  }
  if (mv != 0) {
    printf("bestmove %s\n", MoveStr(mv, szMove));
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
    g_hThread = CreateThread(NULL, 0, WorkerProc, NULL, 0, &dwThreadId);
  }
#else
  WorkerProc(NULL);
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

static void ResetPosition(void) {
  g_ioPos.FromFen(cszStartFen);
  g_ioPos.nDistance = 0;
  g_ioPos.PreEvaluate();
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
  g_ioPos.FromFen(szFen);
  g_ioPos.nDistance = 0;
  g_ioPos.PreEvaluate();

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
      if (mv == 0 || g_ioPos.ucpcSquares[SRC(mv)] == 0) {
        break;
      }
      if (!g_ioPos.MakeMove(mv)) {
        break;
      }
      lpMoves += 4;
    }
  }
  g_ioPos.nDistance = 0;
  g_ioPos.PreEvaluate();
}

static void ParseGo(const char *lp) {
  const char *p;
  int nDepth = 20, nTime = 0;
  int64_t llNodes = 0;
  if ((p = strstr(lp, "depth ")) != NULL) {
    nDepth = atoi(p + 6);
  }
  if ((p = strstr(lp, "movetime ")) != NULL) {
    nTime = atoi(p + 9);
  } else if ((p = strstr(lp, "nodes ")) != NULL) {
    llNodes = (int64_t) atoll(p + 6);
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
    if (nMoveToGo < 1) {
      nMoveToGo = 20;
    }
    nTime = nWhite / nMoveToGo + nInc;
  } else if ((p = strstr(lp, "time ")) != NULL) {
    int nTotal = atoi(p + 5);
    if ((p = strstr(lp, "movestogo ")) != NULL) {
      nTime = nTotal / atoi(p + 10);
    } else if ((p = strstr(lp, "increment ")) != NULL) {
      nTime = nTotal / 20 + atoi(p + 11);
    } else {
      nTime = nTotal;
    }
  }
  if (strstr(lp, "infinite") != NULL) {
    nDepth = 40;
    nTime = 0;
    llNodes = 0;
  }
  if (nDepth < 1) nDepth = 1;
  if (nDepth > 40) nDepth = 40;
  if (nTime > 0) {
    nTime = nTime * g_persona.nTimeMul / 100;
    if (nTime < 30) nTime = 30;
    if (nTime > 30000) nTime = 30000;
  }
  g_nGoDepth = nDepth;
  g_nGoTime = nTime;
  g_llGoNodes = llNodes;
  StartSearch();
}

static void SetOptionLine(const char *lp, bool bUciStyle) {
  char szName[64], szValue[512];
  const char *pName, *pValue;
  int i;
  szName[0] = szValue[0] = '\0';
  if (bUciStyle) {
    pName = strstr(lp, "name ");
    if (pName == NULL) {
      return;
    }
    pName += 5;
    pValue = strstr(pName, " value ");
    if (pValue == NULL) {
      i = (int) strlen(pName);
      if (i > (int) sizeof(szName) - 1) i = sizeof(szName) - 1;
      memcpy(szName, pName, i);
      szName[i] = '\0';
    } else {
      i = (int) (pValue - pName);
      if (i > (int) sizeof(szName) - 1) i = sizeof(szName) - 1;
      memcpy(szName, pName, i);
      szName[i] = '\0';
      strncpy(szValue, pValue + 7, sizeof(szValue) - 1);
    }
  } else {
    // UCCI style: setoption <name> <value>
    pName = lp;
    pValue = strchr(lp, ' ');
    if (pValue == NULL) {
      return;
    }
    i = (int) (pValue - pName);
    if (i > (int) sizeof(szName) - 1) i = sizeof(szName) - 1;
    memcpy(szName, pName, i);
    szName[i] = '\0';
    strncpy(szValue, pValue + 1, sizeof(szValue) - 1);
  }
  szValue[sizeof(szValue) - 1] = '\0';
  HlParamSet(szName, szValue);
}

static void Handshake(void) {
  if (g_bUci) {
    printf("id name HumanLike\n");
    printf("id version 0.2\n");
    printf("id author HumanLike project\n");
    HlParamsDeclareUci();
    printf("uciok\n");
  } else {
    printf("id name HumanLike\n");
    printf("id version 0.2\n");
    printf("id copyright 2026 HumanLike project\n");
    printf("id author Morning Yellow / HumanLike\n");
    printf("id user HumanLike\n");
    HlParamsDeclareUcci();
    printf("ucciok\n");
  }
  fflush(stdout);
}

int HlProtocolRun(void) {
  char szLine[8192];
  char szCmd[8192];
  bool bHandshaked = false;
  int nGuard = 0;

  PreGenInit();
  HlParamsInit();
  g_nGoCount = (uint32_t) AppTime();   // session entropy, keeps games from replaying identically
  ResetPosition();
  setvbuf(stdout, NULL, _IONBF, 0);

  while (fgets(szLine, sizeof(szLine), stdin) != NULL) {
    szLine[strcspn(szLine, "\r\n")] = '\0';
    if (szLine[0] == '\0') {
      continue;
    }
    if (!bHandshaked) {
      if (strcmp(szLine, "uci") == 0) {
        g_bUci = true;
        Handshake();
        bHandshaked = true;
      } else if (strcmp(szLine, "ucci") == 0) {
        g_bUci = false;
        Handshake();
        bHandshaked = true;
      } else if (++ nGuard > 64) {
        return 0;               // no handshake, do not hang the GUI
      }
      continue;
    }
    if (strcmp(szLine, "isready") == 0) {
      printf("readyok\n");
      fflush(stdout);
    } else if (strcmp(szLine, "ucinewgame") == 0 || strcmp(szLine, "newgame") == 0) {
      StopSearch();
      ResetPosition();
      ClearHash();
    } else if (strncmp(szLine, "setoption ", 10) == 0) {
      strncpy(szCmd, szLine + 10, sizeof(szCmd) - 1);
      szCmd[sizeof(szCmd) - 1] = '\0';
      SetOptionLine(szCmd, g_bUci || strstr(szCmd, "name ") != NULL);
    } else if (strncmp(szLine, "position ", 9) == 0) {
      StopSearch();
      SetPosition(szLine + 9);
    } else if (strncmp(szLine, "go", 2) == 0 && (szLine[2] == '\0' || szLine[2] == ' ')) {
      ParseGo(szLine);
    } else if (strcmp(szLine, "stop") == 0) {
      StopSearch();
    } else if (strcmp(szLine, "ponderhit") == 0 || strncmp(szLine, "banmoves", 8) == 0 ||
        strncmp(szLine, "probe", 5) == 0 || strcmp(szLine, "debug on") == 0 ||
        strcmp(szLine, "debug off") == 0 || strcmp(szLine, "register") == 0) {
      /* accepted but not used */
    } else if (strcmp(szLine, "quit") == 0) {
      StopSearch();
      break;
    }
  }
  StopSearch();
  fflush(stdout);
  return 0;
}
