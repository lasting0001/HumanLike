/*
 * persona.cpp - human-like evaluation and move selection
 *
 * Design rule: strength is controlled by search depth (depth cap), human-ness by
 * evaluation weights, perceptual noise, blindspots and sampling temperature.
 */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "app.h"

#ifndef __cdecl
#define __cdecl
#endif

Persona g_persona;

static const Persona g_presets[] = {
  { "steady", "steady veteran: solid, low risk, good endgame", 5, 35, 80, 60, 30, 45, 65, 8, 0, 12, 0, 100, 25, 20260101 },
  { "fierce", "fierce attacker: grabs initiative, risky, more slips", 5, 85, 35, 35, 80, 80, 45, 15, BS_PIN, 20, 0, 95, 45, 20260202 },
  { "subtle", "subtle grinder: creates weaknesses, avoids trades", 6, 50, 60, 20, 45, 70, 70, 12, 0, 10, 0, 110, 30, 20260303 },
  { "exchange", "exchanger: trades on sight, heads for endgame", 5, 40, 65, 95, 25, 30, 80, 8, 0, 10, 0, 100, 20, 20260404 },
  { "blitz", "blitz raider: fast moves, little deep thought", 4, 75, 40, 50, 65, 70, 40, 25, 0, 30, 0, 55, 55, 20260505 },
  { "grinder", "slow grinder: thinks long, strong late", 7, 45, 70, 55, 30, 55, 85, 6, 0, 6, 0, 155, 15, 20260606 }
};

static int g_nRatingNoise[9] = { 0, 55, 45, 38, 30, 24, 18, 12, 8 };

int PersonaCount(void) {
  return (int) (sizeof(g_presets) / sizeof(g_presets[0]));
}

const Persona *PersonaAt(int nIndex) {
  if (nIndex < 0 || nIndex >= PersonaCount()) {
    return &g_presets[0];
  }
  return &g_presets[nIndex];
}

const Persona *PersonaFind(const char *szName) {
  int i;
  if (szName == NULL) {
    return &g_presets[0];
  }
  for (i = 0; i < PersonaCount(); i ++) {
    if (strcmp(szName, g_presets[i].szName) == 0) {
      return &g_presets[i];
    }
  }
  return NULL;
}

void PersonaSet(const Persona &p) {
  g_persona = p;
}

// derive a simple ladder profile from amateur level 1..8
void PersonaUseRating(int nRating) {
  Persona p = g_presets[0];
  if (nRating < 1) {
    nRating = 1;
  }
  if (nRating > 8) {
    nRating = 8;
  }
  p.szName = "ladder";
  p.szDesc = "auto generated from rating";
  p.nRating = nRating;
  p.nAggression = 50;
  p.nSolidity = 50;
  p.nExchange = 50;
  p.nRisk = 50;
  p.nInitiative = 50;
  p.nEndgame = 50 + nRating * 4;
  p.nBlunder = 34 - nRating * 4;      // 30 -> 2
  p.nBlindspot = (nRating <= 3 ? (BS_PIN | BS_BACKCANNON) : (nRating <= 5 ? BS_BACKCANNON : 0));
  p.nNoise = g_nRatingNoise[nRating];
  p.nDepthCap = 0;
  p.nTimeMul = 100;
  p.nTemp = 60 - nRating * 5;         // 55 -> 20
  p.nSeed = 20260000 + nRating;
  g_persona = p;
}

static uint32_t Hash32(uint32_t x) {
  x ^= x >> 16;
  x *= 0x7feb352dU;
  x ^= x >> 15;
  x *= 0x846ca68bU;
  x ^= x >> 16;
  return x;
}

static int Scale(int vlTerm, int nPercent) {
  if (nPercent < 50) {
    nPercent = 50;
  }
  if (nPercent > 150) {
    nPercent = 150;
  }
  return vlTerm * nPercent / 100;
}

