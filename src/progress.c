#include "progress.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *const ASSET_NAME[ASSETS + 1] = {
    "",
    "A1 Регистрация садовника",
    "A2 Грядка",
    "A3 Самонаводящийся горох",
    "A4 Ресурсы огорода",
    "A5 Табличка и сохранения",
};

/* Critical 300 · High 200 · Medium 100 — см. BOUNTY.md */
const int ASSET_PAYOUT[ASSETS + 1] = { 0, 300, 200, 100, 100, 300 };

static int *slot(Progress *pr, const char *key, int idx)
{
    if (strcmp(key, "won") == 0 && idx >= 1 && idx <= GOLDEN_LEVEL)
        return &pr->won[idx];
    if (idx < 1 || idx > ASSETS)
        return NULL;
    if (strcmp(key, "trophy") == 0) return &pr->trophy[idx];
    if (strcmp(key, "bounty") == 0) return &pr->bounty[idx];
    if (strcmp(key, "fixed") == 0)  return &pr->fixed[idx];
    if (strcmp(key, "hints") == 0)  return &pr->hints[idx];
    return NULL;
}

void progress_load(Progress *pr)
{
    memset(pr, 0, sizeof *pr);
    FILE *f = fopen(PROGRESS_FILE, "r");
    if (!f)
        return;

    char line[96];
    while (fgets(line, sizeof line, f)) {
        char *eq = strchr(line, '=');
        if (!eq)
            continue;
        *eq = '\0';
        const char *value = eq + 1;

        if (strcmp(line, "rep") == 0) {
            pr->rep = atoi(value);
        } else if (strcmp(line, "lastsave") == 0) {
            pr->lastsave = strtoull(value, NULL, 16);
        } else {
            size_t k = strcspn(line, "0123456789");
            int idx = atoi(line + k);
            line[k] = '\0';
            int *p = slot(pr, line, idx);
            if (p)
                *p = atoi(value);
        }
    }
    fclose(f);
}

/*
 * Сохранить то, что меняет игра (победы, трофеи, lastsave).
 * Поля, которые пишут скрипты (bounty, fixed, hints, rep), берём с диска:
 * пока шла игра, их мог обновить make check / make submit.
 */
void progress_save(const Progress *pr)
{
    Progress disk;
    progress_load(&disk);

    FILE *f = fopen(PROGRESS_FILE, "w");
    if (!f)
        return;
    for (int d = 1; d <= GOLDEN_LEVEL; d++)
        fprintf(f, "won%d=%d\n", d, pr->won[d] || disk.won[d]);
    for (int a = 1; a <= ASSETS; a++) {
        fprintf(f, "trophy%d=%d\n", a, pr->trophy[a] || disk.trophy[a]);
        fprintf(f, "bounty%d=%d\n", a, disk.bounty[a]);
        fprintf(f, "fixed%d=%d\n", a, disk.fixed[a]);
        fprintf(f, "hints%d=%d\n", a, disk.hints[a]);
    }
    fprintf(f, "rep=%d\n", disk.rep);
    fprintf(f, "lastsave=%016" PRIx64 "\n", pr->lastsave);
    fclose(f);
}

int progress_asset_score(const Progress *pr, int a)
{
    int s = pr->bounty[a] + (pr->fixed[a] ? SCORE_FIXED : 0) - pr->hints[a] * SCORE_HINT;
    return s < 0 ? 0 : s;
}

int progress_total(const Progress *pr)
{
    int s = pr->rep;
    for (int a = 1; a <= ASSETS; a++)
        s += progress_asset_score(pr, a);
    return s;
}

/* Обычный день открыт, если пройден предыдущий. */
bool progress_day_unlocked(const Progress *pr, int day)
{
    return day == 1 || (day <= DAYS && pr->won[day - 1]);
}
