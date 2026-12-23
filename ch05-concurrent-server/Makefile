CC = gcc
CFLAGS = -Wall -O2
LDLIBS = -pthread
PROGS = echo_server echo_client echo_fork echo_thread echo_pool counter bench

# 이론 장의 실험 프로그램 (extra/)
EXTRAS = argbug share deadlock cs

all: $(PROGS) $(EXTRAS)

echo_fork echo_thread echo_pool: common.h

%: %.c
	$(CC) $(CFLAGS) -o $@ $< $(LDLIBS)

%: extra/%.c
	$(CC) $(CFLAGS) -Wno-unused-result -o $@ $< $(LDLIBS)

clean:
	rm -f $(PROGS) $(EXTRAS)
