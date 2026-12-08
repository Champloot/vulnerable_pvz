/* Профиль save.dat с подписью FNV-1a(ключ || тело). Ключ в .save_key —
 * по правилам считается защищённым хранилищем, читать его напрямую нельзя. */
#ifndef SAVE_H
#define SAVE_H

#include "game.h"

#include <stdint.h>

#define SAVE_FILE     "save.dat"
#define SAVE_KEY_FILE ".save_key"
#define SAVE_KEY_LEN  16

typedef struct {
    char name[NAME_INPUT_MAX];
    int  coins;
    int  wins;
    int  legend; /* пройден ли «Золотой огород» */
} Profile;

typedef enum { SAVE_NEW, SAVE_OK, SAVE_BAD_SIGNATURE } SaveStatus;

const char *save_key(void);
SaveStatus  profile_load(Profile *pf, uint64_t *body_hash);
uint64_t    profile_store(const Profile *pf); /* возвращает хеш записанного тела */
uint64_t    save_sign(const char *key, const char *body);

#endif
