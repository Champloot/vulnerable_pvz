#!/usr/bin/env bash
# make sast — все SAST-инструменты; каждая находка — одна строка «файл:строка: …».
set -u
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT" || exit 2
rm -rf reports/*.txt reports/scan-build
mkdir -p reports
SRC="src/alloc.c src/game.c src/garden.c src/entities.c src/player.c src/progress.c src/save.c"

# flawfinder: только риск 3+ (ниже — шум вроде «статический массив char»)
flawfinder --quiet --dataonly --singleline --minlevel=3 $SRC > reports/flawfinder.txt 2>&1

cppcheck --library=checks/game_alloc.cfg --enable=warning --quiet \
    --template='{file}:{line}: [{id}] {message}' $SRC 2> reports/cppcheck.txt

semgrep --config checks/rules/ --metrics=off --quiet --emacs src/ > reports/semgrep.txt 2>&1

: > reports/clang.txt
for f in $SRC; do
    clang --analyze -Isrc -o /dev/null "$f" 2>&1 | grep 'warning:' >> reports/clang.txt
done

echo "Находки по файлам (инструмент: количество):"
for f in $SRC; do
    line="  $f:"
    for t in flawfinder cppcheck semgrep clang; do
        n=$(grep -c "^$f:" "reports/$t.txt" 2>/dev/null)
        [ "${n:-0}" -gt 0 ] && line="$line $t=$n"
    done
    echo "$line"
done
echo "Подробно: grep src/player.c reports/*.txt"
