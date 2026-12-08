/* Прогресс тренажёра (.progress): победы, трофеи, выплаты, патчи, подсказки, репутация. */
#ifndef PROGRESS_H
#define PROGRESS_H

#include "game.h"

#include <stdint.h>

#define PROGRESS_FILE ".progress"
#define ASSETS        5 /* активы A1..A5 программы баг-баунти */

#define SCORE_FIXED  100
#define SCORE_HINT   20
#define SCORE_MAX    (300 + 200 + 100 + 100 + 300 + ASSETS * SCORE_FIXED)

typedef struct {
    int      won[GOLDEN_LEVEL + 1];
    int      trophy[ASSETS + 1];
    int      bounty[ASSETS + 1];
    int      fixed[ASSETS + 1];
    int      hints[ASSETS + 1];
    int      rep;
    uint64_t lastsave;
} Progress;

/* Активы программы: название и выплата за подтверждённый отчёт */
extern const char *const ASSET_NAME[ASSETS + 1];
extern const int         ASSET_PAYOUT[ASSETS + 1];

void progress_load(Progress *pr);
void progress_save(const Progress *pr);
int  progress_asset_score(const Progress *pr, int asset);
int  progress_total(const Progress *pr);
bool progress_day_unlocked(const Progress *pr, int day);

#endif
