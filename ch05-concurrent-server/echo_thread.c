/* echo_thread.c: 연결마다 Thread를 만드는 Echo 서버
 * usage: ./echo_thread [port]   (기본 9000) */
#include <pthread.h>
#include <sys/syscall.h>
#include "common.h"

static void *serve(void *arg)
{
    int cfd = (int)(long)arg;
    printf("thread %ld handles fd %d\n", (long)syscall(SYS_gettid), cfd);
    fflush(stdout);
    echo_loop(cfd);
    return NULL;
}

int main(int argc, char *argv[])
{
    int lfd = listen_on(argc > 1 ? number(argv[1], 1, 65535) : 9000);
    printf("thread server pid %d\n", getpid());
    fflush(stdout);
    for (;;) {
        int cfd = accept(lfd, NULL, NULL);
        if (cfd < 0) continue;
        pthread_t t;
        int err = pthread_create(&t, NULL, serve, (void *)(long)cfd);
        if (err) {
            fprintf(stderr, "pthread_create: %s\n", strerror(err));
            close(cfd);
            continue;
        }
        pthread_detach(t);              /* 끝나면 스스로 정리 */
    }
}
