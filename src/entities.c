/*
 * entities.c — зомби, горошины и «мозги» растений.
 */
#include "game.h"
#include "alloc.h"

#include <stddef.h>
#include <stdio.h>

/* ===================== зомби ===================== */

Zombie *zombie_spawn(Game *g, int row, ZombieType type)
{
    Zombie *z = game_alloc(sizeof *z);
    if (!z)
        return NULL;
    z->row        = row;
    z->x          = GRID_COLS * CELL_UNITS + CELL_UNITS / 2; /* чуть правее поля */
    z->type       = type;
    switch (type) {
    case ZOMBIE_BUCKET: z->hp = 500; z->reward = 30;  break;
    case ZOMBIE_GOLDEN: z->hp = 300; z->reward = 500; break;
    default:            z->hp = 200; z->reward = 10;  break;
    }
    z->move_timer = 0;
    z->next       = g->zombies;
    g->zombies    = z;
    return z;
}

/*
 * Убрать зомби из списка и освободить память.
 *
 * A3 (CWE-416) — use-after-free. ИСПРАВЛЕНО (часть 1 из 2).
 * Проблема: самонаводящиеся горошины хранят указатель target на зомби.
 *   Если два гороха летят в одного зомби, первый его убивал и освобождал,
 *   а второй на следующем тике обращался к p->target->x — уже
 *   освобождённой памяти (падение игры, нарушение доступности).
 * Исправление: перед освобождением зомби обнуляем ссылки на него у всех
 *   горошин. Горох с target == NULL в peas_update считается промахом и
 *   спокойно удаляется.
 */
void zombie_kill(Game *g, Zombie *z)
{
    Zombie **pp = &g->zombies;
    while (*pp && *pp != z)
        pp = &(*pp)->next;
    if (*pp)
        *pp = z->next;

    for (Pea *p = g->peas; p; p = p->next)
        if (p->target == z)
            p->target = NULL;

    g->killed++;
    game_free(z);
}

/* Нанести урон; если зомби погиб — начислить очки и убрать его. */
void zombie_damage(Game *g, Zombie *z, int dmg)
{
    z->hp -= dmg;
    if (z->hp <= 0) {
        g->player.score += z->reward;
        zombie_kill(g, z);
    }
}

int zombie_count(const Game *g)
{
    int n = 0;
    for (const Zombie *z = g->zombies; z; z = z->next)
        n++;
    return n;
}

/* Ближайший зомби в ряду правее позиции x (цель для стрелка). */
static Zombie *find_target(Game *g, int row, int x)
{
    Zombie *best = NULL;
    for (Zombie *z = g->zombies; z; z = z->next) {
        if (z->row != row || z->x < x)
            continue;
        if (!best || z->x < best->x)
            best = z;
    }
    return best;
}

/* Зомби, в которого врезается обычный горох, пролетевший отрезок [from, to]. */
static Zombie *zombie_hit_by(Game *g, int row, int from, int to)
{
    Zombie *best = NULL;
    for (Zombie *z = g->zombies; z; z = z->next) {
        if (z->row != row || z->x < from || z->x > to)
            continue;
        if (!best || z->x < best->x)
            best = z;
    }
    return best;
}

/* ===================== горошины ===================== */

int pea_count(const Game *g)
{
    int n = 0;
    for (const Pea *p = g->peas; p; p = p->next)
        n++;
    return n;
}

/*
 * Выстрел растения из клетки (row, col).
 * Обычный горох летит по прямой, самонаводящийся запоминает цель.
 * Стрелять имеет смысл только если в ряду есть зомби.
 */
void shooter_fire(Game *g, int row, int col, bool homing)
{
    Pea *p = game_alloc(sizeof *p);
    if (!p)
        return;

    p->row    = row;
    p->x      = col * CELL_UNITS + CELL_UNITS / 2;
    p->damage = PEA_DAMAGE;

    Zombie *target = find_target(g, row, p->x);
    if (!target) {
        /*
         * A4 (CWE-401) — утечка памяти. ИСПРАВЛЕНО.
         * Было: здесь стоял `return;` без game_free(p). Горошина уже
         *   выделена, но в список не попадает — указатель теряется.
         *   Стрелок в ряду без зомби делал это каждый выстрел, и за
         *   «бесконечную ночь» память огорода утекала до отказа (OOM),
         *   игра падала (нарушение доступности).
         * Исправление: освобождаем неиспользованную горошину.
         */
        game_free(p);
        return; /* в ряду никого — не стреляем */
    }

    p->target = homing ? target : NULL;
    p->next   = g->peas;
    g->peas   = p;
}

