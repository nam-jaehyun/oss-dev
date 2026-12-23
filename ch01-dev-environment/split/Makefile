CC = gcc
CFLAGS = -Wall -Wextra -g -O0
OBJS = main.o avg.o

stats: $(OBJS)
	$(CC) -o $@ $^

%.o: %.c avg.h
	$(CC) $(CFLAGS) -c $<

.PHONY: clean test
clean:
	rm -f stats $(OBJS)

test: stats
	printf "10 20 30\\n" | ./stats
