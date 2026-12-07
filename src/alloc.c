/*
 * alloc.c — учётный аллокатор с «карантином».
 *
 * Как устроен блок:   [ Header (16 байт) | данные пользователя ... ]
 *
 * Освобождённый блок не сразу возвращается в libc, а попадает в
 * карантин: данные затираются байтом 0xDE, в заголовок пишется
 * MAGIC_FREED. Так ошибки работы с памятью проявляются стабильно:
 * повторный game_free() того же блока видит MAGIC_FREED и поднимает
 * флаг «куча повреждена» вместо непредсказуемого поведения.
 *
 * Под AddressSanitizer карантин выключен — пусть ASan сам ловит
 * обращения к освобождённой памяти (он делает это лучше).
 */
#include "alloc.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define MAGIC_ALIVE 0xA11CE5EDu
#define MAGIC_FREED 0xDEADF00Du
#define POISON_BYTE 0xDE

#if defined(__SANITIZE_ADDRESS__)
#  define USE_QUARANTINE 0
#elif defined(__has_feature)
#  if __has_feature(address_sanitizer)
#    define USE_QUARANTINE 0
#  endif
#endif
#ifndef USE_QUARANTINE
#  define USE_QUARANTINE 1
#endif

typedef struct {
    uint32_t magic;
    uint32_t size;
    uint64_t pad; /* выравнивание данных на 16 байт */
} Header;

static size_t live_bytes;
static size_t peak_bytes;
static int    oom_flag;
static int    corrupt_flag;

#if USE_QUARANTINE
#define QUARANTINE_SIZE 256
static Header *quarantine[QUARANTINE_SIZE];
static int     q_head;
#endif

static Header *hdr_of(void *ptr) { return (Header *)ptr - 1; }

void *game_alloc(size_t size)
{
    size_t total = sizeof(Header) + size;
    if (live_bytes + total > MEM_LIMIT) {
        oom_flag = 1;
        return NULL;
    }
    Header *h = calloc(1, total);
    if (!h) {
        oom_flag = 1;
        return NULL;
    }
    h->magic = MAGIC_ALIVE;
    h->size  = (uint32_t)size;
    live_bytes += total;
    if (live_bytes > peak_bytes)
        peak_bytes = live_bytes;
    return h + 1;
}

void game_free(void *ptr)
{
    if (!ptr)
        return;
    Header *h = hdr_of(ptr);
    if (h->magic != MAGIC_ALIVE) {
        /* Повторное освобождение или чужой указатель: куча повреждена.
         * Ничего не освобождаем, только фиксируем аварию. */
        corrupt_flag = 1;
        return;
    }
    live_bytes -= sizeof(Header) + h->size;
#if USE_QUARANTINE
    h->magic = MAGIC_FREED;
    memset(h + 1, POISON_BYTE, h->size);
    if (quarantine[q_head])
        free(quarantine[q_head]);
    quarantine[q_head] = h;
    q_head = (q_head + 1) % QUARANTINE_SIZE;
#else
    h->magic = 0;
    free(h);
#endif
}

void mem_flush_quarantine(void)
{
#if USE_QUARANTINE
    for (int i = 0; i < QUARANTINE_SIZE; i++) {
        free(quarantine[i]);
        quarantine[i] = NULL;
    }
    q_head = 0;
#endif
}

size_t mem_live_bytes(void) { return live_bytes; }
size_t mem_peak_bytes(void) { return peak_bytes; }
int    mem_oom(void) { return oom_flag; }
int    mem_corrupted(void) { return corrupt_flag; }

void mem_reset_flags(void)
{
    oom_flag     = 0;
    corrupt_flag = 0;
    peak_bytes   = live_bytes;
}
