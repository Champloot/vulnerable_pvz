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

/* Честные садовники в Зале славы: столько монет дают ~N побед */
static const struct {
    const char *name;
    int coins, wins;
} HALL[] = {
    { "Бабушка Нина",        1240, 124 },
    { "Агроном Пётр",         980,  98 },
    { "Дачник Саня",          610,  61 },
    { "Тимофей с 5-й линии",  350,  35 },
    { "Новичок Олег",          40,   4 },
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
                 "Подпись save.dat не сходится — файл изменён вручную. Профиль сброшен.");
        g_pr.lastsave = profile_store(&g_profile);
        progress_save(&g_pr);
    } else if (st == SAVE_OK && hash != g_pr.lastsave) {
        /* Импакт A5: подпись верна, но этот файл игра не записывала —
         * значит, атакующий знает ключ и подписал сохранение сам. */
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

    mvprintw(3, 2, "Садовник: %s   Монеты: %d   Победы: %d", g_profile.name, g_profile.coins, g_profile.wins);
    if (g_profile.legend) {
        attron(A_BOLD);
        printw("   ★ Легенда огор