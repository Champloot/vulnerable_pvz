/*
 * game.h — модель игры «Огород против нежити».
 *
 * Поле: GRID_ROWS рядов × GRID_COLS клеток. Позиция зомби и горошин
 * внутри ряда хранится в «десятых долях клетки» (CELL_UNITS), чтобы
 * они двигались плавно: x = 0 — левый край поля, x = 90 — правый.
 *
 * Ядро игры (всё, кроме ui.c/main.c) не зависит от ncurses,
 * поэтому эксплойт-тесты из tests/ подключают его напрямую.
 */
#ifndef GAME_H
#define GAME_H

#include <stdbool.h>
#include <stddef.h>

#define GRID_ROWS   5
#define GRID_COLS   9
#define CELL_UNITS  10
#define NAME_LEN    16
#define NAME_INPUT_MAX 64 /* сколько символов можно набрать в поле ввода имени */
#define DAYS        5     /* обычные дни кампании                          */
#define GOLDEN_LEVEL 6    /* супер-уровень «Золотой огород»                */
#define GOLDEN_PRICE 10000 /* монет нужно, чтобы туда пустили              */
#define DAY_REWARD  10    /* монет за победу в дне                         */
#define TICKS_PER_SECOND 10

/* ---- растения ---- */
typedef enum {
    PLANT_NONE = 0,
    PLANT_SHOOTER,   /* Стрелок: обычный горох летит по прямой         */
    PLANT_SUNFLOWER, /* Подсолнух: приносит солнца                     */
    PLANT_WALL,      /* Стена-орех: много здоровья, задерживает зомби  */
    PLANT_HOMING,    /* Самонаводчик: горох запоминает цель (с 3 дня) */
    PLANT_COUNT
} PlantType;

typedef struct {
    int type;  /* PlantType */
    int hp;
    int timer; /* тики до следующего выстрела/солнышка */
} Cell;

/* ---- зомби и горошины (односвязные списки в куче) ---- */
typedef enum { ZOMBIE_BASIC, ZOMBIE_BUCKET, ZOMBIE_GOLDEN } ZombieType;

typedef struct Zombie {
    int row;
    int x;          /* позиция в десятых долях клетки */
    int hp;
    int type;       /* ZombieType */
    int reward;     /* очки за уничтожение */
    int move_timer;
    struct Zombie *next;
} Zombie;

typedef struct Pea {
    int row;
    int x;
    int damage;
    struct Zombie *target; /* NULL — обычный горох; иначе — самонаводящийся */
    struct Pea *next;
} Pea;

/* ---- игрок на время уровня ---- */
typedef struct {
    char name[NAME_LEN];
    int  coins; /* монеты профиля: загружаются из сохранения и пишутся обратно */
    int  score;
} Player;

typedef enum {
    GS_RUNNING,
    GS_WON,
    GS_LOST,
    GS_CRASH_HEAP, /* аллокатор заметил повреждение кучи */
    GS_CRASH_OOM,  /* память огорода закончилась        */
    GS_QUIT
} GameStatus;

typedef struct {
    Player  player;
    int     sun;
    Cell    grid[GRID_ROWS][GRID_COLS];
    int     reward_coins;          /* монет за победу (DAY_REWARD)          */
    int     reward_mult;           /* множитель награды (обычно 1)          */
    int     mower_used[GRID_ROWS]; /* 0 — газонокосилка на месте            */

    Zombie *zombies;
    Pea    *peas;

    int  day;
    long tick;
    int  to_spawn;        /* сколько зомби выйдет за день            */
    int  spawned;
    int  killed;
    int  spawn_timer;
    int  spawn_interval;  /* тики между зомби                         */
    int  bucket_chance;   /* % зомби с ведром                         */
    int  survive_ticks;   /* >0 — режим выживания: продержись N тиков */
    int  fire_interval;   /* тики между выстрелами                    */
    int  sun_timer;
    unsigned rng;

    GameStatus status;
    char message[128];
} Game;

/* ---- параметры баланса ---- */
#define START_SUN           150
#define PASSIVE_SUN         25
#define PASSIVE_SUN_TICKS   70
#define SUNFLOWER_SUN       25
#define SUNFLOWER_TICKS     100
#define FIRE_TICKS          15
#define PEA_SPEED           5
#define PEA_DAMAGE          20
#define ZOMBIE_STEP_TICKS   4  /* выше = зомби медленнее */
#define ZOMBIE_BITE         4

/* game.c */
void        game_init(Game *g, int day, const char *player_name, int coins);
void        game_tick(Game *g);
void        game_destroy(Game *g);
int         game_win_reward(const Game *g);
const char *day_title(int day);
const char *day_briefing(int day);
unsigned    game_rand(Game *g);

/* garden.c */
bool        garden_in_bounds(int row, int col);
const char *garden_plant(Game *g, int row, int col, PlantType type);
void        garden_dig(Game *g, int row, int col);
int         plant_cost(PlantType type);
int         plant_max_hp(PlantType type);
const char *plant_name(PlantType type);
char        plant_glyph(int type);

/* entities.c */
Zombie *zombie_spawn(Game *g, int row, ZombieType type);
void    zombie_kill(Game *g, Zombie *z);
void    zombie_damage(Game *g, Zombie *z, int dmg);
void    shooter_fire(Game *g, int row, int col, bool homing);
void    plants_update(Game *g);
void    peas_update(Game *g);
void    zombies_update(Game *g);
int     zombie_count(const Game *g);
int     pea_count(const Game *g);

/* player.c */
void player_set_name(Player *p, const char *input);
int  player_format_nameplate(const Player *p, char *out, size_t n);
bool hud_nameplate(const Player *p, char *out, size_t n);

#endif
