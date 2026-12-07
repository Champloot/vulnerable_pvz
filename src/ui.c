/*
 * ui.c — отрисовка поля и управление (ncurses).
 * Здесь нет игровой логики — только ввод/вывод.
 */
#include "ui.h"
#include "alloc.h"

#include <locale.h>
#include <ncurses.h>
#include <string.h>
#include <time.h>

#define CELL_W  5
#define FIELD_X 6
#define FIELD_Y 5
#define TICK_MS (1000 / TICKS_PER_SECOND)

enum { C_DEFAULT = 1, C_PLANT, C_SUN, C_WALL, C_HOMING, C_ZOMBIE, C_PEA, C_DIM, C_ALERT, C_GOOD };

void ui_init(void)
{
    setlocale(LC_ALL, "");
    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    curs_set(0);
    if (has_colors()) {
        start_color();
        use_default_colors();
        init_pair(C_DEFAULT, -1, -1);
        init_pair(C_PLANT, COLOR_GREEN, -1);
        init_pair(C_SUN, COLOR_YELLOW, -1);
        init_pair(C_WALL, COLOR_MAGENTA, -1);
        init_pair(C_HOMING, COLOR_CYAN, -1);
        init_pair(C_ZOMBIE, COLOR_RED, -1);
        init_pair(C_PEA, COLOR_GREEN, -1);
        init_pair(C_DIM, COLOR_BLUE, -1);
        init_pair(C_ALERT, COLOR_WHITE, COLOR_RED);
        init_pair(C_GOOD, COLOR_BLACK, COLOR_GREEN);
    }
}

void ui_shutdown(void)
{
    endwin();
}

void ui_prompt(const char *question, char *buf, int maxlen)
{
    int y = LINES - 2;
    move(y, 0);
    clrtoeol();
    mvprintw(y, 0, "%s ", question);
    echo();
    curs_set(1);
    timeout(-1);
    getnstr(buf, maxlen - 1);
    noecho();
    curs_set(0);
}

static long now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000L + ts.tv_nsec / 1000000L;
}

static int plant_color(int type)
{
    switch (type) {
    case PLANT_SHOOTER:   return C_PLANT;
    case PLANT_SUNFLOWER: return C_SUN;
    case PLANT_WALL:      return C_WALL;
    case PLANT_HOMING:    return C_HOMING;
    default:              return C_DIM;
    }
}

static void draw_memory_bar(int y, int x)
{
    size_t used = mem_live_bytes();
    int    width = 20;
    int    fill = (int)(used * (size_t)width / MEM_LIMIT);
    if (fill > width)
        fill = width;

    mvprintw(y, x, "Память: [");
    attron(COLOR_PAIR(fill > width * 3 / 4 ? C_ZOMBIE : C_PLANT));
    for (int i = 0; i < width; i++)
        addch(i < fill ? '#' : '-');
    attroff(COLOR_PAIR(fill > width * 3 / 4 ? C_ZOMBIE : C_PLANT));
    printw("] %.1f/%.0f КБ", used / 1024.0, MEM_LIMIT / 1024.0);
}

