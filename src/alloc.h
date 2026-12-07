/*
 * alloc.h — аллокатор «огорода».
 *
 * Все динамические объекты игры (зомби, горошины) создаются через
 * game_alloc/game_free. Аллокатор:
 *   - считает, сколько памяти сейчас занято (это видно в HUD как «Память»);
 *   - имеет жёсткий лимит MEM_LIMIT — при превышении игра «падает» (OOM);
 *   - проверяет заголовок блока при освобождении и замечает
 *     повторное освобождение/повреждение кучи — игра тоже «падает».
 *
 * Атрибуты ownership_* подсказывают статическому анализатору clang
 * (scan-build), что это пара «выделить/освободить», как malloc/free.
 * Для cppcheck то же самое описано в checks/game_alloc.cfg.
 */
#ifndef ALLOC_H
#define ALLOC_H

#include <stddef.h>

#define MEM_LIMIT (32 * 1024) /* байт на весь огород */

#if defined(__clang__)
#  define OWN_RETURNS __attribute__((ownership_returns(malloc)))
#  define OWN_TAKES   __attribute__((ownership_takes(malloc, 1)))
#else
#  define OWN_RETURNS __attribute__((malloc))
#  define OWN_TAKES
#endif

void  *game_alloc(size_t size) OWN_RETURNS;
void   game_free(void *ptr) OWN_TAKES;

size_t mem_live_bytes(void);  /* сколько занято сейчас             */
size_t mem_peak_bytes(void);  /* максимум за всё время              */
int    mem_oom(void);         /* был ли отказ из-за лимита          */
int    mem_corrupted(void);   /* замечено ли повреждение кучи       */
void   mem_reset_flags(void); /* сбросить флаги перед новым уровнем */
void   mem_flush_quarantine(void);

#endif
