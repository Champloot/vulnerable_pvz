/* Аллокатор огорода: учёт памяти (шкала «Память»), лимит MEM_LIMIT, ловит повторный free. */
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
