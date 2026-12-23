/* bench.c: 클라이언트 C개가 동시에 접속해 각각 R번 왕복하는 데 걸린 시간
 * usage: ./bench port clients rounds [hold_ms] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <time.h>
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

static int port, rounds, hold_ms;

static void *client(void *arg)
{
    (void)arg;
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) { perror("socket"); return (void *)1; }
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("connect"); close(fd);
        return (void *)1;
    }
    char buf[64];
    for (int i = 0; i < rounds; i++) {
        if (write_all(fd, "ping\n", 5) < 0) { close(fd); return (void *)1; }
        size_t got = 0;
        while (got < 5) {
            ssize_t n = read(fd, buf + got, 5 - got);
            if (n < 0 && errno == EINTR) continue;
            if (n <= 0) { close(fd); return (void *)1; }
            got += (size_t)n;
        }
        if (memcmp(buf, "ping\n", 5) && memcmp(buf, "PONG\n", 5)) { close(fd); return (void *)1; }
        if (hold_ms)
            usleep(hold_ms * 1000);         /* 응답을 받은 클라이언트의 대기 */
    }
    close(fd);
    return NULL;
}

int main(int argc, char *argv[])
{
    if (argc < 4 || argc > 5) {
        fprintf(stderr, "usage: %s port clients rounds [hold_ms]\n", argv[0]);
        return 2;
    }
    signal(SIGPIPE, SIG_IGN);
    port = number(argv[1], 1, 65535);
    int c = number(argv[2], 1, 100);
    rounds = number(argv[3], 1, 1000);
    hold_ms = argc > 4 ? number(argv[4], 0, 3000) : 0;
    pthread_t *t = malloc(sizeof(pthread_t) * c);
    if (!t) return 1;
    struct timespec a, b;
    clock_gettime(CLOCK_MONOTONIC, &a);
    for (int i = 0; i < c; i++)
        if (pthread_create(&t[i], NULL, client, NULL)) return 1;
    for (int i = 0; i < c; i++)
    {
        void *result;
        if (pthread_join(t[i], &result) || result) {
            fprintf(stderr, "incomplete benchmark\n"); return 1;
        }
    }
    free(t);
    clock_gettime(CLOCK_MONOTONIC, &b);
    double ms = (b.tv_sec - a.tv_sec) * 1e3 + (b.tv_nsec - a.tv_nsec) / 1e6;
    printf("%d client%s x %d rounds: %.0f ms\n", c, c == 1 ? "" : "s", rounds, ms);
    return 0;
}
