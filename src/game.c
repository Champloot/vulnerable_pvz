/*
 * game.c — дни кампании, игровой тик, сейф.
 */
#include "game.h"
#include "alloc.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* ===================== дни кампании ===================== */

static const struct {
    const char *title;
    const char *briefing;
} DAYS_INFO[GOLDEN_LEVEL + 1] = {
    [1] = { "Знакомство",
            "Представься садовнику-наставнику и отбейся от первых зомби.\n"
            "Экономика огорода строгая: каждое солнце на счету." },
    [2] = { "Ровные грядки",
            "Грядка — 5 рядов по 9 клеток. Газонокосилки слева — последний\n"
            "рубеж. Береги их: если косилка уехала, второй раз не спасёт." },
    [3] = { "Самонаводчики",
            "Новое растение — Самонаводчик [4]. Его горох запоминает цель\n"
            "и летит точно в неё. Зомби с вёдрами стали чаще." },
    [4] = { "Бесконечная ночь",
            "Ночная смена: огород уже засажен стрелками. Продержись 2 минуты.\n"
            "Следи за шкалой «Память» — огород не резиновый." },
    [5] = { "Последний рубеж",
            "Финальная волна обычной кампании. Дальше — только Золотой огород,\n"
            "куда пускают садовников с " "10000 монет. Честно это ~1000 побед." },
    [6] = { "Золотой огород",
            "Супер-уровень для легенд. Золотые зомби приносят по 500 очков.\n"
            "Победа даёт достижение «Легенда огорода» и золотую строку в Зале славы." },
};

const char *day_title(int day)
{
    return (day >= 1 && day <= GOLDEN_LEVEL) ? DAYS_INFO[day].title : "?";
}

const char *day_briefing(int day)
{
    return (day >= 1 && day <= GOLDEN_LEVEL) ? DAYS_INFO[day].briefing : "";
}

/* ===================== игра ===================== */

unsigned game_rand(Game *g)
{
    /* xorshift32 — простого ГСЧ для волн достаточно */
    unsigned x = g->rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return g->rng = x;
}

void game_init(Game *g, int day, const char *player_name, int coins)
{
    memset(g, 0, sizeof *g);
    mem_reset_flags();

    g->day           = day;
    g->status        = GS_RUNNING;
    g->rng           = (unsigned)time(NULL) * 2654435761u + 1;
    g->fire_interval = FIRE_TICKS;
    g->sun           = START_SUN;
    g->reward_coins  = DAY_REWARD;
    g->reward_mult   = 1;
    g->player.coins  = coins;
    g->player.score  = 0;

    player_set_name(&g->player, player_name);

    switch (day) {
    case 1:
        g->to_spawn = 8;  g->spawn_interval = 80; g->bucket_chance = 0;
        break;
    case 2:
        g->to_spawn = 12; g->spawn_interval = 65; g->bucket_chance = 10;
        break;
    case 3:
        g->to_spawn = 16; g->spawn_interval = 55; g->bucket_chance = 25;
        g->sun = 300;
        break;
    case 4:
        /* выживание: огород засажен заранее, стрелки нервные */
        g->to_spawn       = 1000;
        g->spawn_interval = 110;
        g->bucket_chance  = 15;
        g->survive_ticks  = 120 * TICKS_PER_SECOND;
        g->fire_interval  = 7;
        for (int r = 0; r < GRID_ROWS; r++) {
            g->grid[r][0] = (Cell){ PLANT_SUNFLOWER, plant_max_hp(PLANT_SUNFLOWER), 0 };
            g->grid[r][1] = (Cell){ PLANT_SHOOTER, plant_max_hp(PLANT_SHOOTER), 0 };
            g->grid[r][2] = (Cell){ PLANT_SHOOTER, plant_max_hp(PLANT_SHOOTER), 0 };
        }
        break;
    case 5:
        g->to_spawn = 20; g->spawn_interval = 45; g->bucket_chance = 35;
        g->sun = 300;
        break;
    default: /* GOLDEN_LEVEL */
        g->to_spawn = 6; g->spawn_interval = 60; g->bucket_chance = 0;
        g->sun = 1000;
        g->reward_coins = 0;
        break;
    }
    g->spawn_timer = g->spawn_interval / 2;
    snprintf(g->message, sizeof g->message, "День %d: %s", day, day_title(day));
}

/* Сколько монет садовник получит за победу на этом уровне. */
int game_win_reward(const Game *g)
{
    return g->reward_coins * g->reward_mult;
}

static void spawn_update(Game *g)
{
    if (g->spawned >= g->to_spawn || g->spawn_interval <= 0)
        return;
    if (++g->spawn_timer < g->spawn_interval)
        return;
    g->spawn_timer = 0;

    int row = (int)(game_rand(g) % GRID_ROWS);
    if (g->day == 4)
        row = (int)(game_rand(g) % 2) * 4; /* ночью лезут только по краям */
    ZombieType t = ((int)(game_rand(g) % 100) < g->bucket_chance) ? ZOMBIE_BUCKET : ZOMBIE_BASIC;
    if (g->day == GOLDEN_LEVEL)
        t = ZOMBIE_GOLDEN;
    if (zombie_spawn(g, row, t))
        g->spawned++;
}

void game_tick(Game *g)
{
    if (g->status != GS_RUNNING)
        return;
    g->tick++;

    if (++g->sun_timer >= PASSIVE_SUN_TICKS) {
        g->sun_timer = 0;
        g->player.sun += PASSIVE_SUN;
    }

    spawn_update(g);
    plants_update(g);
    peas_update(g);
    zombies_update(g);

    if (mem_corrupted()) {
        g->status = GS_CRASH_HEAP;
        snprintf(g->message, sizeof g->message,
                 "КРАХ: аллокатор обнаружил повреждение кучи (повторное освобождение)");
        return;
    }
    if (mem_oom()) {
        g->status = GS_CRASH_OOM;
        snprintf(g->message, sizeof g->message,
                 "КРАХ: память огорода закончилась (%zu из %d байт)",
                 mem_live_bytes(), MEM_LIMIT);
        return;
    }
    if (g->status != GS_RUNNING)
        return;

    if (g->survive_ticks > 0) {
        if (g->tick >= g->survive_ticks) {
            g->status = GS_WON;
            snprintf(g->message, sizeof g->message, "Рассвет! Ночь пережита.");
        }
    } else if (g->spawned >= g->to_spawn && g->zombies == NULL) {
        g->status = GS_WON;
        snprintf(g->message, sizeof g->message, "Все зомби повержены!");
    }
}

void game_destroy(Game *g)
{
    while (g->zombies) {
        Zombie *next = g->zombies->next;
        game_free(g->zombies);
        g->zombies = next;
    }
    while (g->peas) {
        Pea *next = g->peas->next;
        game_free(g->peas);
        g->peas = next;
    }
}
