CC     ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -O2 -g
GENDIR ?= ../gen
SEED   ?=
N      ?=
ID     ?= B242270001

SRCS := src/main.c src/acl.c src/cap.c
OBJS := $(SRCS:.c=.o)

.PHONY: all gen task2 bench plot task1 clean

all: accessctl

accessctl: $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

src/%.o: src/%.c src/store.h
	$(CC) $(CFLAGS) -c -o $@ $<

# ---- Өгөгдсөн оролт үүсгэгч (lab08/Makefile-аас) ------------------------
gen:
	@test -n "$(SEED)" || { echo "usage: make gen SEED=<Student-ID> [N=<count>]"; exit 1; }
	@$(CC) -std=c11 -O2 -o .gen $(GENDIR)/gen.c
	@./.gen "$(SEED)" $(N) > policy.tsv || { rm -f .gen policy.tsv; exit 1; }
	@rm -f .gen
	@echo "policy.tsv generated for $(SEED)"

# ---- Даалгавар 2: туршилтын тэмдэглэл (logs/task2_*.log) ---------------
task2: accessctl
	@GENDIR=$(GENDIR) ID=$(ID) bash tests/task2.sh

# ---- Даалгавар 3: revoke-all хугацаа хэмжих -----------------------------
bench: accessctl
	@GENDIR=$(GENDIR) ID=$(ID) bash tests/bench.sh

plot:
	python3 tests/plot.py data/bench.tsv docs/revoke_all.png

# ---- Даалгавар 1: chmod/ACL/umask/mount/adduser (sudo шаардлагатай) -----
task1:
	bash tests/task1.sh

clean:
	rm -f accessctl src/*.o .gen
