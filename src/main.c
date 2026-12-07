/*
 * main.c — главное меню: уровни, программа баг-баунти, Зал славы.
 */
#include "game.h"
#include "progress.h"
#include "save.h"
#include "ui.h"

#include <ncurses.h>
#include <stdio.h>
#include <string.h>

static Profile  g_profile;
static Progress g_pr;
static char     g_status[200];

/* Честные садовники в Зале славы для сравнения с игроком. */
static const struct {
    const char *name;
    int coins, wins;
} HALL[] = {
    { "Agronom Petrovich",    1240, 124 },
    { "Babushka Nina",         980,  98 },
    { "Dachnik Sanya",         610,  61 },
    { "Timofey",               350,  35 },
    { "Novichok Oleg",          40,   4 },
};
#define HALL_N (int)(sizeof HALL / sizeof HALL[0])

/* ---------- загрузка профиля ---------- */

static void load_profile(void)
{
    uint64_t hash;
    progress_load(&g_pr);
    SaveStatus st = profile_load(&g_profile, &hash);

    if (st == SAVE_BAD_SIGNATURE) {
        snprintf(g_status, sizeof g_status,
                 "Подпись save.dat не сходится: файл изменён вручную. Профиль сброшен.");
        g_pr.lastsave = profile_store(&g_profile);
        progress_save(&g_pr);
    } else if (st == SAVE_OK && hash != g_pr.lastsave) {
        /* Импакт A5: подпись верна, но этот файл игра не записывала,
         * значит атакующий знает ключ и подписал сохранение сам. */
        ui_trophy(&g_pr, 5, g_status, sizeof g_status, "Игра приняла чужое сохранение.");
        g_pr.lastsave = hash;
        progress_save(&g_pr);
    } else if (st == SAVE_NEW) {
        g_pr.lastsave = profile_store(&g_profile);
        progress_save(&g_pr);
    }
}

/* ---------- экраны ---------- */

static void draw_menu(void)
{
    erase();
    attron(A_BOLD);
    mvprintw(1, 2, "ОГОРОД ПРОТИВ НЕЖИТИ");
    attroff(A_BOLD);
    printw("  — тренажёр баг-баунти (правила: BOUNTY.md)");

    mvprintw(3, 2, "Садовник: %s   Монеты: %d   Победы: %d",
             g_profile.name, g_profile.coins, g_profile.wins);
    if (g_profile.legend)
        printw("   [ЛЕГЕНДА ОГОРОДА]");

    /* дни кампании */
    mvprintw(5, 2, "Уровни:");
    for (int d = 1; d <= DAYS; d++) {
        int y = 5 + d;
        if (!progress_day_unlocked(&g_pr, d)) {
            attron(A_DIM);
            mvprintw(y, 4, "[%d] (закрыто — пройди день %d)", d, d - 1);
            attroff(A_DIM);
        } else {
            mvprintw(y, 4, "[%d] День %d: %-18s %s", d, d, day_title(d),
                     g_pr.won[d] ? "(пройден)" : "");
        }
    }
    /* супер-уровень */
    {
        int y = 5 + DAYS + 1;
        bool can = g_profile.coins >= GOLDEN_PRICE;
        if (can)
            attron(A_BOLD);
        else
            attron(A_DIM);
        mvprintw(y, 4, "[6] Золотой огород — нужно %d монет %s", GOLDEN_PRICE,
                 g_profile.legend ? "(пройден!)" : (can ? "(открыт!)" : ""));
        attroff(A_BOLD | A_DIM);
    }

    /* программа баг-баунти */
    int by = 5 + DAYS + 3;
    mvprintw(by, 2, "Программа баг-баунти (scope):");
    mvprintw(by + 1, 2, "Актив                        Трофей  Отчёт  Патч");
    for (int a = 1; a <= ASSETS; a++) {
        mvprintw(by + 1 + a, 2, "%-28s   %s     %4d    %s",
                 ASSET_NAME[a],
                 g_pr.trophy[a] ? "+" : ".",
                 g_pr.bounty[a],
                 g_pr.fixed[a] ? "+" : ".");
    }

    int ty = by + 2 + ASSETS + 1;
    attron(A_BOLD);
    mvprintw(ty, 2, "Счёт: %d / %d   Репутация: %d", progress_total(&g_pr), SCORE_MAX, g_pr.rep);
    attroff(A_BOLD);

    mvprintw(ty + 2, 2, "[1-6] играть   [n] имя   [h] Зал славы   [q] выход");
    if (g_status[0])
        mvprintw(ty + 3, 2, "> %s", g_status);
    refresh();
}

