CC = gcc
CFLAGS = -Wall -O2
PROGS = echo_server echo_client udp_server udp_client byteorder

# 이론 장의 실험 프로그램 (extra/)
EXTRAS = once_server listen_only slow_server burst_client

all: $(PROGS) $(EXTRAS)

%: %.c
	$(CC) $(CFLAGS) -o $@ $<

%: extra/%.c
	$(CC) $(CFLAGS) -o $@ $<

clean:
	rm -f $(PROGS) $(EXTRAS)
