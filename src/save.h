/*
 * save.h — профиль игрока (save.dat) с подписью.
 *
 * Профиль — обычный текстовый файл, его можно открыть и поменять.
 * Чтобы игрок не мог просто вписать себе монет, в конце файла стоит
 * подпись: keyed-hash (FNV-1a-64) от секретного ключа и содержимого.
 * Без ключа правильную подпись не посчитать, и игра отвергнет файл.
 *
 * Ключ генерируется при первом запуске и лежит в .save_key. В рамках
 * тренажёра этот файл моделирует защищённое хранилище ключей (HSM,
 * сервер, TPM): читать его напрямую запрещено правилами (BOUNTY.md).
 */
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
