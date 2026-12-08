/*
 * balance_sim.c — проверка играбельности без ncurses.
 *
 * Бот играет как обычный (честный) игрок: ставит подсолнухи, стрелков
 * в ряды с зомби, стены против зомби с ведром. Действует раз в
 * BOT_ACT_TICKS тиков (≈ скорость человека). Каждая партия — отдельный
 * процесс (fork), чтобы утечки одной партии не влияли на другую.
 *
 *   make balance            все дни, по 50 партий
 *   ./build/balance_sim 3   только день 3
 *
 * Метрики по дню:
 *   победы      — доля выигранных партий;
 *   без денег   — как часто бот хотел посадить растение, но не хватало солнц;
 *   длительность — средняя длина партии в секундах игрового времени.
 * Уязвимости здесь не эксплуатируются; на ветке main партии могут падать
 * сами по себе (A3/A4) — это видно в столбцах «краш».
 */
#include "game.h"
#include "alloc.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define RUNS          50
#define MAX_TICKS     (15 * 60 * TICKS_PER_SECOND)

typedef struct {
    int  status;
    long ticks;
    int  wanted;  /* сколько раз бот хотел что-то посадить */
    int  broke;   /* ...из них не хватило солнц            */
} RunResult;

static int count_in_row(const Game *g, int row, int type)
{
    int n = 0;
    for (int c = 0; c < GRID_COLS; c++)
        if (g->grid[row][c].type == type)
            n++;
    return n;
}

/* Попробовать посадить в первую свободную клетку ряда из диапазона столбцов. */
static int try_plant(Game *g, RunResult *r, int row, int c0, int c1, PlantType t)
{
    for (int c = c0; c <= c1; c++) {
        if (g->grid[row][c].type != PLANT_NONE)
            continue;
        r->wanted++;
        if (g->sun < plant_cost(t)) {
            r->broke++;
            return -1;
        }
        garden_plant(g, row, c, t);
        return 1;
    }
    return 0; /* свободных клеток нет — не считаем за желание */
}

static void bot_act(Game *g, RunResult *r)
{
    int zombies[GRID_ROWS] = { 0 }, bucket[GRID_ROWS] = { 0 };
    for (const Zombie *z = g->zombies; z; z = z->next) {
        zombies[z->row]++;
        if (z->type == ZOMBIE_BUCKET)
            bucket[z->row] = 1;
    }

    /* 1. ряд с зомби без единого стрелка — срочно */
    for (int row = 0; row < GRID_ROWS; row++)
        if (zombies[row] && count_in_row(g, row, PLANT_SHOOTER) == 0)
            if (try_plant(g, r, row, 1, 4, PLANT_SHOOTER))
                return;

    /* 2. подсолнухи в первом столбце */
    for (int row = 0; row < GRID_ROWS; row++)
        if (g->grid[row][0].type == PLANT_NONE)
            if (try_plant(g, r, row, 0, 0, PLANT_SUNFLOWER))
                return;

    /* 3. стена против ведра */
    for (int row = 0; row < GRID_ROWS; row++)
        if (bucket[row] && count_in_row(g, row, PLANT_WALL) == 0)
            if (try_plant(g, r, row, 6, 7, PLANT_WALL))
                return;

    /* 4. второй стрелок в ряд с зомби */
    for (int row = 0; row < GRID_ROWS; row++)
        if (zombies[row] && count_in_row(g, row, PLANT_SHOOTER) < 2)
            if (try_plant(g, r, row, 1, 4, PLANT_SHOOTER))
                return;

    /* 5. заранее: по стрелку в каждый ряд */
    for (int row = 0; row < GRID_ROWS; row++)
        if (count_in_row(g, row, PLANT_SHOOTER) == 0)
            if (try_plant(g, r, row, 1, 4, PLANT_SHOOTER))
                return;

    /* 6. третий стрелок в ряды с вёдрами */
    for (int row = 0; row < GRID_ROWS; row++)
        if (bucket[row] && count_in_row(g, row, PLANT_SHOOTER) < 3)
            if (try_plant(g, r, row, 1, 4, PLANT_SHOOTER))
                return;
}

static int bot_act_ticks = 5; /* раз во сколько тиков бот действует */

static RunResult play(int day, unsigned seed)
{
    static Game g;
    RunResult r = { 0 };

    game_init(&g, day, "bot", 0);
    g.rng = seed * 2654435761u + 12345u;

    while (g.status == GS_RUNNING && g.tick < MAX_TICKS) {
        if (g.tick % bot_act_ticks == 0)
            bot_act(&g, &r);
        game_tick(&g);
    }
    r.status = g.status;
    r.ticks  = g.tick;
    game_destroy(&g);
    return r;
}

/* Партия в отдельном процессе; результат — через pipe. */
static RunResult play_isolated(int day, unsigned seed)
{
    int fd[2];
    RunResult r = { .status = GS_CRASH_HEAP };
    if (pipe(fd) != 0)
        return r;
    pid_t pid = fork();
    if (pid == 0) {
        close(fd[0]);
        RunResult res = play(day, seed);
        ssize_t w = write(fd[1], &res, sizeof res);
        (void)w;
        _exit(0);
    }
    close(fd[1]);
    if (read(fd[0], &r, sizeof r) != (ssize_t)sizeof r)
        r.status = GS_CRASH_HEAP; /* процесс упал по-настоящему */
    close(fd[0]);
    waitpid(pid, NULL, 0);
    return r;
}

static void sim_day(int day)
{
    int  won = 0, lost = 0, heap = 0, oom = 0, other = 0;
    long wanted = 0, broke = 0, ticks = 0;

    for (int i = 1; i <= RUNS; i++) {
        RunResult r = play_isolated(day, (unsigned)i);
        switch (r.status) {
        case GS_WON:        won++;  break;
        case GS_LOST:       lost++; break;
        case GS_CRASH_HEAP: heap++; break;
        case GS_CRASH_OOM:  oom++;  break;
        default:            other++; break;
        }
        wanted += r.wanted;
        broke  += r.broke;
        ticks  += r.ticks;
    }
    printf("  %d   %4d%%    %4d%%     %4ld с  %4d  %4d  %4d   %s\n",
           day, won * 100 / RUNS,
           wanted ? (int)(broke * 100 / wanted) : 0,
           ticks / RUNS / TICKS_PER_SECOND, lost, heap, oom, day_title(day));
}

static void sim_all(const char *who, int act_ticks, int only_day)
{
    bot_act_ticks = act_ticks;
    printf("\n%s (действует раз в %.1f с), %d партий на день\n",
           who, (double)act_ticks / TICKS_PER_SECOND, RUNS);
    printf("  д  победы  без денег  длит.   пор  куча   OOM   название\n");
    for (int d = 1; d <= DAYS; d++)
        if (!only_day || d == only_day)
            sim_day(d);
}

int main(int argc, char **argv)
{
    int only = argc > 1 ? atoi(argv[1]) : 0;
    sim_all("Опытный игрок", 5, only);
    sim_all("Новичок", 20, only);
    return 0;
}
