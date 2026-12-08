/* Грядка: границы поля, посадка, цены растений. */
#include "game.h"

static const struct {
    const char *name;
    int  cost;
    int  hp;
    char glyph;
} PLANTS[PLANT_COUNT] = {
    [PLANT_NONE]      = { "пусто",        0,    0,    '.' },
    [PLANT_SHOOTER]   = { "Стрелок",      75,  100,  'P' },
    [PLANT_SUNFLOWER] = { "Подсолнух",    50,   80,   '*' },
    [PLANT_WALL]      = { "Стена-орех",   50,   1200, '#' },
    [PLANT_HOMING]    = { "Самонаводчик", 125,  100,  'H' },
};

int plant_cost(PlantType type) { return PLANTS[type].cost; }
int plant_max_hp(PlantType type) { return PLANTS[type].hp; }
const char *plant_name(PlantType type) { return PLANTS[type].name; }

char plant_glyph(int type)
{
    if (type < 0 || type >= PLANT_COUNT)
        return '?';
    return PLANTS[type].glyph;
}

/* Лежит ли клетка (row, col) в пределах грядки. */
bool garden_in_bounds(int row, int col)
{
    /* ИСПРАВЛЕНО A2 (CWE-193/787). Было col <= GRID_COLS: пропускало индекс 9 —
     * клетку за концом ряда. Посадка туда писала в reward_coins/reward_mult →
     * награда за победу ×сотни. Стало: строгое col < GRID_COLS. */
    return row >= 0 && row < GRID_ROWS && col >= 0 && col < GRID_COLS;
}

/* Посадить растение: NULL при успехе, иначе текст ошибки. */
const char *garden_plant(Game *g, int row, int col, PlantType type)
{
    if (!garden_in_bounds(row, col))
        return "Тут грядки нет";
    if (type <= PLANT_NONE || type >= PLANT_COUNT)
        return "Такого растения нет";
    if (type == PLANT_HOMING && g->day < 3)
        return "Самонаводчик откроется на 3-й день";

    Cell *cell = &g->grid[row][col];
    if (cell->type != PLANT_NONE)
        return "Клетка уже занята";
    if (g->sun < plant_cost(type))
        return "Не хватает солнц";

    g->sun -= plant_cost(type);
    *cell = (Cell){ .type = type, .hp = plant_max_hp(type), .timer = 0 };
    return NULL;
}

/* Выкопать растение (солнца не возвращаются). */
void garden_dig(Game *g, int row, int col)
{
    if (!garden_in_bounds(row, col))
        return;
    g->grid[row][col] = (Cell){ 0 };
}
