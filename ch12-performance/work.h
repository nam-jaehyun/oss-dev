#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>

#include <signal.h>
#include <errno.h>

static inline int number(const char *s, int lo, int hi)
{
    if (s && *s && strspn(s, "0123456789") == strlen(s)) {
        long n = strtol(s, NULL, 10);
        if (n >= lo && n <= hi) return (int)n;
    }
    fprintf(stderr, "expected integer in %d..%d\n", lo, hi);
    exit(2);
}

static inline int write_all(int fd, const char *buf, size_t size)
{
    while (size > 0) {
        ssize_t sent = write(fd, buf, size);
        if (sent < 0 && errno == EINTR) continue;
        if (sent <= 0) return -1;
        buf += sent;
        size -= (size_t)sent;
    }
    return 0;
}

static inline int listen_on(int port)
{
    int lfd = socket(AF_INET, SOCK_STREAM, 0);
    if (lfd < 0) { perror("socket"); exit(1); }
    signal(SIGPIPE, SIG_IGN);
    int on = 1;
    if (setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on)) < 0) {
        perror("setsockopt"); exit(1);
    }
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(port);
    if (bind(lfd, (struct sockaddr *)&addr, sizeof(addr)) < 0 || listen(lfd, 128) < 0) {
        perror("bind/listen");
        exit(1);
    }
    return lfd;
}

/* work.h: 요청 하나를 처리하는 데 CPU 시간이 드는 상황을 흉내 낸다 */
static _Thread_local volatile unsigned long sink;

static inline void burn(long n)
{
    unsigned long h = 5381;
    for (long i = 0; i < n; i++)
        h = h * 33 + (unsigned long)i;
    sink = h;                       /* 컴파일러가 반복을 지우지 못하게 */
}
