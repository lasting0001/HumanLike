/*
 * main_test.cpp - entry point of the internal test runner (not shipped)
 */
#include <stdio.h>
#include <string.h>
#include "app.h"

int main(int argc, char **argv) {
  if (argc < 2) {
    printf("humanlike_test: perft [d] | selfplay [games] [plies] | play | accept [log] [target.exe]\n");
    return 1;
  }
  if (strcmp(argv[1], "perft") == 0) {
    return RunPerft(argc, argv);
  }
  if (strcmp(argv[1], "selfplay") == 0) {
    return RunSelfPlay(argc, argv);
  }
  if (strcmp(argv[1], "play") == 0) {
    return RunPlay(argc, argv);
  }
  if (strcmp(argv[1], "accept") == 0) {
    return RunAccept(argc, argv);
  }
  printf("unknown mode: %s\n", argv[1]);
  return 1;
}
