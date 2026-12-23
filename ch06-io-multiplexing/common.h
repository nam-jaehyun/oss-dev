/* common.h: 듣는 Socket 만들기와 Echo 처리 (4강 echo_server.c에서 분리) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>

#include <signal.h>
#include <errno.h>

static int number(const char *s, int lo, int hi)
{
    if (s && *s && strspn(s, "0123456789") == strlen(s)) {
        long n = strtol(s, NULL, 10);
        if (n >= lo && n <= hi) return (int)n;
    }
    fprintf(stderr, "expected integer in %d..%d\n", lo, hi);
    exit(2);
}

static int write_all(int fd, const char *buf, size_t size)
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

static int listen_on(int port)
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

static inline void echo_loop(int cfd)          /* 상대가 닫을 때까지 받은 그대로 돌려준다 */
{
    char buf[1024];
    ssize_t n;
    while ((n = read(cfd, buf, sizeof(buf))) > 0)
        if (write_all(cfd, buf, n) < 0)
            break;
    close(cfd);
}
