/* echo_pool.c: Worker Thread를 미리 만들어 두고 연결을 Queue로 나눠 주는 Echo 서버
 * usage: ./echo_pool [port] [workers]   (기본 9000, 4) */
#include <pthread.h>
#include <sys/syscall.h>
#include "common.h"

#define QSIZE 64

static int queue[QSIZE];
static int head, tail, count;
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t not_empty = PTHREAD_COND_INITIALIZER;
static pthread_cond_t not_full = PTHREAD_COND_INITIALIZER;

static void put(int fd)                 /* accept한 Thread가 넣는다 */
{
    pthread_mutex_lock(&mu);
    while (count == QSIZE)
        pthread_cond_wait(&not_full, &mu);
    queue[tail] = fd;
    tail = (tail + 1) % QSIZE;
    count++;
    pthread_cond_signal(&not_empty);
    pthread_mutex_unlock(&mu);
}

static int take(void)                   /* Worker가 꺼낸다 */
{
    pthread_mutex_lock(&mu);
    while (count == 0)
        pthread_cond_wait(&not_empty, &mu);
    int fd = queue[head];
    head = (head + 1) % QSIZE;
    count--;
    pthread_cond_signal(&not_full);
    pthread_mutex_unlock(&mu);
    return fd;
}

static void *worker(void *arg)
{
    (void)arg;
    long tid = (long)syscall(SYS_gettid);
    for (;;) {
        int cfd = take();
        printf("worker %ld handles fd %d\n", tid, cfd);
        fflush(stdout);
        echo_loop(cfd);
    }
    return NULL;
}

int main(int argc, char *argv[])
{
    int lfd = listen_on(argc > 1 ? number(argv[1], 1, 65535) : 9000);
    int n = argc > 2 ? number(argv[2], 1, 64) : 4;
    for (int i = 0; i < n; i++) {
        pthread_t t;
        int err = pthread_create(&t, NULL, worker, NULL);
        if (err) { fprintf(stderr, "pthread_create: %s\n", strerror(err)); return 1; }
    }
    printf("pool server pid %d, %d workers\n", getpid(), n);
    fflush(stdout);
    for (;;) {
        int cfd = accept(lfd, NULL, NULL);
        if (cfd >= 0)
            put(cfd);
    }
}