static void draw(const Game *g, int cur_row, int cur_col, bool paused)
{
    erase();

    /* --- HUD --- */
    attron(A_BOLD);
    mvprintw(0, 1, "ОГОРОД ПРОТИВ НЕЖИТИ — День %d: %s", g->day, day_title(g->day));
    attroff(A_BOLD);

    char plate[96];
    bool key_ok = hud_nameplate(&g->player, plate, sizeof plate);
    mvprintw(1, 1, "Садовник: %s", plate);
    printw("   Монеты: %d%s", g->player.coins, key_ok ? "" : "  [прогресс не сохранится]");

    attron(COLOR_PAIR(C_SUN) | A_BOLD);
    mvprintw(2, 1, "Солнца: %d", g->sun);
    attroff(COLOR_PAIR(C_SUN) | A_BOLD);
    printw("   Очки: %d   ", g->player.score);
    if (g->survive_ticks > 0)
        printw("До рассвета: %ld с", (g->survive_ticks - g->tick) / TICKS_PER_SECOND);
    else
        printw("Зомби: %d/%d", g->killed, g->to_spawn);
    draw_memory_bar(3, 1);

    /* --- поле --- */
    int right = FIELD_X + GRID_COLS * CELL_W;
    for (int r = 0; r < GRID_ROWS; r++) {
        int y = FIELD_Y + r * 2;

        /* газонокосилка */
        if (!g->mower_used[r]) {
            attron(COLOR_PAIR(C_SUN));
            mvprintw(y, FIELD_X - 4, "=>");
            attroff(COLOR_PAIR(C_SUN));
        }
        mvaddch(y, FIELD_X - 1, '|');
        mvaddch(y, right, '|');

        for (int c = 0; c < GRID_COLS; c++) {
            int type = g->grid[r][c].type;
            int x = FIELD_X + c * CELL_W + 2;
            attron(COLOR_PAIR(plant_color(type)) | (type ? A_BOLD : 0));
            mvaddch(y, x, plant_glyph(type));
            attroff(COLOR_PAIR(plant_color(type)) | (type ? A_BOLD : 0));
        }
    }

    /* горошины */
    for (const Pea *p = g->peas; p; p = p->next) {
        if (p->row < 0 || p->row >= GRID_ROWS)
            continue;
        int x = FIELD_X + p->x * CELL_W / CELL_UNITS;
        if (x < FIELD_X || x >= right)
            continue;
        attron(COLOR_PAIR(p->target ? C_HOMING : C_PEA));
        mvaddch(FIELD_Y + p->row * 2, x, p->target ? '@' : 'o');
        attroff(COLOR_PAIR(p->target ? C_HOMING : C_PEA));
    }

    /* зомби */
    for (const Zombie *z = g->zombies; z; z = z->next) {
        if (z->row < 0 || z->row >= GRID_ROWS)
            continue;
        int x = FIELD_X + z->x * CELL_W / CELL_UNITS;
        if (x < FIELD_X - 1 || x > right + 3)
            continue;
        attron(COLOR_PAIR(C_ZOMBIE) | A_BOLD);
        mvaddch(FIELD_Y + z->row * 2, x, z->type == ZOMBIE_BUCKET ? 'B' : z->type == ZOMBIE_GOLDEN ? 'G' : 'Z');
        attroff(COLOR_PAIR(C_ZOMBIE) | A_BOLD);
    }

    /* курсор */
    {
        int y = FIELD_Y + cur_row * 2;
        int x = FIELD_X + cur_col * CELL_W;
        attron(A_BOLD);
        mvaddch(y, x, '[');
        mvaddch(y, x + 4, ']');
        attroff(A_BOLD);
    }

    /* --- легенда --- */
    int ly = FIELD_Y + GRID_ROWS * 2 + 1;
    for (int t = PLANT_SHOOTER; t < PLANT_COUNT; t++) {
        bool locked = (t == PLANT_HOMING && g->day < 3);
        attron(COLOR_PAIR(locked ? C_DIM : plant_color(t)));
        mvprintw(ly, 1 + (t - 1) * 20, "[%d] %c %s %d", t, plant_glyph(t), plant_name(t), plant_cost(t));
        attroff(COLOR_PAIR(locked ? C_DIM : plant_color(t)));
    }
    mvprintw(ly + 1, 1, "Стрелки — курсор   1-4 — посадить   x — выкопать   p — пауза   q — в меню");

    if (paused) {
        attron(A_REVERSE);
        mvprintw(FIELD_Y + 4, FIELD_X + 14, "  ПАУЗА  ");
        attroff(A_REVERSE);
    }

    mvprintw(ly + 3, 1, "> %s", g->message);
    refresh();
}

void ui_trophy(Progress *pr, int asset, char *msg, size_t n, const char *what)
{
    if (!pr->trophy[asset]) {
        pr->trophy[asset] = 1;
        progress_save(pr);
    }
    snprintf(msg, n, "[ТРОФЕЙ %s] %s Отчёт: make report N=%d", ASSET_NAME[asset], what, asset);
}

static void show_briefing(int day)
{
    erase();
    attron(A_BOLD);
    mvprintw(2, 2, "День %d: %s", day, day_title(day));
    attroff(A_BOLD);
    const char *b = day_briefing(day);
    int y = 4;
    const char *line = b;
    while (*line) {
        const char *nl = strchr(line, '\n');
        int len = nl ? (int)(nl - line) : (int)strlen(line);
        mvprintw(y++, 2, "%.*s", len, line);
        line += len + (nl ? 1 : 0);
    }
    mvprintw(y + 1, 2, "Нажми любую клавишу, чтобы начать...");
    refresh();
    timeout(-1);
    getch();
}

