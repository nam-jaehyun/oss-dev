CC = gcc
CFLAGS = -Wall -O2
LDLIBS = -pthread
PROGS = select_echo lt_et kvd echo_thread bench

# 이론 장의 실험 프로그램 (extra/)
EXTRAS = nb fdset

all: $(PROGS) $(EXTRAS)

select_echo echo_thread kvd kvd_count: common.h

%: %.c
	$(CC) $(CFLAGS) -o $@ $< $(LDLIBS)

%: extra/%.c
	$(CC) $(CFLAGS) -o $@ $< $(LDLIBS)

clean:
	rm -f $(PROGS) $(EXTRAS)
