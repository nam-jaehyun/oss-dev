/* echo_fork.c: 연결마다 fork()로 자식 Process를 만드는 Echo 서버
 * usage: ./echo_fork [port]   (기본 9000) */
#include <signal.h>
#include <sys/wait.h>
#include "common.h"

static void reap(int sig)               /* 끝난 자식을 거둬 Zombie를 막는다 */
{
    (void)sig;
    int saved = errno;
    while (waitpid(-1, NULL, WNOHANG) > 0)
        ;
    errno = saved;
}

int main(int argc, char *argv[])
{
    int lfd = listen_on(argc > 1 ? number(argv[1], 1, 65535) : 9000);
    signal(SIGCHLD, reap);
    printf("fork server pid %d\n", getpid());
    fflush(stdout);
    for (;;) {
        int cfd = accept(lfd, NULL, NULL);
        if (cfd < 0) continue;          /* 실패하면 다시 accept (안전장치) */
        pid_t pid = fork();
        if (pid < 0) { perror("fork"); close(cfd); continue; }
        if (pid == 0) {                 /* 자식: 이 연결만 처리 */
            close(lfd);
            printf("child %d handles fd %d\n", getpid(), cfd);
            fflush(stdout);
            echo_loop(cfd);
            _exit(0);
        }
        close(cfd);                     /* 부모: 연결 Socket은 자식 몫 */
    }
}
