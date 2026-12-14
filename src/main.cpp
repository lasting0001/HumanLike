/*
 * main.cpp - single binary dispatch
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "app.h"
#include "../vendor/eleeye-official/base/base2.h"

#ifdef _WIN32
  #include <windows.h>
#endif

static char g_szSelf[1024];

const char *SelfPath(void) {
#ifdef _WIN32
  GetModuleFileNameA(NULL, g_szSelf, sizeof(g_szSelf));
#else
  strcpy(g_szSelf, "xiangqi");
#endif
  return g_szSelf;
}

int64_t AppTime(void) {
  return GetTime();
}

static void PrintPersonas(void) {
  int i;
  const Persona *p;
  printf("%-9s %-4s %-6s %s\n", "name", "lvl", "depth", "description");
  for (i = 0; i < PersonaCount(); i ++) {
    p = PersonaAt(i);
    printf("%-9s %-4d %-6d %s\n", p->szName, p->nRating, p->nDepthCap > 0 ? p->nDepthCap : 2 + p->nRating, p->szDesc);
  }
}

static void Usage(void) {
  printf(
    "xiangqi persona engine (ElephantEye 3.31 core, LGPL-2.1)\n"
    "usage: xiangqi <mode> [options]\n\n"
    "  play      [--persona NAME] [--level 1-8] [--depth N] [--time MS] [--black]\n"
    "  proxy     --backend PATH [--proto ucci|uci] [--persona NAME]\n"
    "  perft     [depth]            movegen self test\n"
    "  selfplay  [games] [plies]    persona vs persona legality test\n"
    "  accept    [-v]               full acceptance suite\n"
    "  serve                        UCCI engine mode (for XQWizard/other GUIs)\n"
    "  uci                          UCI engine mode (for UCI GUIs)\n"
    "  personas                     list built-in personas\n");
}

int main(int argc, char **argv) {
  const char *szMode;
  setvbuf(stdout, NULL, _IONBF, 0);
  if (argc < 2) {
    Usage();
    return 1;
  }
  szMode = argv[1];
  if (strcmp(szMode, "play") == 0) {
    return RunPlay(argc, argv);
  } else if (strcmp(szMode, "proxy") == 0) {
    return RunProxy(argc, argv);
  } else if (strcmp(szMode, "perft") == 0) {
    return RunPerft(argc, argv);
  } else if (strcmp(szMode, "selfplay") == 0) {
    return RunSelfPlay(argc, argv);
  } else if (strcmp(szMode, "accept") == 0) {
    return RunAccept(argc, argv);
  } else if (strcmp(szMode, "serve") == 0) {
    return UcciMain();
  } else if (strcmp(szMode, "uci") == 0 || strcmp(szMode, "uci-engine") == 0) {
    return RunUciEngine(argc, argv);
  } else if (strcmp(szMode, "uci-stub") == 0) {
    return RunUciStub(argc, argv);
  } else if (strcmp(szMode, "personas") == 0) {
    PrintPersonas();
    return 0;
  } else if (strcmp(szMode, "-h") == 0 || strcmp(szMode, "--help") == 0 || strcmp(szMode, "help") == 0) {
    Usage();
    return 0;
  }
  Usage();
  return 1;
}
