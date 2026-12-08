/* Мини-фреймворк эксплойт-тестов: код 0 — атака отражена, 1 — удалась. Сборка с ASan. */
#ifndef HARNESS_H
#define HARNESS_H

#include <stdio.h>

static int g_failures;

/* без буфера: если ASan оборвёт процесс, уже напечатанное не потеряется */
__attribute__((constructor)) static void harness_unbuffered(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
}

#define ATTACK(desc) printf("  атака: %s\n", desc)

#define EXPECT(cond, ...)                                     \
    do {                                                      \
        if (cond) {                                           \
            printf("    [ok]   ");                            \
        } else {                                              \
            printf("    [FAIL] ");                            \
            g_failures++;                                     \
        }                                                     \
        printf(__VA_ARGS__);                                  \
        printf("\n");                                         \
    } while (0)

#define VERDICT()                                                         \
    do {                                                                  \
        if (g_failures) {                                                 \
            printf("  итог: атака удалась (%d проверок провалено)\n",     \
                   g_failures);                                           \
            return 1;                                                     \
        }                                                                 \
        printf("  итог: атака отражена\n");                               \
        return 0;                                                         \
    } while (0)

#endif