/*
 * Самонаводящаяся горошина долетела до своей цели.
 *
 * A3 (CWE-416) — ИСПРАВЛЕНО (часть 2 из 2).
 * Было: сначала zombie_kill(g, z) (освобождал z), потом чтение z->reward —
 *   обращение к освобождённой памяти. Исправление: начисляем награду до
 *   освобождения зомби.
 */
static void pea_hit_target(Game *g, Pea *p)
{
    Zombie *z = p->target;

    z->hp -= p->damage;
    if (z->hp <= 0) {
        g->player.score += z->reward;
        zombie_kill(g, z);
    }
}

void peas_update(Game *g)
{
    Pea **pp = &g->peas;
    while (*pp) {
        Pea *p = *pp;
        bool consumed = false;
        int  from = p->x;

        p->x += PEA_SPEED;

        if (p->target) {
            if (p->x >= p->target->x) {
                pea_hit_target(g, p);
                consumed = true;
            }
        } else {
            Zombie *z = zombie_hit_by(g, p->row, from, p->x);
            if (z) {
                zombie_damage(g, z, p->damage);
                consumed = true;
            } else if (p->x >= GRID_COLS * CELL_UNITS + CELL_UNITS) {
                consumed = true; /* улетела за край поля */
            }
        }

        if (consumed) {
            *pp = p->next;
            game_free(p);
        } else {
            pp = &p->next;
        }
    }
}

/* ===================== растения ===================== */

void plants_update(Game *g)
{
    for (int r = 0; r < GRID_ROWS; r++) {
        for (int c = 0; c < GRID_COLS; c++) {
            Cell *cell = &g->grid[r][c];
            switch (cell->type) {
            case PLANT_SHOOTER:
            case PLANT_HOMING:
                if (++cell->timer >= g->fire_interval) {
                    cell->timer = 0;
                    shooter_fire(g, r, c, cell->type == PLANT_HOMING);
                }
                break;
            case PLANT_SUNFLOWER:
                if (++cell->timer >= SUNFLOWER_TICKS) {
                    cell->timer = 0;
                    g->sun += SUNFLOWER_SUN;
                }
                break;
            default:
                break;
            }
        }
    }
}

/* ===================== движение зомби ===================== */

/* Газонокосилка в ряду row сметает всех зомби этого ряда. */
static void mower_run(Game *g, int row)
{
    g->mower_used[row] = 1;
    Zombie *z = g->zombies;
    while (z) {
        Zombie *next = z->next;
        if (z->row == row) {
            g->player.score += z->reward;
            zombie_kill(g, z);
        }
        z = next;
    }
}

void zombies_update(Game *g)
{
    Zombie *z = g->zombies;
    while (z) {
        Zombie *next = z->next;
        int col = z->x / CELL_UNITS;

        Cell *food = NULL;
        if (z->x >= 0 && col < GRID_COLS && g->grid[z->row][col].type != PLANT_NONE)
            food = &g->grid[z->row][col];

        if (food) {
            food->hp -= ZOMBIE_BITE;
            if (food->hp <= 0)
                *food = (Cell){ 0 };
        } else if (++z->move_timer >= ZOMBIE_STEP_TICKS) {
            z->move_timer = 0;
            z->x--;
        }

        if (z->x < 0) {
            if (!g->mower_used[z->row]) {
                mower_run(g, z->row);
                /* косилка могла убрать и next — начинаем обход заново */
                next = g->zombies;
            } else {
                g->status = GS_LOST;
                snprintf(g->message, sizeof g->message,
                         "Зомби добрались до дома в ряду %d!", z->row + 1);
                return;
            }
        }
        z = next;
    }
}
