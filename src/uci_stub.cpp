/*
 * uci_stub.cpp - minimal UCI backend used only to test the proxy.
 * Emits three near-equal MultiPV candidates so sampling can be verified.
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "app.h"
#include "../vendor/eleeye-official/base/pipe.h"

int RunUciStub(int argc, char **argv) {
  PositionStruct pos;
  char szLine[LINE_INPUT_MAX_CHAR];
  char szMove[8];
  MoveStruct mvs[MAX_GEN_MOVES];
  int i, n, nCount;
  (void) argc;
  (void) argv;
  PreGenInit();
  pos.FromFen(cszStartFen);
  pos.nDistance = 0;
  pos.PreEvaluate();
  setvbuf(stdout, NULL, _IONBF, 0);

  while (fgets(szLine, sizeof(szLine), stdin) != NULL) {
    szLine[strcspn(szLine, "\r\n")] = '\0';
    if (strcmp(szLine, "uci") == 0) {
      printf("id name uci-stub\n");
      printf("id author persona-engine test\n");
      printf("option name MultiPV type spin default 3 min 1 max 8\n");
      printf("option name Hash type spin default 16 min 1 max 1024\n");
      printf("uciok\n");
    } else if (strcmp(szLine, "isready") == 0) {
      printf("readyok\n");
    } else if (strncmp(szLine, "position startpos", 17) == 0) {
      pos.FromFen(cszStartFen);
      pos.nDistance = 0;
      pos.PreEvaluate();
    } else if (strncmp(szLine, "position fen ", 13) == 0) {
      pos.FromFen(szLine + 13);
      pos.nDistance = 0;
      pos.PreEvaluate();
    } else if (strncmp(szLine, "go ", 3) == 0) {
      int nBest[MAX_GEN_MOVES];
      n = pos.GenAllMoves(mvs);
      nCount = 0;
      for (i = 0; i < n && nCount < 3; i ++) {
        if (!pos.MakeMove(mvs[i].wmv)) {
          continue;
        }
        pos.UndoMakeMove();
        nBest[nCount ++] = mvs[i].wmv;
      }
      for (i = 0; i < nCount; i ++) {
        printf("info depth 2 seldepth 2 multipv %d score cp %d pv %s\n", i + 1, 30 - i,
            MoveStr(nBest[i], szMove));
      }
      if (nCount > 0) {
        printf("bestmove %s\n", MoveStr(nBest[0], szMove));
      } else {
        printf("bestmove (none)\n");
      }
      fflush(stdout);
    } else if (strcmp(szLine, "quit") == 0) {
      break;
    }
  }
  return 0;
}
