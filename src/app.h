/*
 * app.h - human-like xiangqi engine front-end (persona layer)
 * Built on top of ElephantEye 3.31 (LGPL-2.1) with an injected Evaluate hook.
 */
#ifndef XQ_APP_H
#define XQ_APP_H

#include <stdint.h>
#include "../vendor/eleeye-official/eleeye/position.h"
#include "../vendor/eleeye-official/eleeye/search.h"

#ifdef __cplusplus
extern "C" {
#endif
int UcciMain(void);
#ifdef __cplusplus
}
#endif

// ---------------- persona ----------------
enum {
  BS_PIN = 1,          // blind to hidden pins
  BS_BACKCANNON = 2,   // blind to bottom-rank cannon / king gate
  BS_KNIGHT = 4,       // blind to trapped knights
  BS_ROOKMOB = 8       // blind to rook mobility
};

struct Persona {
  const char *szName;
  const char *szDesc;
  int nRating;                          // 1..8 -> amateur level 1..8
  int nAggression, nSolidity, nExchange, nRisk, nInitiative, nEndgame; // 0..100
  int nBlunder;                         // 0..100 percent chance per move
  int nBlindspot;                       // BS_* bit mask
  int nNoise;                           // 0..100 -> +-60 centipawns
  int nDepthCap;                        // 0 = derive from rating
  int nTimeMul;                         // percent, 100 = normal
  int nTemp;                            // 0..100 sampling temperature
  int nSeed;
};

extern Persona g_persona;

int PersonaCount(void);
const Persona *PersonaAt(int nIndex);
const Persona *PersonaFind(const char *szName);
void PersonaSet(const Persona &p);
void PersonaUseRating(int nRating);
void PersonaInstall(void);
int PersonaDepthCap(void);
int PersonaEval(const PositionStruct *lppos, int vlAlpha, int vlBeta);

// ---------------- move selection ----------------
int SelectMove(PositionStruct &pos, const ThinkResult &res, uint32_t &dwSeed);

// ---------------- board io ----------------
void PrintBoard(const PositionStruct &pos, int nLastMove);
const char *MoveStr(int mv, char *szBuf);
int ParseMove(PositionStruct &pos, const char *szText);

// ---------------- modes ----------------
int RunPlay(int argc, char **argv);
int RunProxy(int argc, char **argv);
int RunPerft(int argc, char **argv);
int RunSelfPlay(int argc, char **argv);
int RunAccept(int argc, char **argv);
int RunUciStub(int argc, char **argv);
int RunUciEngine(int argc, char **argv);

// ---------------- misc ----------------
uint64_t Perft(PositionStruct &pos, int nDepth);
int64_t AppTime(void);
const char *SelfPath(void);

#endif
