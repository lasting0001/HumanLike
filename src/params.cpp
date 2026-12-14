/*
 * params.cpp - parameter registry, defaults and application rules
 *
 * Semantics:
 *   Persona  selects the playing style (aggression/solidity/exchange/risk/initiative/endgame)
 *   Level    selects the skill ladder (rating + noise/blunder/temp/blindspot defaults, depth auto)
 *   the individual spin options override whatever Persona/Level set
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "app.h"
#include "params.h"
#include "../vendor/eleeye-official/eleeye/hash.h"

int g_nHashMB = 20;
int g_nMultiPV = 1;
int g_nUseBook = 0;
char g_szBookFile[1024] = "-";
int g_nSeed = 20261214;

static int g_nLevel = 5;
static int g_nDepth = 0;
static int g_nTimeMul = 100;

static const char *const cszPersonaList = "steady|fierce|subtle|exchange|blitz|grinder";

static HlParam g_aParams[] = {
  { "Persona",    HL_COMBO,  0,   0,   0,   "steady", cszPersonaList, NULL, 1 },
  { "Level",      HL_SPIN,   5,   1,   8,   NULL,     NULL,           &g_nLevel, 2 },
  { "Depth",      HL_SPIN,   0,   0,   20,  NULL,     NULL,           &g_nDepth, 0 },
  { "Temp",       HL_SPIN,   35,  0,   100, NULL,     NULL,           &g_persona.nTemp, 0 },
  { "Noise",      HL_SPIN,   24,  0,   100, NULL,     NULL,           &g_persona.nNoise, 0 },
  { "Blunder",    HL_SPIN,   14,  0,   100, NULL,     NULL,           &g_persona.nBlunder, 0 },
  { "Blindspot",  HL_SPIN,   2,   0,   15,  NULL,     NULL,           &g_persona.nBlindspot, 0 },
  { "Aggression", HL_SPIN,   35,  0,   100, NULL,     NULL,           &g_persona.nAggression, 0 },
  { "Solidity",   HL_SPIN,   80,  0,   100, NULL,     NULL,           &g_persona.nSolidity, 0 },
  { "Exchange",   HL_SPIN,   60,  0,   100, NULL,     NULL,           &g_persona.nExchange, 0 },
  { "Risk",       HL_SPIN,   30,  0,   100, NULL,     NULL,           &g_persona.nRisk, 0 },
  { "Initiative", HL_SPIN,   45,  0,   100, NULL,     NULL,           &g_persona.nInitiative, 0 },
  { "Endgame",    HL_SPIN,   65,  0,   100, NULL,     NULL,           &g_persona.nEndgame, 0 },
  { "TimeMul",    HL_SPIN,   100, 20,  300, NULL,     NULL,           &g_nTimeMul, 0 },
  { "Seed",       HL_SPIN,   20261214, 0, 1000000000, NULL, NULL,     &g_nSeed, 0 },
  { "MultiPV",    HL_SPIN,   1,   1,   8,   NULL,     NULL,           NULL, 3 },
  { "Hash",       HL_SPIN,   20,  16,  1024, NULL,    NULL,           NULL, 4 },
  { "UseBook",    HL_CHECK,  0,   0,   1,   NULL,     NULL,           NULL, 6 },
  { "BookFile",   HL_STRING, 0,   0,   0,   "-",      NULL,           NULL, 5 }
};

int HlParamCount(void) {
  return (int) (sizeof(g_aParams) / sizeof(g_aParams[0]));
}

const HlParam *HlParamAt(int nIndex) {
  if (nIndex < 0 || nIndex >= HlParamCount()) {
    return NULL;
  }
  return &g_aParams[nIndex];
}

static int MbToLog2(int nMb) {
  int nLog = 19;
  while (nMb > 1) {
    nMb /= 2;
    nLog ++;
  }
  return nLog < 24 ? 24 : nLog;
}

static void ApplyLevel(int nRating) {
  int nAgg = g_persona.nAggression;
  int nSol = g_persona.nSolidity;
  int nExc = g_persona.nExchange;
  int nRsk = g_persona.nRisk;
  int nIni = g_persona.nInitiative;
  int nEnd = g_persona.nEndgame;
  PersonaUseRating(nRating);
  g_persona.nAggression = nAgg;
  g_persona.nSolidity = nSol;
  g_persona.nExchange = nExc;
  g_persona.nRisk = nRsk;
  g_persona.nInitiative = nIni;
  g_persona.nEndgame = nEnd;
  g_persona.nDepthCap = g_nDepth;
  PersonaInstall();
}

static void ApplyPersona(const char *szName) {
  const Persona *q = PersonaFind(szName);
  if (q == NULL) {
    return;
  }
  g_persona.nAggression = q->nAggression;
  g_persona.nSolidity = q->nSolidity;
  g_persona.nExchange = q->nExchange;
  g_persona.nRisk = q->nRisk;
  g_persona.nInitiative = q->nInitiative;
  g_persona.nEndgame = q->nEndgame;
  PersonaInstall();
}

bool HlParamSet(const char *szName, const char *szValue) {
  int i, nVal;
  const HlParam *p = NULL;
  for (i = 0; i < HlParamCount(); i ++) {
    if (strcmp(g_aParams[i].szName, szName) == 0) {
      p = &g_aParams[i];
      break;
    }
  }
  if (p == NULL) {
    return false;
  }
  switch (p->nSpecial) {
  case 1:
    ApplyPersona(szValue);
    return true;
  case 2:
    nVal = atoi(szValue);
    if (nVal < 1) nVal = 1;
    if (nVal > 8) nVal = 8;
    g_nLevel = nVal;
    ApplyLevel(nVal);
    return true;
  case 3:
    nVal = atoi(szValue);
    if (nVal < 1) nVal = 1;
    if (nVal > 8) nVal = 8;
    g_nMultiPV = nVal;
    return true;
  case 4:
    nVal = atoi(szValue);
    if (nVal < 16) nVal = 16;
    if (nVal > 1024) nVal = 1024;
    g_nHashMB = nVal;
    DelHash();
    NewHash(MbToLog2(nVal));
    return true;
  case 5:
    strncpy(g_szBookFile, szValue, sizeof(g_szBookFile) - 1);
    g_szBookFile[sizeof(g_szBookFile) - 1] = '\0';
    return true;
  case 6:
    g_nUseBook = (strcmp(szValue, "true") == 0 || strcmp(szValue, "on") == 0 || atoi(szValue) != 0) ? 1 : 0;
    return true;
  default:
    break;
  }
  if (p->eType == HL_STRING) {
    return true;
  }
  nVal = atoi(szValue);
  if (p->eType == HL_CHECK) {
    nVal = (strcmp(szValue, "true") == 0 || strcmp(szValue, "on") == 0 || nVal != 0) ? 1 : 0;
  }
  if (nVal < p->nMin) nVal = p->nMin;
  if (nVal > p->nMax) nVal = p->nMax;
  if (p->pInt != NULL) {
    *p->pInt = nVal;
    if (p->pInt == &g_nDepth) {
      g_persona.nDepthCap = g_nDepth;
    }
    if (p->pInt == &g_nSeed) {
      g_persona.nSeed = g_nSeed;
    }
    PersonaInstall();
  }
  return true;
}

void HlParamsInit(void) {
  PersonaSet(*PersonaAt(0));
  ApplyPersona("steady");
  ApplyLevel(5);
  g_nDepth = 0;
  g_nTimeMul = 100;
  g_nSeed = 20261214;
  g_persona.nSeed = g_nSeed;
  g_nMultiPV = 1;
  g_nHashMB = 20;
  g_nUseBook = 0;
  strcpy(g_szBookFile, "-");
  NewHash(MbToLog2(g_nHashMB));
}

void HlParamsDeclareUci(void) {
  int i, n;
  const HlParam *p;
  for (i = 0; i < HlParamCount(); i ++) {
    p = &g_aParams[i];
    if (p->eType == HL_SPIN) {
      printf("option name %s type spin default %d min %d max %d\n", p->szName, p->nDefault, p->nMin, p->nMax);
    } else if (p->eType == HL_CHECK) {
      printf("option name %s type check default %s\n", p->szName, p->nDefault != 0 ? "true" : "false");
    } else if (p->eType == HL_STRING) {
      printf("option name %s type string default %s\n", p->szName, p->szDefault);
    } else if (p->eType == HL_COMBO) {
      char szBuf[512];
      const char *lp;
      strncpy(szBuf, p->szCombo, sizeof(szBuf) - 1);
      szBuf[sizeof(szBuf) - 1] = '\0';
      printf("option name %s type combo default %s", p->szName, p->szDefault);
      lp = strtok(szBuf, "|");
      while (lp != NULL) {
        printf(" var %s", lp);
        lp = strtok(NULL, "|");
      }
      printf("\n");
    }
  }
  fflush(stdout);
}

void HlParamsDeclareUcci(void) {
  int i;
  const HlParam *p;
  for (i = 0; i < HlParamCount(); i ++) {
    p = &g_aParams[i];
    if (p->eType == HL_SPIN) {
      printf("option %s type spin default %d min %d max %d\n", p->szName, p->nDefault, p->nMin, p->nMax);
    } else if (p->eType == HL_CHECK) {
      printf("option %s type check default %s\n", p->szName, p->nDefault != 0 ? "true" : "false");
    } else if (p->eType == HL_STRING) {
      printf("option %s type string default %s\n", p->szName, p->szDefault);
    } else if (p->eType == HL_COMBO) {
      char szBuf[512];
      const char *lp;
      strncpy(szBuf, p->szCombo, sizeof(szBuf) - 1);
      szBuf[sizeof(szBuf) - 1] = '\0';
      printf("option %s type combo", p->szName);
      lp = strtok(szBuf, "|");
      while (lp != NULL) {
        printf(" var %s", lp);
        lp = strtok(NULL, "|");
      }
      printf(" default %s\n", p->szDefault);
    }
  }
  fflush(stdout);
}
