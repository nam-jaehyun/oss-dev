/* lt_et.c: 같은 10바이트를 4바이트씩 읽을 때 Level/Edge Triggered가 알려 주는 횟수
 * usage: ./lt_et lt|et */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/epoll.h>

int main(int argc, char *argv[])
{
    if (argc != 2 || (strcmp(argv[1], "lt") && strcmp(argv[1], "et"))) {
        fprintf(stderr, "usage: %s lt|et\n", argv[0]);
        return 2;
    }
    int p[2];
    if (pipe(p) < 0) { perror("pipe"); return 1; }
    if (fcntl(p[0], F_SETFL, O_NONBLOCK) < 0) return 1;
    int ep = epoll_create1(0);
    struct epoll_event ev = { .events = EPOLLIN, .data.fd = p[0] };
    if (argv[1][0] == 'e')
        ev.events |= EPOLLET;                /* Edge Triggered */
    if (ep < 0 || epoll_ctl(ep, EPOLL_CTL_ADD, p[0], &ev) < 0) return 1;

    if (write(p[1], "0123456789", 10) != 10) return 1;   /* 10바이트 도착 */
    for (int i = 1; ; i++) {
        struct epoll_event out;
        int n = epoll_wait(ep, &out, 1, 200);  /* 0.2초 기다림 */
        if (n < 0) return 1;
        if (n == 0) {
            printf("timeout: no more events\n");
            break;
        }
        char buf[4];
        ssize_t r = read(p[0], buf, sizeof(buf));  /* 일부러 4바이트만 */
        if (r <= 0) return 1;
        printf("event %d: read %zd bytes \"%.*s\"\n", i, r, (int)(r > 0 ? r : 0), buf);
    }
    char rest[16];
    ssize_t left = read(p[0], rest, sizeof(rest));
    if (left < 0 && errno != EAGAIN && errno != EWOULDBLOCK) return 1;
    printf("left in buffer: %zd bytes\n", left < 0 ? 0 : left);
    return 0;
}
