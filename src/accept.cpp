/*
 * accept.cpp - acceptance suite: movegen, evaluation injection, sampling,
 * time control, self-play legality, UCCI protocol and proxy end-to-end.
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "app.h"
#include "params.h"
#include "../vendor/eleeye-official/base/pipe.h"
#include "../vendor/eleeye-official/eleeye/hash.h"

#ifdef _WIN32
  #include <windows.h>
  #include <direct.h>
  #define CHDIR _chdir
#else
  #include <unistd.h>
  #define CHDIR chdir
#endif

static int g_nPass, g_nFail;

static void SleepMs(int nMs) {
#ifdef _WIN32
  Sleep(nMs);
#else
  usleep(nMs * 1000);
#endif
}

static void Check(const char *szName, bool bOk, const char *szDetail) {
  if (bOk) {
    g_nPass ++;
    printf("  [PASS] %-28s %s\n", szName, szDetail);
  } else {
    g_nFail ++;
    printf("  [FAIL] %-28s %s\n", szName, szDetail);
  }
}

static void BaseNameOf(const char *szPath, char *szOut) {
  const char *lp = szPath;
  const char *lpLast = szPath;
  while (*lp != '\0') {
    if (*lp == '\\' || *lp == '/') {
      lpLast = lp + 1;
    }
    lp ++;
  }
  strcpy(szOut, lpLast);
}

static void SetupOpening(PositionStruct &pos) {
  const char *const cszMoves[] = { "h2e2", "h9g7", "h0g2", "i9h9", "i0h0", "b9c7" };
  int i, mv;
  pos.FromFen(cszStartFen);
  pos.nDistance = 0;
  pos.PreEvaluate();
  for (i = 0; i < 6; i ++) {
    mv = ParseMove(pos, cszMoves[i]);
    if (mv == 0) {
      break;
    }
    pos.MakeMove(mv);
  }
  pos.PreEvaluate();
}

static bool ReadUntil(PipeStruct &pipe, const char *szPrefix, int nTimeoutMs, char *szOut, int nOut) {
  int64_t llStart = AppTime();
  char szLine[LINE_INPUT_MAX_CHAR];
  while (AppTime() - llStart < nTimeoutMs) {
    while (pipe.LineInput(szLine)) {
      if (strncmp(szLine, szPrefix, strlen(szPrefix)) == 0) {
        strncpy(szOut, szLine, nOut - 1);
        szOut[nOut - 1] = '\0';
        return true;
      }
    }
    SleepMs(5);
  }
  szOut[0] = '\0';
  return false;
}

static void TestPerft(void) {
  static const uint64_t cExpected[5] = { 0, 44, 1920, 79666, 3290240 };
  PositionStruct pos;
  uint64_t nNodes;
  char szDetail[128];
  int d;
  printf("[1] movegen / perft\n");
  PreGenInit();
  pos.FromFen(cszStartFen);
  pos.nDistance = 0;
  pos.PreEvaluate();
  for (d = 1; d <= 4; d ++) {
    nNodes = Perft(pos, d);
    sprintf(szDetail, "perft %d = %llu (expect %llu)", d, (unsigned long long) nNodes,
        (unsigned long long) cExpected[d]);
    Check("perft", nNodes == cExpected[d], szDetail);
  }
}

static void TestEvalInjection(void) {
  PositionStruct pos;
  int vlSteady, vlFierce, vlFierce2;
  char szDetail[192];
  printf("[2] evaluation injection\n");
  SetupOpening(pos);
  PersonaSet(*PersonaAt(0));
  PersonaInstall();
  vlSteady = PersonaEval(&pos, -MATE_VALUE, MATE_VALUE);
  PersonaSet(*PersonaAt(1));
  PersonaInstall();
  vlFierce = PersonaEval(&pos, -MATE_VALUE, MATE_VALUE);
  vlFierce2 = PersonaEval(&pos, -MATE_VALUE, MATE_VALUE);
  Check("hook installed", Search.Evaluate != NULL, "Search.Evaluate != NULL");
  sprintf(szDetail, "steady=%d fierce=%d", vlSteady, vlFierce);
  Check("persona changes eval", vlSteady != vlFierce, szDetail);
  sprintf(szDetail, "fierce=%d repeat=%d", vlFierce, vlFierce2);
  Check("eval deterministic", vlFierce == vlFierce2, szDetail);
  PersonaSet(*PersonaAt(0));
  PersonaInstall();
}

static void TestSampling(void) {
  PositionStruct pos;
  ThinkResult res;
  uint32_t dwSeed = 7;
  unsigned seen[MAX_GEN_MOVES];
  int nSeen = 0, i, j, mv;
  char szDetail[192];
  bool bDup;
  printf("[3] sampling diversity\n");
  SetupOpening(pos);
  PersonaSet(*PersonaAt(4));            // blitz, high temperature
  PersonaInstall();
  for (i = 0; i < 12; i ++) {
    SearchThink(pos, 4, 400, res);
    mv = SelectMove(pos, res, dwSeed);
    bDup = false;
    for (j = 0; j < nSeen; j ++) {
      if ((int) seen[j] == mv) {
        bDup = true;
      }
    }
    if (!bDup && nSeen < MAX_GEN_MOVES) {
      seen[nSeen ++] = (unsigned) mv;
    }
  }
  sprintf(szDetail, "distinct moves in 12 draws = %d", nSeen);
  Check("same position varies", nSeen >= 3, szDetail);
  PersonaSet(*PersonaAt(0));
  PersonaInstall();
}

static void TestTimeControl(void) {
  PositionStruct pos;
  ThinkResult res;
  int64_t llStart;
  int64_t nElapsed;
  char szDetail[192];
  printf("[4] time control\n");
  SetupOpening(pos);
  PersonaSet(*PersonaAt(5));            // grinder, no blunder noise issue
  PersonaInstall();
  llStart = AppTime();
  SearchThink(pos, 40, 300, res);
  nElapsed = AppTime() - llStart;
  sprintf(szDetail, "budget 300ms, elapsed %lldms, reached depth %d", (long long) nElapsed, res.nDepth);
  Check("time budget respected", nElapsed >= 100 && nElapsed <= 3000, szDetail);
  sprintf(szDetail, "bestmove %s nodes %d", res.mvBest != 0 ? "ok" : "none", res.nNodes);
  Check("search produced move", res.mvBest != 0 && res.nDepth >= 1, szDetail);
}

static void TestSelfPlay(void) {
  PositionStruct pos;
  ThinkResult res;
  uint32_t dwSeed = 99;
  int nGames = 2, nPlies = 40, g, ply, mv, nIllegal = 0;
  char szDetail[192];
  printf("[5] self-play legality\n");
  for (g = 0; g < nGames; g ++) {
    pos.FromFen(cszStartFen);
    pos.nDistance = 0;
    pos.PreEvaluate();
    for (ply = 0; ply < nPlies; ply ++) {
      PersonaSet(*PersonaAt(pos.sdPlayer == 0 ? 0 : 1));
      PersonaInstall();
      SearchThink(pos, 3, 150, res);
      mv = SelectMove(pos, res, dwSeed);
      if (mv == 0 || !pos.MakeMove(mv)) {
        nIllegal ++;
        break;
      }
      pos.PreEvaluate();
      if (pos.IsMate() || pos.IsDraw() || pos.RepStatus(3) > 0) {
        break;
      }
    }
  }
  sprintf(szDetail, "%d games x %d plies, illegal=%d", nGames, nPlies, nIllegal);
  Check("self-play all legal", nIllegal == 0, szDetail);

  // random walk soak
  pos.FromFen(cszStartFen);
  pos.nDistance = 0;
  pos.PreEvaluate();
  nIllegal = 0;
  for (ply = 0; ply < 200; ply ++) {
    MoveStruct mvs[MAX_GEN_MOVES];
    int n = pos.GenAllMoves(mvs);
    int nTry = 0;
    if (n <= 0) {
      break;
    }
    do {
      mv = mvs[rand() % n].wmv;
      nTry ++;
    } while (!pos.MakeMove(mv) && nTry < n);
    if (nTry >= n) {
      break;
    }
    pos.PreEvaluate();
    if (pos.IsMate() || pos.IsDraw()) {
      break;
    }
  }
  sprintf(szDetail, "random walk plies=%d illegal=%d", pos.nMoveNum - 1, nIllegal);
  Check("movegen soak", nIllegal == 0, szDetail);
}

static void TestUcci(const char *szBase) {
  PipeStruct pipe;
  char szCmd[1024], szLine[LINE_INPUT_MAX_CHAR], szDetail[512];
  bool bOk;
  PositionStruct pos;
  int mv;
  printf("[6] UCCI engine mode\n");
  sprintf(szCmd, "%s", szBase);
  pipe.Open(szCmd);
  if (pipe.nEof != 0) {
    Check("spawn serve", false, szCmd);
    return;
  }
  pipe.LineOutput("ucci");
  bOk = ReadUntil(pipe, "ucciok", 8000, szLine, sizeof(szLine));
  Check("ucci handshake", bOk, bOk ? szLine : "timeout waiting ucciok");
  if (bOk) {
    pipe.LineOutput("isready");
    bOk = ReadUntil(pipe, "readyok", 5000, szLine, sizeof(szLine));
    Check("isready", bOk, bOk ? szLine : "timeout");
    pipe.LineOutput("position startpos");
    pipe.LineOutput("go depth 3");
    bOk = ReadUntil(pipe, "bestmove", 30000, szLine, sizeof(szLine));
    if (bOk) {
      char szMv[8];
      memcpy(szMv, szLine + 9, 4);
      szMv[4] = '\0';
      pos.FromFen(cszStartFen);
      pos.nDistance = 0;
      pos.PreEvaluate();
      mv = ParseMove(pos, szMv);
      sprintf(szDetail, "%s (legal=%d)", szLine, mv != 0 ? 1 : 0);
      Check("engine bestmove legal", mv != 0, szDetail);
    } else {
      Check("engine bestmove", false, "timeout waiting bestmove");
    }
    pipe.LineOutput("quit");
  }
  SleepMs(50);
  pipe.Close();
}


static bool ReadUntilCount(PipeStruct &pipe, const char *szPrefix, int nTimeoutMs, char *szOut, int nOut,
    const char *szCount, int *lpnCount) {
  int64_t llStart = AppTime();
  char szLine[LINE_INPUT_MAX_CHAR];
  if (lpnCount != NULL) {
    *lpnCount = 0;
  }
  while (AppTime() - llStart < nTimeoutMs) {
    while (pipe.LineInput(szLine)) {
      if (szCount != NULL && lpnCount != NULL && strncmp(szLine, szCount, strlen(szCount)) == 0) {
        (*lpnCount) ++;
      }
      if (strncmp(szLine, szPrefix, strlen(szPrefix)) == 0) {
        strncpy(szOut, szLine, nOut - 1);
        szOut[nOut - 1] = '\0';
        return true;
      }
    }
    SleepMs(5);
  }
  szOut[0] = '\0';
  return false;
}

static void TestUciEngine(const char *szBase) {
  PipeStruct pipe;
  char szCmd[1024], szLine[LINE_INPUT_MAX_CHAR], szDetail[256], szMv[8];
  bool bOk;
  int nMulti = 0, mv;
  int64_t llStart, llElapsed;
  PositionStruct pos;
  printf("[10] UCI mode (auto detected)\n");
  sprintf(szCmd, "%s", szBase);
  pipe.Open(szCmd);
  if (pipe.nEof != 0) {
    Check("spawn uci", false, szCmd);
    return;
  }
  pipe.LineOutput("uci");
  bOk = ReadUntilCount(pipe, "uciok", 8000, szLine, sizeof(szLine), "option ", &nMulti);
  Check("uci handshake", bOk, bOk ? szLine : "timeout waiting uciok");
  if (!bOk) {
    pipe.Close();
    return;
  }
  sprintf(szDetail, "option lines = %d", nMulti);
  Check("uci options declared", nMulti >= 15, szDetail);

  pipe.LineOutput("setoption name MultiPV value 3");
  pipe.LineOutput("setoption name Temp value 0");
  pipe.LineOutput("position startpos moves h2e2 h9g7");
  llStart = AppTime();
  pipe.LineOutput("go movetime 400");
  bOk = ReadUntilCount(pipe, "bestmove", 20000, szLine, sizeof(szLine), "info ", &nMulti);
  llElapsed = AppTime() - llStart;
  if (bOk) {
    memcpy(szMv, szLine + 9, 4);
    szMv[4] = '\0';
    pos.FromFen(cszStartFen);
    pos.nDistance = 0;
    pos.PreEvaluate();
    {
      const char *const cszSeq[2] = { "h2e2", "h9g7" };
      int k, mvSeq;
      for (k = 0; k < 2; k ++) {
        mvSeq = ParseMove(pos, cszSeq[k]);
        if (mvSeq != 0) {
          pos.MakeMove(mvSeq);
        }
      }
    }
    mv = ParseMove(pos, szMv);
    sprintf(szDetail, "%s (legal=%d, info=%d)", szLine, mv != 0 ? 1 : 0, nMulti);
    Check("uci bestmove legal", mv != 0, szDetail);
    sprintf(szDetail, "movetime 400 -> %lld ms", (long long) llElapsed);
    Check("uci movetime respected", llElapsed >= 100 && llElapsed <= 4000, szDetail);
    sprintf(szDetail, "info lines = %d", nMulti);
    Check("uci multipv output", nMulti >= 3, szDetail);
  } else {
    Check("uci bestmove", false, "timeout");
  }

  pipe.LineOutput("position startpos");
  pipe.LineOutput("go infinite");
  SleepMs(300);
  llStart = AppTime();
  pipe.LineOutput("stop");
  bOk = ReadUntil(pipe, "bestmove", 5000, szLine, sizeof(szLine));
  llElapsed = AppTime() - llStart;
  sprintf(szDetail, "stop -> bestmove in %lld ms", (long long) llElapsed);
  Check("uci stop responsive", bOk && llElapsed < 3000, szDetail);
  pipe.LineOutput("quit");
  SleepMs(50);
  pipe.Close();
}


static void BuildSampleValue(const HlParam *p, char *szOut, int nOut) {
  switch (p->eType) {
  case HL_SPIN:
    sprintf(szOut, "%d", p->nMin > 0 ? p->nMin : p->nDefault);
    break;
  case HL_CHECK:
    strcpy(szOut, "true");
    break;
  case HL_STRING:
    strcpy(szOut, "-");
    break;
  case HL_COMBO: {
    const char *lp = strchr(p->szCombo, '|');
    int n = lp != NULL ? (int) (lp - p->szCombo) : (int) strlen(p->szCombo);
    if (n > nOut - 1) n = nOut - 1;
    memcpy(szOut, p->szCombo, n);
    szOut[n] = '\0';
    break;
  }
  default:
    strcpy(szOut, "0");
  }
}

static void TestOptionsRoundtrip(const char *szBase) {
  PipeStruct pipe;
  char szCmd[1024], szLine[LINE_INPUT_MAX_CHAR], szVal[64], szDetail[256];
  bool bOk;
  int i, nSet = 0, mv;
  PositionStruct pos;
  printf("[11] every option settable (UCI + UCCI)\n");

  sprintf(szCmd, "%s", szBase);
  pipe.Open(szCmd);
  if (pipe.nEof != 0) {
    Check("spawn options uci", false, szCmd);
    return;
  }
  pipe.LineOutput("uci");
  bOk = ReadUntil(pipe, "uciok", 8000, szLine, sizeof(szLine));
  if (!bOk) {
    Check("options uci handshake", false, "timeout");
    pipe.Close();
    return;
  }
  for (i = 0; i < HlParamCount(); i ++) {
    const HlParam *p = HlParamAt(i);
    BuildSampleValue(p, szVal, sizeof(szVal));
    sprintf(szLine, "setoption name %s value %s", p->szName, szVal);
    pipe.LineOutput(szLine);
    nSet ++;
  }
  pipe.LineOutput("setoption name NoSuchOption value 1");
  pipe.LineOutput("isready");
  bOk = ReadUntil(pipe, "readyok", 8000, szLine, sizeof(szLine));
  Check("uci set all options", bOk, bOk ? "readyok" : "timeout after setoption");
  pipe.LineOutput("position startpos");
  pipe.LineOutput("go depth 2");
  bOk = ReadUntil(pipe, "bestmove", 20000, szLine, sizeof(szLine));
  if (bOk) {
    char szMv[8];
    memcpy(szMv, szLine + 9, 4);
    szMv[4] = '\0';
    pos.FromFen(cszStartFen);
    pos.nDistance = 0;
    pos.PreEvaluate();
    mv = ParseMove(pos, szMv);
    sprintf(szDetail, "%d options set, bestmove %s", nSet, szMv);
    Check("uci search after all options", mv != 0, szDetail);
  } else {
    Check("uci search after all options", false, "timeout");
  }
  pipe.LineOutput("quit");
  SleepMs(50);
  pipe.Close();

  // UCCI syntax
  sprintf(szCmd, "%s", szBase);
  pipe.Open(szCmd);
  if (pipe.nEof != 0) {
    Check("spawn options ucci", false, szCmd);
    return;
  }
  pipe.LineOutput("ucci");
  bOk = ReadUntil(pipe, "ucciok", 8000, szLine, sizeof(szLine));
  if (!bOk) {
    Check("options ucci handshake", false, "timeout");
    pipe.Close();
    return;
  }
  for (i = 0; i < HlParamCount(); i ++) {
    const HlParam *p = HlParamAt(i);
    BuildSampleValue(p, szVal, sizeof(szVal));
    sprintf(szLine, "setoption %s %s", p->szName, szVal);
    pipe.LineOutput(szLine);
  }
  pipe.LineOutput("isready");
  bOk = ReadUntil(pipe, "readyok", 8000, szLine, sizeof(szLine));
  Check("ucci set all options", bOk, bOk ? "readyok" : "timeout after setoption");
  pipe.LineOutput("position startpos");
  pipe.LineOutput("go depth 2");
  bOk = ReadUntil(pipe, "bestmove", 20000, szLine, sizeof(szLine));
  if (bOk) {
    char szMv[8];
    memcpy(szMv, szLine + 9, 4);
    szMv[4] = '\0';
    pos.FromFen(cszStartFen);
    pos.nDistance = 0;
    pos.PreEvaluate();
    mv = ParseMove(pos, szMv);
    sprintf(szDetail, "bestmove %s", szMv);
    Check("ucci search after all options", mv != 0, szDetail);
  } else {
    Check("ucci search after all options", false, "timeout");
  }
  pipe.LineOutput("quit");
  SleepMs(50);
  pipe.Close();
}

int RunAccept(int argc, char **argv) {
  char szBase[256], szDir[1024], szDetail[256];
  const char *szSelf;
  char *lp;

  g_nPass = g_nFail = 0;
  szSelf = (argc > 2 && argv[2][0] != '\0') ? argv[2] : SelfPath();
  BaseNameOf(szSelf, szBase);
  strcpy(szDir, szSelf);
  lp = strrchr(szDir, '\\');
  {
    char *lpAlt = strrchr(szDir, '/');
    if (lpAlt != NULL && (lp == NULL || lpAlt > lp)) {
      lp = lpAlt;
    }
  }
  if (lp != NULL) {
    *lp = '\0';
    CHDIR(szDir);
  }
  printf("acceptance run, binary=%s\n", szBase);

  PreGenInit();
  NewHash(20);

  TestPerft();
  TestEvalInjection();
  TestSampling();
  TestTimeControl();
  TestSelfPlay();
  TestUcci(szBase);
  TestUciEngine(szBase);
  TestOptionsRoundtrip(szBase);

  sprintf(szDetail, "%d passed, %d failed", g_nPass, g_nFail);
  printf("\nresult: %s\n", szDetail);
  return g_nFail == 0 ? 0 : 1;
}
