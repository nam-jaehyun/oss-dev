/* nb.c: 데이터가 없는 Socket을 Blocking과 Non-blocking으로 read할 때의 차이 */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <time.h>
#include <sys/wait.h>
#include <sys/socket.h>

static double now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

int main(void)
{
    int sv[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sv) < 0) return 1;     /* 서로 연결된 Socket 한 쌍 */
    char buf[16];

    int flags = fcntl(sv[0], F_GETFL);
    if (flags < 0 || fcntl(sv[0], F_SETFL, flags | O_NONBLOCK) < 0) return 1;
    double t0 = now();
    ssize_t n = read(sv[0], buf, sizeof(buf));
    printf("nonblock: n=%zd errno=%s (%.2f ms)\n", n,
           n < 0 && errno == EAGAIN ? "EAGAIN" : strerror(errno), now() - t0);

    if (write(sv[1], "hi", 2) != 2) return 1;
    n = read(sv[0], buf, sizeof(buf));
    printf("nonblock: n=%zd after write\n", n);

    if (n != 2 || fcntl(sv[0], F_SETFL, flags) < 0) return 1;
    pid_t pid = fork();
    if (pid < 0) return 1;
    if (!pid) { close(sv[0]); sleep(1); _exit(write(sv[1], "late", 4) != 4); }
    close(sv[1]);
    t0 = now();
    n = read(sv[0], buf, sizeof(buf));
    printf("blocking: n=%zd (%.0f ms)\n", n, now() - t0);
    int status;
    return waitpid(pid, &status, 0) < 0 || status != 0 || n != 4;
}
