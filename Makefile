# make | make run | make sast | make check [N=k] | make report N=k | make submit REPORT=… | make hint N=k | make balance

CC      ?= gcc
NCURSES := $(shell pkg-config --libs ncursesw 2>/dev/null || echo -lncursesw)
NC_CFLAGS := $(shell pkg-config --cflags ncursesw 2>/dev/null)

# Fortify и format-security выключены намеренно: иначе компилятор закроет A1/A5 за игрока.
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
