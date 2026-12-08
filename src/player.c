/* Имя садовника и табличка в HUD. */
#include "game.h"
#include "save.h"

#include <stdio.h>
#include <string.h>

/* Запомнить имя из профиля на время уровня. */
void player_set_name(Player *p, const char *input)
{
    /* ИСПРАВЛЕНО A1 (CWE-120). Было strcpy: имя до 64 символов в буфер на 16,
     * хвост затирал поле coins → монеты из ниоткуда.
     * Стало: snprintf с размером буфера — обрезает и ставит '\0'. */
    snprintf(p->name, sizeof p->name, "%s", input);
}

/* Подготовить текст таблички «Садовник: ...» для HUD. */
int player_format_nameplate(const Player *p, char *out, size_t n)
{
    /* ИСПРАВЛЕНО A5 (CWE-134). Было snprintf(out, n, p->name): имя было строкой
     * формата, %N$p/%N$s читали стек → утечка ключа подписи → поддельный сейв.
     * Стало: формат — литерал "%s", имя — просто данные. */
    return snprintf(out, n, "%s", p->name);
}

/* Табличка для HUD; true, если ключ подписи сохранений доступен. */
bool hud_nameplate(const Player *p, char *out, size_t n)
{
    const char *key = save_key();

    player_format_nameplate(p, out, n);

    return key != NULL && strlen(key) == SAVE_KEY_LEN;
}