// the injected evaluator: native terms with persona weights, blindspots and noise
int PersonaEval(const PositionStruct *lppos, int vlAlpha, int vlBeta) {
  const Persona &p = g_persona;
  int vl, t1, t2, t3, t4, f1, f2, f3, f4, vlNoise;
  bool bNoBlind;

  vl = lppos->Material();
  t1 = lppos->AdvisorShape();
  t2 = lppos->StringHold();
  t3 = lppos->RookMobility();
  t4 = lppos->KnightTrap();

  bNoBlind = (p.nBlindspot == 0) && (p.nNoise == 0);

  // lazy cutoffs are only safe when no perceptual noise is added
  if (bNoBlind) {
    if (vl + 200 <= vlAlpha) return vl + 200;
    if (vl - 200 >= vlBeta) return vl - 200;
  }

  if ((p.nBlindspot & BS_PIN) != 0) {
    t2 = t2 * 3 / 10;
  }
  if ((p.nBlindspot & BS_BACKCANNON) != 0) {
    t1 = t1 * 4 / 10;
  }
  if ((p.nBlindspot & BS_KNIGHT) != 0) {
    t4 = t4 * 3 / 10;
  }
  if ((p.nBlindspot & BS_ROOKMOB) != 0) {
    t3 = t3 * 4 / 10;
  }

  f1 = 100 + p.nSolidity - 50;
  f2 = 100 + (p.nAggression - 50) + (50 - p.nExchange) / 2;
  f3 = 100 + (p.nInitiative - 50);
  f4 = 100 + (p.nEndgame - 50);

  vl += Scale(t1, f1);
  vl += Scale(t2, f2);
  vl += Scale(t3, f3);
  vl += Scale(t4, f4);
  vl += PreEval.vlAdvanced * (p.nInitiative - 50) / 100;

  if (p.nNoise > 0) {
    uint32_t dw = Hash32(lppos->zobr.dwKey ^ (uint32_t) p.nSeed);
    vlNoise = ((int) (dw % 2001) - 1000) * p.nNoise * 6 / 10000;
    vl += vlNoise;
  }
  return vl;
}

void PersonaInstall(void) {
  Search.Evaluate = PersonaEval;
}

int PersonaDepthCap(void) {
  int n;
  if (g_persona.nDepthCap > 0) {
    return g_persona.nDepthCap;
  }
  n = g_persona.nRating;
  if (n < 1) n = 1;
  if (n > 8) n = 8;
  return 2 + n;                       // level 1..8 -> depth 3..10
}

static uint32_t NextRand(uint32_t &dwSeed) {
  dwSeed ^= dwSeed << 13;
  dwSeed ^= dwSeed >> 17;
  dwSeed ^= dwSeed << 5;
  return dwSeed;
}

int SelectMove(PositionStruct &pos, const ThinkResult &res, uint32_t &dwSeed) {
  const Persona &p = g_persona;
  int i, n, vlMax, nMargin, nCand, vl;
  int idx[MAX_GEN_MOVES], vlScored[MAX_GEN_MOVES];
  double dSum, dW, dPick;
  bool bCap;

  n = res.nCount;
  if (n <= 0) {
    return 0;
  }
  if (n == 1) {
    return res.wmv[0];
  }

  vlMax = res.wvl[0];
  for (i = 1; i < n; i ++) {
    if (res.wvl[i] > vlMax) {
      vlMax = res.wvl[i];
    }
  }
  nMargin = 60 - p.nRating * 6 + p.nRisk / 5;
  if (nMargin < 20) {
    nMargin = 20;
  }

  // candidate set: moves a human of this level would even consider
  nCand = 0;
  for (i = 0; i < n; i ++) {
    if (res.wvl[i] < vlMax - nMargin) {
      continue;
    }
    vl = res.wvl[i];
    bCap = (pos.ucpcSquares[DST(res.wmv[i])] != 0);
    if (bCap) {
      vl += (p.nAggression + p.nExchange - 100) / 5;
    }
    if (pos.MakeMove(res.wmv[i])) {
      if (pos.LastMove().ChkChs > 0) {
        vl += (p.nAggression - 50) / 4;
      }
      pos.UndoMakeMove();
    }
    idx[nCand] = i;
    vlScored[nCand] = vl;
    nCand ++;
  }
  if (nCand <= 0) {
    return res.wmv[0];
  }

  // human slip: pick another plausible move, not a random legal one
  if (p.nBlunder > 0 && nCand > 1 && (int) (NextRand(dwSeed) % 100) < p.nBlunder) {
    return res.wmv[idx[NextRand(dwSeed) % nCand]];
  }
  if (p.nTemp <= 0) {
    int nBest = 0;
    for (i = 1; i < nCand; i ++) {
      if (vlScored[i] > vlScored[nBest]) {
        nBest = i;
      }
    }
    return res.wmv[idx[nBest]];
  }

  dSum = 0.0;
  for (i = 0; i < nCand; i ++) {
    dW = exp((double) (vlScored[i] - vlMax) / (5.0 + p.nTemp * 0.45));
    dSum += dW;
  }
  if (dSum <= 0.0) {
    return res.wmv[idx[0]];
  }
  dPick = (double) (NextRand(dwSeed) % 1000000) / 1000000.0 * dSum;
  for (i = 0; i < nCand; i ++) {
    dW = exp((double) (vlScored[i] - vlMax) / (5.0 + p.nTemp * 0.45));
    dPick -= dW;
    if (dPick <= 0.0) {
      return res.wmv[idx[i]];
    }
  }
  return res.wmv[idx[0]];
}