GameStatus ui_play_day(int day, Profile *pf, Progress *pr)
{
    static Game g; /* большая структура — держим вне стека */

    show_briefing(day);
    game_init(&g, day, pf->name, pf->coins);

    /* Импакт A1: монеты изменились, а садовник ещё ничего не сделал */
    if (g.player.coins != pf->coins)
        ui_trophy(pr, 1, g.message, sizeof g.message, "Монеты появились из ниоткуда.");

    int  cur_row = 2, cur_col = 0;
    bool paused = false;
    long last = now_ms();
    long acc = 0;

    timeout(20);
    while (g.status == GS_RUNNING) {
        draw(&g, cur_row, cur_col, paused);

        int ch = getch();
        int nr = cur_row, nc = cur_col;
        switch (ch) {
        case KEY_UP:    nr--; break;
        case KEY_DOWN:  nr++; break;
        case KEY_LEFT:  nc--; break;
        case KEY_RIGHT: nc++; break;
        case 'p': case 'P':
            paused = !paused;
            break;
        case 'q': case 'Q':
            g.status = GS_QUIT;
            break;
        case 'x': case 'X':
            garden_dig(&g, cur_row, cur_col);
            break;
        case '1': case '2': case '3': case '4': {
            const char *err = garden_plant(&g, cur_row, cur_col, (PlantType)(ch - '0'));
            if (err)
                snprintf(g.message, sizeof g.message, "%s", err);
            else
                snprintf(g.message, sizeof g.message, "Посажен %s", plant_name((PlantType)(ch - '0')));
            break;
        }
        default:
            break;
        }
        if ((nr != cur_row || nc != cur_col) && garden_in_bounds(nr, nc)) {
            cur_row = nr;
            cur_col = nc;
        }

        long t = now_ms();
        if (!paused)
            acc += t - last;
        last = t;
        while (acc >= TICK_MS && g.status == GS_RUNNING) {
            acc -= TICK_MS;
            game_tick(&g);
        }
    }

    if (g.status == GS_CRASH_HEAP)
        ui_trophy(pr, 3, g.message, sizeof g.message, "Игра упала: повреждение кучи.");
    if (g.status == GS_CRASH_OOM)
        ui_trophy(pr, 4, g.message, sizeof g.message, "Игра упала: закончилась память.");

    if (g.status == GS_WON) {
        int reward = game_win_reward(&g);
        g.player.coins += reward;
        pf->wins++;
        pr->won[day] = 1;
        if (day == GOLDEN_LEVEL) {
            pf->legend = 1;
            snprintf(g.message, sizeof g.message,
                     "Достижение «Легенда огорода»! FLAG{golden_garden_legend}");
        } else if (reward != DAY_REWARD) {
            /* Импакт A2: награда не совпадает с обещанной правилами */
            char what[64];
            snprintf(what, sizeof what, "Награда %d монет вместо %d.", reward, DAY_REWARD);
            ui_trophy(pr, 2, g.message, sizeof g.message, what);
        } else {
            snprintf(g.message, sizeof g.message, "Победа! +%d монет.", reward);
        }
    }

    /* Профиль сохраняется, если игра не упала */
    if (g.status != GS_CRASH_HEAP && g.status != GS_CRASH_OOM) {
        pf->coins    = g.player.coins;
        pr->lastsave = profile_store(pf);
    }
    progress_save(pr);

    if (g.status != GS_QUIT) {
        draw(&g, cur_row, cur_col, false);
        int y = FIELD_Y + 3;
        const char *title =
            g.status == GS_WON        ? "  ПОБЕДА!  " :
            g.status == GS_LOST       ? "  ПОРАЖЕНИЕ  " :
                                        "  ИГРА УПАЛА  ";
        attron(COLOR_PAIR(g.status == GS_WON ? C_GOOD : C_ALERT) | A_BOLD);
        mvprintw(y, FIELD_X + 12, "%s", title);
        attroff(COLOR_PAIR(g.status == GS_WON ? C_GOOD : C_ALERT) | A_BOLD);
        mvprintw(y + 2, FIELD_X + 4, "Нажми Enter, чтобы вернуться в меню");
        refresh();
        timeout(-1);
        int ch;
        while ((ch = getch()) != '\n' && ch != KEY_ENTER && ch != 'q')
            ;
    }

    GameStatus result = g.status;
    game_destroy(&g);
    return result;
}
