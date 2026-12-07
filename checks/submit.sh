#!/usr/bin/env bash
# submit.sh — триаж отчёта, как команда разработчиков в bug bounty.
#   make submit REPORT=reports/bug-A3-....md
#
# Автоматический вердикт, как на HackerOne:
#   Resolved     актив в scope + есть трофей (импакт доказан в игре) + не дубль
#                -> выплата по severity актива, записывается в .progress
#   Duplicate    отчёт по этому активу уже принимался -> 0
#   Informative  актив в scope, но трофея нет -> 0
#   N/A          актив вне scope A1..A5 -> 0 и -20 к репутации
set -u
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT" || exit 2

R="${1:-}"
[ -f "$R" ] || { echo "Нет файла отчёта. Пример: make submit REPORT=reports/bug-A3-...md"; exit 2; }

# актив берём из поля «Актив: AN» или из имени файла
asset="$(grep -oiE 'Актив:\**\s*A?([1-5])' "$R" | grep -oE '[1-5]' | head -1)"
[ -n "$asset" ] || asset="$(echo "$R" | grep -oE 'A[1-5]' | grep -oE '[1-5]' | head -1)"

declare -A PAYOUT=( [1]=300 [2]=200 [3]=100 [4]=100 [5]=300 )
declare -A SEV=( [1]=Critical [2]=High [3]=Medium [4]=Medium [5]=Critical )

get() { grep "^$1=" .progress 2>/dev/null | tail -1 | cut -d= -f2; }
set_progress() {
    [ -f .progress ] || : > .progress
    if grep -q "^$1=" .progress; then sed -i "s|^$1=.*|$1=$2|" .progress; else echo "$1=$2" >> .progress; fi
}

green() { printf '\033[32m%s\033[0m\n' "$1"; }
red()   { printf '\033[31m%s\033[0m\n' "$1"; }
yellow(){ printf '\033[33m%s\033[0m\n' "$1"; }

echo "== Триаж отчёта $R"

if [[ ! "$asset" =~ ^[1-5]$ ]]; then
    red "Статус: N/A — актив вне scope (ожидались A1..A5)."
    rep="$(get rep)"; rep="${rep:-0}"
    set_progress rep "$((rep - 20))"
    echo "Репутация: $((rep - 20)) (−20 за отчёт вне scope)."
    exit 0
fi

trophy="$(get "trophy$asset")"
if [ "${trophy:-0}" != "1" ]; then
    yellow "Статус: Informative — импакт не доказан."
    echo "Сначала проэксплуатируй уязвимость A$asset в самой игре (нужен трофей), потом сдавай отчёт."
    exit 0
fi

if [ "$(get "bounty$asset")" != "" ] && [ "$(get "bounty$asset")" -gt 0 ] 2>/dev/null; then
    yellow "Статус: Duplicate — отчёт по A$asset уже принят. Выплаты нет."
    exit 0
fi

pay="${PAYOUT[$asset]}"
set_progress "bounty$asset" "$pay"
green "Статус: Resolved (${SEV[$asset]}). Выплата: $pay."
echo "Теперь почини уязвимость и подтверди патч: make check N=$asset (+100)."
