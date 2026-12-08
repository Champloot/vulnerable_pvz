/*
 * save.c — загрузка/запись профиля и подпись сохранений.
 */
#include "save.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static uint64_t fnv1a(uint64_t h, const char *s)
{
    for (; *s; s++) {
        h ^= (unsigned char)*s;
        h *= 0x100000001b3ULL;
    }
    return h;
}

/* Подпись = FNV-1a-64(ключ || '\n' || тело). */
uint64_t save_sign(const char *key, const char *body)
{
    uint64_t h = 0xcbf29ce484222325ULL;
    h = fnv1a(h, key);
    h = fnv1a(h, "\n");
    return fnv1a(h, body);
}

static uint64_t body_hash(const char *body)
{
    return fnv1a(0xcbf29ce484222325ULL, body);
}

/* Ключ подписи: читаем из .save_key, при первом запуске создаём. */
const char *save_key(void)
{
    static char key[SAVE_KEY_LEN + 1];
    if (key[0])
        return key;

    FILE *f = fopen(SAVE_KEY_FILE, "r");
    if (f) {
        if (fscanf(f, "%16s", key) != 1)
            key[0] = '\0';
        fclose(f);
    }
    if (strlen(key) != SAVE_KEY_LEN) {
        static const char hex[] = "0123456789abcdef";
        FILE *rnd = fopen("/dev/urandom", "rb");
        for (int i = 0; i < SAVE_KEY_LEN; i++) {
            int c = rnd ? fgetc(rnd) : rand();
            key[i] = hex[c & 15];
        }
        key[SAVE_KEY_LEN] = '\0';
        if (rnd)
            fclose(rnd);
        f = fopen(SAVE_KEY_FILE, "w");
        if (f) {
            fprintf(f, "%s\n", key);
            fclose(f);
            chmod(SAVE_KEY_FILE, 0600);
        }
    }
    return key;
}

static void profile_body(const Profile *pf, char *out, size_t n)
{
    snprintf(out, n, "name=%s\ncoins=%d\nwins=%d\nlegend=%d\n",
             pf->name, pf->coins, pf->wins, pf->legend);
}

static void profile_default(Profile *pf)
{
    memset(pf, 0, sizeof *pf);
    snprintf(pf->name, sizeof pf->name, "Gardener");
}

SaveStatus profile_load(Profile *pf, uint64_t *hash_out)
{
    profile_default(pf);
    if (hash_out)
        *hash_out = 0;

    FILE *f = fopen(SAVE_FILE, "r");
    if (!f)
        return SAVE_NEW;

    char     body[512] = "";
    char     line[160];
    uint64_t sig = 0;
    bool     have_sig = false;
    Profile  tmp;
    profile_default(&tmp);

    while (fgets(line, sizeof line, f)) {
        if (line[0] == '#')
            continue;
        if (strncmp(line, "sig=", 4) == 0) {
            have_sig = sscanf(line + 4, "%" SCNx64, &sig) == 1;
            break;
        }
        strncat(body, line, sizeof body - strlen(body) - 1);

        line[strcspn(line, "\n")] = '\0';
        if (strncmp(line, "name=", 5) == 0)
            snprintf(tmp.name, sizeof tmp.name, "%.63s", line + 5);
        else if (strncmp(line, "coins=", 6) == 0)
            tmp.coins = atoi(line + 6);
        else if (strncmp(line, "wins=", 5) == 0)
            tmp.wins = atoi(line + 5);
        else if (strncmp(line, "legend=", 7) == 0)
            tmp.legend = atoi(line + 7);
    }
    fclose(f);

    if (!have_sig || sig != save_sign(save_key(), body))
        return SAVE_BAD_SIGNATURE;

    *pf = tmp;
    if (hash_out)
        *hash_out = body_hash(body);
    return SAVE_OK;
}

uint64_t profile_store(const Profile *pf)
{
    char body[512];
    profile_body(pf, body, sizeof body);

    FILE *f = fopen(SAVE_FILE, "w");
    if (!f)
        return 0;
    fprintf(f, "# Огород против нежити — профиль садовника. Подпись проверяется при загрузке.\n");
    fprintf(f, "%s", body);
    fprintf(f, "sig=%016" PRIx64 "\n", save_sign(save_key(), body));
    fclose(f);
    return body_hash(body);
}
