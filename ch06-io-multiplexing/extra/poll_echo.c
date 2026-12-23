/* poll_echo.c: Thread 하나가 poll()로 여러 Socket을 감시하는 Echo 서버
 * usage: ./poll_echo [port]   (기본 9000) */
#include <poll.h>
#include "../common.h"

#define MAXC 4096

int main(int argc, char *argv[])
{
    static struct pollfd fds[MAXC];      /* 감시할 fd와 관심 이벤트의 배열 */
    int nfds = 1;
    fds[0].fd = listen_on(argc > 1 ? number(argv[1], 1, 65535) : 9000);
    fds[0].events = POLLIN;
    printf("poll server\n");
    fflush(stdout);
    for (;;) {
        if (poll(fds, nfds, -1) < 0) { perror("poll"); return 1; }
        for (int i = nfds - 1; i >= 0; i--) {
            if (!(fds[i].revents & (POLLIN | POLLHUP | POLLERR)))
                continue;
            if (i == 0) {                            /* 새 연결 */
                int cfd = accept(fds[0].fd, NULL, NULL);
                if (cfd < 0) { perror("accept"); return 1; }
                if (nfds == MAXC) close(cfd);
                else {
                    fds[nfds].fd = cfd;
                    fds[nfds].events = POLLIN;
                    nfds++;
                }
                continue;
            }
            char buf[1024];
            ssize_t n = read(fds[i].fd, buf, sizeof(buf));
            if (n <= 0 || write_all(fds[i].fd, buf, n) < 0) {                            /* 닫힘: 마지막 칸을 이 자리로 */
                close(fds[i].fd);
                fds[i] = fds[--nfds];
            }
        }
    }
}
