/* select_echo.c: Thread 하나가 select()로 여러 Socket을 감시하는 Echo 서버
 * usage: ./select_echo [port]   (기본 9000) */
#include <sys/select.h>
#include "common.h"

int main(int argc, char *argv[])
{
    int lfd = listen_on(argc > 1 ? number(argv[1], 1, 65535) : 9000);
    fd_set all;                          /* 감시할 fd 집합 */
    FD_ZERO(&all);
    if (lfd >= FD_SETSIZE) { close(lfd); return 1; }
    FD_SET(lfd, &all);
    int maxfd = lfd;
    printf("select server, FD_SETSIZE %d\n", FD_SETSIZE);
    fflush(stdout);
    for (;;) {
        fd_set ready = all;              /* select가 덮어쓰므로 매번 복사 */
        int n = select(maxfd + 1, &ready, NULL, NULL, NULL);
        if (n < 0) { perror("select"); return 1; }
        for (int fd = 0; fd <= maxfd; fd++) {      /* 준비된 fd를 하나씩 찾는다 */
            if (!FD_ISSET(fd, &ready))
                continue;
            if (fd == lfd) {
                int cfd = accept(lfd, NULL, NULL);
                if (cfd < 0) { perror("accept"); return 1; }
                if (cfd >= FD_SETSIZE) { close(cfd); continue; }
                FD_SET(cfd, &all);
                if (cfd > maxfd) maxfd = cfd;
                printf("accept fd %d (ready %d)\n", cfd, n);
                fflush(stdout);
            } else {
                char buf[1024];
                ssize_t r = read(fd, buf, sizeof(buf));
                if (r <= 0) {
                    close(fd);
                    FD_CLR(fd, &all);
                } else if (write_all(fd, buf, r) < 0) {
                    close(fd);
                    FD_CLR(fd, &all);
                }
            }
        }
    }
}
