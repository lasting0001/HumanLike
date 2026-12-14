/*
 * main_engine.cpp - release entry point: protocol only, no extra modes.
 */
#include <string.h>
#include <stdio.h>
#include "params.h"

int main(int argc, char **argv) {
  if (argc > 1 && (strcmp(argv[1], "--version") == 0 || strcmp(argv[1], "-v") == 0)) {
    printf("HumanLike v0.2\n");
    return 0;
  }
  return HlProtocolRun();
}
