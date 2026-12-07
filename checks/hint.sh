#!/usr/bin/env bash
# hint.sh — подсказка по активу (стоит очков).
#   make hint N=3
# Каждый вызов открывает следующую подсказку и пишет hintsN в .progress
# (−20 очков за подсказку). Подсказки идут от общего к частному, но код
# за игрока не исправляют.
set -u
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT" || exit 2

N="${1:-}"
case "$N" in 1|2|3|4|5) ;; *) echo "Укажи актив: make hint N=<1..5>"; exit 2 ;; esac

h1=( "" \
 "A1: загляни в src/player.c, функция player_set_name — куда и сколько копируется ввод."
 "A2: src/garden.c, garden_in_bounds — сравни допустимый диапазон индексов с размером массива."
 "A3: src/entities.c, pea_hit_target и zombie_kill — что происходит с указателем после смерти цели."
 "A4: src/entities.c, peas_update — каждый ли game_alloc снаряда сопровождается game_free."
 "A5: src/player.c, player_format_nameplate — как имя игрока попадает в snprintf." )
h2=( "" \
 "A1: буфер name — 16 байт, а strcpy не знает длину ввода (NAME_INPUT_MAX = 64). CWE-120."
 "A2: col <= GRID_COLS пропускает col == GRID_COLS — это индекс за концом ряда. CWE-193/787."
 "A3: второй самонаводящийся горох хранит указатель на уже освобождённого зомби. CWE-416."
 "A4: снаряд, улетевший за край, убирается из списка или нет? CWE-401."
 "A5: имя идёт как строка формата, а не как аргумент %s. CWE-134." )
h3=( "" \
 "A1: ограничь копирование: snprintf(p->name, sizeof p->name, \"%s\", input)."
 "A2: верни границу col < GRID_COLS (и строки < GRID_ROWS)."
 "A3: после zombie_kill обнуляй p->target у всех снарядов, нацеленных на этого зомби (или храни id)."
 "A4: при удалении снаряда из списка вызывай game_free(p); очищай всё при выходе с уровня."
 "A5: snprintf(out, n, \"%s\", p->name)." )

get() { grep "^hints$N=" .progress 2>/dev/null | tail -1 | cut -d= -f2; }
set_h() { [ -f .progress ] || : > .progress
    if grep -q "^hints$N=" .progress; then sed -i "s|^hints$N=.*|hints$N=$1|" .progress; else echo "hints$N=$1" >> .progress; fi; }

n="$(get)"; n="${n:-0}"
case "$n" in
    0) echo "${h1[$N]}"; set_h 1 ;;
    1) echo "${h2[$N]}"; set_h 2 ;;
    *) echo "${h3[$N]}"; set_h 3 ;;
esac
echo "(взято подсказок по A$N: $(( n + 1 >= 3 ? 3 : n + 1 )), −20 очков за каждую)"
