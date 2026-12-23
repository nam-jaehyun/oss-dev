CC = gcc
CFLAGS = -Wall -O2
LDLIBS = -pthread
PROGS = kvd kvd_pool kvload

all: $(PROGS)

$(PROGS): work.h

%: %.c
	$(CC) $(CFLAGS) -o $@ $< $(LDLIBS)

clean:
	rm -f $(PROGS)