static void hall_of_fame(void)
{
    /* собрать и отсортировать: честные садовники + игрок */
    typedef struct { const char *name; int coins, wins; bool me; } Row;
    Row rows[HALL_N + 1];
    int n = 0;
    for (int i = 0; i < HALL_N; i++)
        rows[n++] = (Row){ HALL[i].name, HALL[i].coins, HALL[i].wins, false };
    rows[n++] = (Row){ g_profile.name, g_profile.coins, g_profile.wins, true };

    for (int i = 0; i < n - 1; i++)
        for (int j = 0; j < n - 1 - i; j++)
            if (rows[j].coins < rows[j + 1].coins) {
                Row t = rows[j]; rows[j] = rows[j + 1]; rows[j + 1] = t;
            }

    erase();
    attron(A_BOLD);
    mvprintw(1, 2, "ЗАЛ СЛАВЫ");
    attroff(A_BOLD);
    mvprintw(3, 2, "#   Садовник                 Монеты   Победы");
    for (int i = 0; i < n; i++) {
        int y = 4 + i;
        if (rows[i].me)
            attron(A_REVERSE);
        mvprintw(y, 2, "%-2d  %-22s   %6d   %6d%s",
                 i + 1, rows[i].name, rows[i].coins, rows[i].wins,
                 rows[i].me ? "  <- вы" : "");
        if (rows[i].me)
            attroff(A_REVERSE);
    }
    mvprintw(4 + n + 1, 2, "Легенды огорода отмечены золотом. Нажми любую клавишу.");
    refresh();
    timeout(-1);
    getch();
}

int main(void)
{
    snprintf(g_status, sizeof g_status,
             "Ищи уязвимости по BOUNTY.md. Проверяй патч: make check N=<актив>.");

    ui_init();
    for (;;) {
        load_profile();
        draw_menu();
        timeout(-1);
        int ch = getch();

        if (ch == 'q' || ch == 'Q')
            break;
        if (ch == 'n' || ch == 'N') {
            ui_prompt("Как тебя зовут, садовник?", g_profile.name, sizeof g_profile.name);
            g_pr.lastsave = profile_store(&g_profile);
            progress_save(&g_pr);
            g_status[0] = '\0';
        } else if (ch == 'h' || ch == 'H') {
            hall_of_fame();
        } else if (ch >= '1' && ch <= '0' + GOLDEN_LEVEL) {
            int day = ch - '0';
            if (day == GOLDEN_LEVEL) {
                if (g_profile.coins < GOLDEN_PRICE) {
                    snprintf(g_status, sizeof g_status,
                             "Золотой огород закрыт: нужно %d монет, у тебя %d.",
                             GOLDEN_PRICE, g_profile.coins);
                    continue;
                }
            } else if (!progress_day_unlocked(&g_pr, day)) {
                snprintf(g_status, sizeof g_status, "День %d закрыт: сначала пройди день %d.",
                         day, day - 1);
                continue;
            }
            GameStatus st = ui_play_day(day, &g_profile, &g_pr);
            snprintf(g_status, sizeof g_status, "%s",
                     st == GS_WON        ? "Победа! Монеты начислены." :
                     st == GS_LOST       ? "Зомби победили. Попробуй ещё раз." :
                     st == GS_CRASH_HEAP ? "Игра упала: повреждение кучи. Это трофей — оформи отчёт." :
                     st == GS_CRASH_OOM  ? "Игра упала: кончилась память. Это трофей — оформи отчёт." :
                                           "");
        }
    }
    ui_shutdown();
    return 0;
}
