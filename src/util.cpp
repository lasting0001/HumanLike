/*
 * util.cpp - small helpers shared by the release engine and the test runner
 */
#include <string.h>
#include "../vendor/eleeye-official/base/base2.h"
#include "app.h"

#ifdef _WIN32
  #include <windows.h>
#endif

const char *MoveStr(int mv, char *szBuf) {
  uint32_t dw = MOVE_COORD(mv);
  memcpy(szBuf, &dw, 4);
  szBuf[4] = '\0';
  return szBuf;
}

int64_t AppTime(void) {
  return GetTime();
}

const char *SelfPath(void) {
  static char szSelf[1024];
#ifdef _WIN32
  GetModuleFileNameA(NULL, szSelf, sizeof(szSelf));
#else
  strcpy(szSelf, "HumanLike");
#endif
  return szSelf;
}
