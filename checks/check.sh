#!/usr/bin/env bash
# check.sh — проверка, закрыта ли уязвимость одного актива.
#
#   make check N=3   проверить актив A3
#   make check       проверить все активы A1..A5
#
# Для актива проверка проходит в два этапа:
#   1) SAST: инструмент из таблицы ниже больше НЕ должен находить дефект
#      в закреплённом за активом файле;
#   2) эксплойт: tests/exploit_dayN собирается с AddressSanitizer и должен
#      завершиться с кодом 0 (атака отражена).
# Оба этапа пройдены -> уязвимость закрыта, в .progress пишется fixed N=1.
set -u

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT" || exit 2
CC="${CC:-gcc}"
CFLAGS="-std=c11 -Isrc -O0 -g -D_POSIX_C_SOURCE=200809L -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0 -Wno-format-security"
ASAN="-fsanitize=address -fno-omit-frame-pointer"
CORE="src/alloc.c src/game.c src/garden.c src/entities.c src/player.c src/progress.c src/save.c"

# актив -> «где искать» (файл, по которому работает SAST этого актива)
declare -A FILE=( [1]=src/player.c [2]=src/garden.c [3]=src/entities.c [4]=src/entities.c [5]=src/player.c )
declare -A DESC=( [1]="A1 переполнение буфера имени" [2]="A2 запись за край грядки"
                  [3]="A3 use-after-free снаряда" [4]="A4 утечка памяти снарядов"
                  [5]="A5 форматная строка в HUD" )

green() { printf '\033[32m%s\033[0m\n' "$1"; }
red()   { printf '\033[31m%s\033[0m\n' "$1"; }

set_progress() { # key value
    local f="$ROOT/.progress"
    [ -f "$f" ] || : > "$f"
    if grep -q "^$1=" "$f" 2>/dev/null; then
        sed -i "s|^$1=.*|$1=$2|" "$f"
    else
        echo "$1=$2" >> "$f"
    fi
}

# --- этап 1: SAST по активу ---
sast_clean() {
    local n="$1" file="${FILE[$n]}" hits=0
    case "$n" in
        1) flawfinder --quiet --dataonly "$file" 2>/dev/null | grep -q 'strcpy' && hits=1
           semgrep --config checks/rules/dangerous-strcpy.yml --error -q "$file" >/dev/null 2>&1 || hits=1 ;;
        2) semgrep --config checks/rules/bounds-off-by-one.yml --error -q "$file" >/dev/null 2>&1 || hits=1 ;;
        3) # clang static analyzer: use-after-free
           clang --analyze -Isrc -Xanalyzer -analyzer-output=text "$file" 2>&1 | grep -qi 'use of memory after it is freed' && hits=1 ;;
        4) cppcheck --library=checks/game_alloc.cfg --enable=warning -q "$file" 2>&1 | grep -qi 'memleak' && hits=1 ;;
        5) flawfinder --quiet --dataonly "$file" 2>/dev/null | grep -q 'CWE-134' && hits=1
           semgrep --config checks/rules/format-string.yml --error -q "$file" >/dev/null 2>&1 || hits=1 ;;
    esac
    return $hits # 0 = чисто
}

# --- этап 2: эксплойт под ASan ---
exploit_blocked() {
    local n="$1"
    mkdir -p build
    $CC $CFLAGS $ASAN -o "build/exploit_day$n" "tests/exploit_day$n.c" $CORE 2>/tmp/cc_$n.log
    if [ $? -ne 0 ]; then
        red "    не компилируется эксплойт-тест:"; cat /tmp/cc_$n.log; return 1
    fi
    ASAN_OPTIONS=detect_leaks=1 "./build/exploit_day$n" >/tmp/ex_$n.log 2>&1
    return $?
}

check_one() {
    local n="$1"
    echo "== Актив A$n: ${DESC[$n]}  (файл ${FILE[$n]})"
    local ok=1

    if sast_clean "$n"; then
        green "   [1/2] SAST: дефект не найден"
    else
        red   "   [1/2] SAST: инструмент всё ещё находит дефект в ${FILE[$n]}"
        ok=0
    fi

    if exploit_blocked "$n"; then
        green "   [2/2] эксплойт: атака отражена"
    else
        red   "   [2/2] эксплойт: атака удалась (см. /tmp/ex_$n.log)"
        tail -3 /tmp/ex_$n.log | sed 's/^/        /'
        ok=0
    fi

    if [ $ok -eq 1 ]; then
        set_progress "fixed$n" 1
        green "   => A$n закрыт. +100 очков."
        return 0
    else
        set_progress "fixed$n" 0
        red   "   => A$n ещё уязвим."
        return 1
    fi
}

N="${1:-}"
if [ -n "$N" ]; then
    check_one "$N"; exit $?
fi
rc=0
for n in 1 2 3 4 5; do check_one "$n" || rc=1; echo; done
exit $rc
