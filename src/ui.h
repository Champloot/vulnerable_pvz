#ifndef UI_H
#define UI_H

#include "game.h"
#include "progress.h"

void ui_init(void);
void ui_shutdown(void);

#include "save.h"

/*
 * Сыграть уровень. Обновляет и записывает профиль (монеты, победы),
 * отмечает в pr победу и трофеи — доказанный в игре импакт уязвимостей.
 */
GameStatus ui_play_day(int day, Profile *pf, Progress *pr);

/* Трофей: импакт уязвимости актива доказан. */
void ui_trophy(Progress *pr, int asset, char *msg, size_t n, const char *what);

/* Простой ввод строки внизу экрана. */
void ui_prompt(const char *question, char *buf, int maxlen);

#endif
