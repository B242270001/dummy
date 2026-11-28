CC      ?= gcc
CFLAGS  ?= -std=c11 -Wall -Wextra -g -O0
CFLAGS  += -D_DEFAULT_SOURCE
TESTDIR ?= ../tests

TOOLS     := mkfs fsls fscp fscat fsrm fsstat
TOOL_SRCS := $(addprefix src/,$(addsuffix .c,$(TOOLS)))
LIB_SRCS  := $(filter-out $(TOOL_SRCS),$(wildcard src/*.c))
LIB_OBJS  := $(LIB_SRCS:.c=.o)

.PHONY: all test asan memcheck clean

all: $(TOOLS)

$(TOOLS): %: src/%.o $(LIB_OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

src/%.o: src/%.c src/fs.h
	$(CC) $(CFLAGS) -c -o $@ $<

test: all
	@bash $(TESTDIR)/test_mnufs.sh .

asan: clean
	$(MAKE) CFLAGS="$(CFLAGS) -fsanitize=address,undefined" \
	        LDFLAGS="-fsanitize=address,undefined"
	@bash $(TESTDIR)/test_mnufs.sh .

memcheck: all
	@RUN="valgrind -q --leak-check=full --error-exitcode=99" \
	  bash $(TESTDIR)/test_mnufs.sh .

clean:
	rm -f $(TOOLS) src/*.o disk.img

# ---- Даалгавар 1, 3 ---------------------------------------------------
.PHONY: task1 frag

task1:
	bash tests/task1.sh

frag: all
	python3 tests/frag.py
