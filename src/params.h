/*
 * params.h - one registry that drives both UCI and UCCI option declarations.
 * Every externally visible parameter lives here exactly once.
 */
#ifndef HL_PARAMS_H
#define HL_PARAMS_H

#include <stdint.h>
#include "../vendor/eleeye-official/eleeye/position.h"

enum HlParamType {
  HL_SPIN,
  HL_CHECK,
  HL_STRING,
  HL_COMBO
};

struct HlParam {
  const char *szName;
  HlParamType eType;
  int nDefault;
  int nMin;
  int nMax;
  const char *szDefault;      // for string/combo
  const char *szCombo;        // '|' separated for combo
  int *pInt;                  // spin/check storage
  int nSpecial;               // 0 normal, 1 Persona, 2 Level, 3 MultiPV, 4 Hash, 5 BookFile, 6 UseBook
};

extern int g_nHashMB;
extern int g_nMultiPV;
extern int g_nUseBook;
extern char g_szBookFile[1024];
extern int g_nSeed;

int HlParamCount(void);
const HlParam *HlParamAt(int nIndex);
bool HlParamSet(const char *szName, const char *szValue);
void HlParamsInit(void);

void HlParamsDeclareUci(void);
void HlParamsDeclareUcci(void);

// protocol entry point (auto detects UCI vs UCCI from the first command line)
int HlProtocolRun(void);

#endif
