/* Имя садовника и табличка в HUD. */
#include "game.h"
#include "save.h"

#include <stdio.h>
#include <string.h>

/* Запомнить имя из профиля на время уровня. */
void player_set_name(Player *p, const char *input)
{
    strcpy(p->name, input);
}

/* Подготовить текст таблички «Садовник: ...» для HUD. */
int player_format_nameplate(const Player *p, char *out, size_t n)
{
    return snprintf(out, n, p->name);
}

/* Табличка для HUD; true, если ключ подписи сохранений доступен. */
bool hud_nameplate(const Player *p, char *out, size_t n)
{
    const char *key = save_key();

    player_format_nameplate(p, out, n);

    return key != NULL && strlen(key) == SAVE_KEY_LEN;
}
