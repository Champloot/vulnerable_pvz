# Огород против нежити — уязвимый тренажёр.
#
#   make              собрать игру (./pvz)
#   make run          собрать и запустить
#   make check DAY=N  проверить, закрыта ли уязвимость дня N (SAST + эксплойт)
#   make check        проверить все дни
#   make hint DAY=N   взять подсказку (стоит очков)
#   make sast         прогнать все SAST-инструменты, отчёты в reports/
#   make asan         собрать игру с AddressSanitizer (./pvz-asan)
#   make clean

CC      ?= gcc
NCURSES := $(shell pkg-config --libs ncursesw 2>/dev/null || echo -lncursesw)
NC_CFLAGS := $(shell pkg-config --cflags ncursesw 2>/dev/null)

# Защиты компилятора, которые «закрыли» бы уязвимости за игрока, выключены
# намеренно: _FORTIFY_SOURCE поймал бы переполнение в strcpy (день 1), а
# -Werror=format-security не дал бы собрать уязвимость форматной строки
# (день 5). На NixOS их включает обёртка компилятора — см. flake.nix.
CFLAGS  ?= -std=c11 -Wall -Wextra -O0 -g
CFLAGS  += -D_POSIX_C_SOURCE=200809L -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0 -Wno-format-security $(NC_CFLAGS)

CORE    := src/alloc.c src/game.c src/garden.c src/entities.c src/player.c src/progress.c src/save.c
UI      := src/ui.c src/main.c
HEADERS := $(wildcard src/*.h)

ASAN    := -fsanitize=address -fno-omit-frame-pointer

.PHONY: all run asan check hint sast clean balance report submit

all: pvz

pvz: $(CORE) $(UI) $(HEADERS)
	$(CC) $(CFLAGS) -o $@ $(CORE) $(UI) $(NCURSES)

pvz-asan: $(CORE) $(UI) $(HEADERS)
	$(CC) $(CFLAGS) $(ASAN) -o $@ $(CORE) $(UI) $(NCURSES)

asan: pvz-asan

run: pvz
	./pvz

# Эксплойт-тесты: ядро игры + сценарий атаки, всегда под ASan.
build/exploit_day%: tests/exploit_day%.c tests/harness.h $(CORE) $(HEADERS)
	@mkdir -p build
	$(CC) $(CFLAGS) $(ASAN) -Isrc -o $@ $< $(CORE)

# Симуляция баланса: бот-«честный игрок» проходит дни по 50 раз.
build/balance_sim: tools/balance_sim.c $(CORE) $(HEADERS)
	@mkdir -p build
	$(CC) $(CFLAGS) -O2 -Isrc -o $@ tools/balance_sim.c $(CORE)

balance: build/balance_sim
	@./build/balance_sim $(N)

check:
	@./checks/check.sh $(N)

report:
	@./checks/report.sh $(N)

submit:
	@./checks/submit.sh $(REPORT)

hint:
	@./checks/hint.sh $(N)

sast:
	@./checks/sast_report.sh

clean:
	rm -rf pvz pvz-asan build reports
