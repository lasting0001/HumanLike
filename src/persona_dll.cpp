/*
 * persona_dll.cpp - example external evaluator (ElephantEye 3.15 ABI).
 * Proves the restored evalapi injection path: writes a marker file on first call.
 */
#include <stdio.h>
#include "../vendor/eleeye-official/eleeye/position.h"

static bool g_bMarked = false;

static void Mark(void) {
  FILE *fp;
  if (g_bMarked) {
    return;
  }
  g_bMarked = true;
  fp = fopen("eval_called.marker", "w");
  if (fp != NULL) {
    fprintf(fp, "external evaluator invoked\n");
    fclose(fp);
  }
}

extern "C" __declspec(dllexport) const char *GetEngineName(void) {
  return "persona-eval-demo";
}

extern "C" __declspec(dllexport) int __cdecl Evaluate(const PositionStruct *lppos, int vlAlpha, int vlBeta) {
  int vl;
  (void) vlAlpha;
  (void) vlBeta;
  Mark();
  vl = (int) lppos->vlWhite - (int) lppos->vlBlack;
  return lppos->sdPlayer == 0 ? vl : -vl;
}
