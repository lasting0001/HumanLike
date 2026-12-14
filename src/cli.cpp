/*
 * cli.cpp - ASCII command line xiangqi board, perft and self-play
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "app.h"
#include "../vendor/eleeye-official/eleeye/hash.h"

static const char *const cszLetters = "KABNRCP";

static char PieceChar(uint8_t pc) {
  char c;
  if (pc == 0) {
    return '.';
  }
  c = cszLetters[PIECE_TYPE(pc)];
  if (pc < 32) {
    return c;                       // red: uppercase
  }
  return (char) (c - 'A' + 'a');    // black: lowercase
}

void PrintBoard(const PositionStruct &pos, int nLastMove) {
  int x, y, sq, i;
  char szMove[8];
  printf("\n     a b c d e f g h i\n");
  printf("   +-------------------+\n");
  for (y = RANK_TOP; y <= RANK_BOTTOM; y ++) {
    printf(" %d |", RANK_BOTTOM - y + 0);
    for (x = FILE_LEFT; x <= FILE_RIGHT; x ++) {
      sq = COORD_XY(x, y);
      printf(" %c", PieceChar(pos.ucpcSquares[sq]));
    }
    printf(" |\n");
  }
  printf("   +-------------------+\n");
  printf("     a b c d e f g h i\n");
  printf("  side: %s   moves: %d", pos.sdPlayer == 0 ? "red" : "black", pos.nMoveNum - 1);
  if (nLastMove != 0) {
    printf("   last: %s", MoveStr(nLastMove, szMove));
  }
  if (pos.CheckedBy(false) > 0) {
    printf("   [in check]");
  }
  printf("\n");
  i = (int) (pos.Material());
  printf("  eval(material+tempo): %d\n\n", i);
}

static int NormalizeMove(const char *szText, char *szOut) {
  int n = 0;
  while (*szText != '\0' && n < 8) {
    char c = *szText ++;
    if (c >= 'A' && c <= 'Z') {
      c = (char) (c - 'A' + 'a');
    }
    if ((c >= 'a' && c <= 'i') || (c >= '0' && c <= '9')) {
      szOut[n ++] = c;
    }
  }
  szOut[n] = '\0';
  return n;
}

int ParseMove(PositionStruct &pos, const char *szText) {
  char szNorm[8], szCoord[8];
  int i, n, mv, nFound;
  MoveStruct mvs[MAX_GEN_MOVES];
  n = NormalizeMove(szText, szNorm);
  if (n != 4) {
    return 0;
  }
  nFound = pos.GenAllMoves(mvs);
  for (i = 0; i < nFound; i ++) {
    mv = mvs[i].wmv;
    MoveStr(mv, szCoord);
    if (memcmp(szCoord, szNorm, 4) == 0 && pos.MakeMove(mv)) {
      pos.UndoMakeMove();
      return mv;
    }
  }
  return 0;
}

uint64_t Perft(PositionStruct &pos, int nDepth) {
  int i, n, mv;
  uint64_t nTotal;
  MoveStruct mvs[MAX_GEN_MOVES];
  if (nDepth <= 0) {
    return 1;
  }
  nTotal = 0;
  n = pos.GenAllMoves(mvs);
  for (i = 0; i < n; i ++) {
    mv = mvs[i].wmv;
    if (pos.MakeMove(mv)) {
      nTotal += Perft(pos, nDepth - 1);
      pos.UndoMakeMove();
    }
  }
  return nTotal;
}

static void NewGame(PositionStruct &pos) {
  pos.FromFen(cszStartFen);
  pos.nDistance = 0;
  pos.PreEvaluate();
}

static int ThinkMove(PositionStruct &pos, int nDepth, int nTimeMs, uint32_t &dwSeed, ThinkResult &res) {
  int mv;
  SearchThink(pos, nDepth, nTimeMs, res);
  if (res.nCount <= 0) {
    return 0;
  }
  mv = SelectMove(pos, res, dwSeed);
  if (mv == 0) {
    mv = res.mvBest != 0 ? res.mvBest : res.wmv[0];
  }
  return mv;
}

int RunPerft(int argc, char **argv) {
  PositionStruct pos;
  int nDepth = 4, i;
  uint64_t nNodes;
  int64_t llStart;
  if (argc > 2) {
    nDepth = atoi(argv[2]);
  }
  PreGenInit();
  NewGame(pos);
  for (i = 1; i <= nDepth; i ++) {
    llStart = AppTime();
    nNodes = Perft(pos, i);
    printf("perft %d = %llu  (%lld ms)\n", i, (unsigned long long) nNodes, (long long) (AppTime() - llStart));
  }
  return 0;
}

int RunSelfPlay(int argc, char **argv) {
  PositionStruct pos;
  ThinkResult res;
  uint32_t dwSeed = 12345;
  int nGames = 1, nPlies = 120, g, ply, mv, nDepth, i;
  Persona a, b;
  char szMove[8];
  if (argc > 2) {
    nGames = atoi(argv[2]);
  }
  if (argc > 3) {
    nPlies = atoi(argv[3]);
  }
  PreGenInit();
  NewHash(20);
  a = *PersonaAt(0);
  b = *PersonaAt(1);
  for (g = 0; g < nGames; g ++) {
    NewGame(pos);
    for (ply = 0; ply < nPlies; ply ++) {
      PersonaSet(pos.sdPlayer == 0 ? a : b);
      PersonaInstall();
      nDepth = PersonaDepthCap();
      if (nDepth > 5) {
        nDepth = 5;
      }
      mv = ThinkMove(pos, nDepth, 200, dwSeed, res);
      if (mv == 0) {
        printf("game %d: no legal move at ply %d (%s)\n", g + 1, ply, pos.IsMate() ? "mate" : "draw");
        break;
      }
      if (!pos.MakeMove(mv)) {
        printf("FAIL game %d ply %d illegal generated move %s\n", g + 1, ply, MoveStr(mv, szMove));
        return 1;
      }
      if (ply < 12) {
        printf("game %d ply %2d %s ", g + 1, ply, MoveStr(mv, szMove));
      }
      pos.PreEvaluate();
    }
    printf("\ngame %d done: %d plies, side=%s, material=%d\n", g + 1, pos.nMoveNum - 1,
        pos.sdPlayer == 0 ? "red" : "black", (int) pos.Material());
  }
  i = 0;
  return i;
}

static void Usage(void) {
  printf(
    "usage: xiangqi <mode> [options]\n"
    "  play    [--persona NAME] [--level 1-8] [--depth N] [--time MS] [--black]\n"
    "  proxy   --backend PATH [--proto ucci|uci] [--persona NAME] [--multipv N]\n"
    "  perft   [depth]\n"
    "  selfplay [games] [maxplies]\n"
    "  accept  [-v]\n"
    "  serve   (UCCI engine mode, for GUIs)\n"
    "  personas\n");
}


static void ApplySet(const char *szSpec) {
  char szBuf[512];
  char *lpTok, *lpEq;
  int nVal;
  strncpy(szBuf, szSpec, sizeof(szBuf) - 1);
  szBuf[sizeof(szBuf) - 1] = '\0';
  lpTok = strtok(szBuf, ",");
  while (lpTok != NULL) {
    lpEq = strchr(lpTok, '=');
    if (lpEq != NULL) {
      *lpEq = '\0';
      nVal = atoi(lpEq + 1);
      if (strcmp(lpTok, "aggression") == 0) g_persona.nAggression = nVal;
      else if (strcmp(lpTok, "solidity") == 0) g_persona.nSolidity = nVal;
      else if (strcmp(lpTok, "exchange") == 0) g_persona.nExchange = nVal;
      else if (strcmp(lpTok, "risk") == 0) g_persona.nRisk = nVal;
      else if (strcmp(lpTok, "initiative") == 0) g_persona.nInitiative = nVal;
      else if (strcmp(lpTok, "endgame") == 0) g_persona.nEndgame = nVal;
      else if (strcmp(lpTok, "blunder") == 0) g_persona.nBlunder = nVal;
      else if (strcmp(lpTok, "blindspot") == 0) g_persona.nBlindspot = nVal;
      else if (strcmp(lpTok, "noise") == 0) g_persona.nNoise = nVal;
      else if (strcmp(lpTok, "depthcap") == 0) g_persona.nDepthCap = nVal;
      else if (strcmp(lpTok, "timemul") == 0) g_persona.nTimeMul = nVal;
      else if (strcmp(lpTok, "temp") == 0) g_persona.nTemp = nVal;
      else if (strcmp(lpTok, "rating") == 0) g_persona.nRating = nVal;
      else if (strcmp(lpTok, "seed") == 0) g_persona.nSeed = nVal;
    }
    lpTok = strtok(NULL, ",");
  }
}

int RunPlay(int argc, char **argv) {
  PositionStruct pos;
  ThinkResult res;
  uint32_t dwSeed = 20261214;
  int i, mv, nDepth, nTimeMs = 0, bHumanRed = 1, nLevel = 0;
  bool bTimeFixed = false;
  const char *szSet = NULL;
  const Persona *p = PersonaAt(0);
  char szLine[256], szMove[8];

  for (i = 2; i < argc; i ++) {
    if (strcmp(argv[i], "--persona") == 0 && i + 1 < argc) {
      const Persona *q = PersonaFind(argv[++ i]);
      if (q == NULL) {
        printf("unknown persona: %s\n", argv[i]);
        return 2;
      }
      p = q;
    } else if (strcmp(argv[i], "--level") == 0 && i + 1 < argc) {
      nLevel = atoi(argv[++ i]);
    } else if (strcmp(argv[i], "--depth") == 0 && i + 1 < argc) {
      nDepth = atoi(argv[++ i]);
    } else if (strcmp(argv[i], "--black") == 0) {
      bHumanRed = 0;
    } else if (strcmp(argv[i], "--set") == 0 && i + 1 < argc) {
      szSet = argv[++ i];
    } else if (strcmp(argv[i], "--time") == 0 && i + 1 < argc) {
      nTimeMs = atoi(argv[++ i]);
      bTimeFixed = true;
    }
  }

  PreGenInit();
  NewHash(20);
  if (nLevel > 0) {
    PersonaUseRating(nLevel);
  } else {
    PersonaSet(*p);
  }
  if (szSet != NULL) {
    ApplySet(szSet);
  }
  PersonaInstall();
  nDepth = PersonaDepthCap();
  for (i = 2; i < argc; i ++) {
    if (strcmp(argv[i], "--depth") == 0 && i + 1 < argc) {
      nDepth = atoi(argv[i + 1]);
    }
  }
  if (!bTimeFixed) {
    nTimeMs = 600 + 200 * g_persona.nRating;
    nTimeMs = nTimeMs * g_persona.nTimeMul / 100;
  }

  NewGame(pos);
  printf("xiangqi persona engine - level %d (%s)\n", g_persona.nRating, g_persona.szDesc);
  printf("params: agg=%d sol=%d exc=%d risk=%d init=%d end=%d blunder=%d blind=0x%x noise=%d temp=%d depth=%d timemul=%d\n",
      g_persona.nAggression, g_persona.nSolidity, g_persona.nExchange, g_persona.nRisk,
      g_persona.nInitiative, g_persona.nEndgame, g_persona.nBlunder, g_persona.nBlindspot,
      g_persona.nNoise, g_persona.nTemp, nDepth, g_persona.nTimeMul);
  printf("you play %s. commands: <move> e.g. b2e2 | board | undo | hint | new | level N | persona NAME | quit\n",
      bHumanRed ? "red" : "black");
  PrintBoard(pos, 0);

  for (;;) {
    if (pos.IsMate()) {
      printf("checkmate. %s wins.\n", pos.sdPlayer == 0 ? "black" : "red");
      break;
    }
    if (pos.IsDraw() || pos.RepStatus(3) > 0) {
      printf("draw.\n");
      break;
    }
    if ((pos.sdPlayer == 0) == (bHumanRed != 0)) {
      printf("your move> ");
      fflush(stdout);
      if (fgets(szLine, sizeof(szLine), stdin) == NULL) {
        break;
      }
      szLine[strcspn(szLine, "\r\n")] = '\0';
      if (strcmp(szLine, "quit") == 0 || strcmp(szLine, "exit") == 0) {
        break;
      } else if (strcmp(szLine, "board") == 0) {
        PrintBoard(pos, 0);
        continue;
      } else if (strcmp(szLine, "new") == 0) {
        NewGame(pos);
        PrintBoard(pos, 0);
        continue;
      } else if (strcmp(szLine, "hint") == 0) {
        ThinkResult r2;
        SearchThink(pos, nDepth + 2, 800, r2);
        printf("hint: %s (depth %d, score %d)\n", MoveStr(r2.mvBest, szMove), r2.nDepth, r2.vlBest);
        continue;
      } else if (strcmp(szLine, "undo") == 0) {
        if (pos.nMoveNum > 1) {
          pos.UndoMakeMove();
          if (pos.nMoveNum > 1) {
            pos.UndoMakeMove();
          }
          pos.PreEvaluate();
          PrintBoard(pos, 0);
        }
        continue;
      } else if (strncmp(szLine, "level ", 6) == 0) {
        PersonaUseRating(atoi(szLine + 6));
        PersonaInstall();
        nDepth = PersonaDepthCap();
        printf("level set to %d, depth cap %d\n", g_persona.nRating, nDepth);
        continue;
      } else if (strncmp(szLine, "persona ", 8) == 0) {
        const Persona *q = PersonaFind(szLine + 8);
        if (q == NULL) {
          printf("unknown persona\n");
        } else {
          PersonaSet(*q);
          PersonaInstall();
          nDepth = PersonaDepthCap();
          printf("persona set to %s\n", g_persona.szName);
        }
        continue;
      }
      mv = ParseMove(pos, szLine);
      if (mv == 0) {
        printf("illegal or unknown move, try e.g. b2e2\n");
        continue;
      }
    } else {
      int64_t llStart = AppTime();
      mv = ThinkMove(pos, nDepth, nTimeMs, dwSeed, res);
      if (mv == 0) {
        printf("engine has no move\n");
        break;
      }
      printf("engine: %s  (depth %d, score %d, %d nodes, %lld ms)\n", MoveStr(mv, szMove),
          res.nDepth, res.vlBest, res.nNodes, (long long) (AppTime() - llStart));
    }
    if (!pos.MakeMove(mv)) {
      printf("internal error: illegal move %s\n", MoveStr(mv, szMove));
      break;
    }
    pos.PreEvaluate();
    PrintBoard(pos, mv);
  }
  return 0;
}
