CC      ?= cc
CFLAGS  ?= -std=c11 -O1 -g -Wall -Wextra -Wno-unused-parameter -Wno-unused-variable -I.

SRCS = main.c ir/util.c ir/module.c ir/analysis.c ir/eval.c ir/verify.c ir/print.c ir/parse.c ir/interp.c \
       frontend/frontend.c frontend/myc.c \
       pass/pass.c pass/constfold.c pass/dce.c pass/peephole.c pass/layout.c

OBJS = $(SRCS:.c=.o)

mymodular: $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS)

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

clean:
	rm -f $(OBJS) mymodular

.PHONY: clean

test: mymodular
	sh tests/run.sh

.PHONY: test
