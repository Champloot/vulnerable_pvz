#!/usr/bin/env bash
# sast_report.sh — прогнать все SAST-инструменты и сложить отчёты в reports/.
# Пригодится для раздела «варианты тестирования»: видно, кто что находит.
set -u
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT" || exit 2
mkdir -p reports
SRC="src/alloc.c src/game.c src/garden.c src/entities.c src/player.c src/progress.c src/save.c"

echo "== flawfinder -> reports/flawfinder.txt"
flawfinder --quiet $SRC > reports/flawfinder.txt 2>&1 || true

echo "== cppcheck -> reports/cppcheck.txt"
cppcheck --library=checks/game_alloc.cfg --enable=warning,portability \
    --inconclusive --quiet $SRC 2> reports/cppcheck.txt || true

echo "== semgrep (свои правила) -> reports/semgrep.txt"
semgrep --config checks/rules/ --metrics=off --quiet src/ > reports/semgrep.txt 2>&1 || true

echo "== clang scan-build -> reports/scan-build.txt"
scan-build -o reports/scan-build --use-analyzer="$(command -v clang)" \
    gcc -std=c11 -Isrc -c $SRC -o /dev/null > reports/scan-build.txt 2>&1 || true

echo
echo "Готово. Сводка находок по инструментам:"
printf "  flawfinder : %s\n" "$(grep -c 'CWE-' reports/flawfinder.txt 2>/dev/null)"
printf "  cppcheck   : %s\n" "$(grep -c ':' reports/cppcheck.txt 2>/dev/null)"
printf "  semgrep    : %s\n" "$(grep -c 'Finding\|❱' reports/semgrep.txt 2>/dev/null)"
echo "Отчёты лежат в reports/."
