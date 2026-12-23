/* cs.c: Lock 안에서 느린 일을 할 때와 밖에서 할 때의 시간 비교
 * usage: ./cs wide|narrow   Thread 4개가 각각 100번, 한 번에 1ms 일하고 counter를 1 늘린다 */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <time.h>

static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static long counter;
static int wide;

static void *work(void *arg)
{
    (void)arg;
    for (int i = 0; i < 100; i++) {
        if (wide) {
            pthread_mutex_lock(&mu);
            usleep(1000);       /* 느린 일까지 Lock 안에서 */
            counter++;
            pthread_mutex_unlock(&mu);
        } else {
            usleep(1000);       /* 느린 일은 Lock 밖에서 */
            pthread_mutex_lock(&mu);
            counter++;
            pthread_mutex_unlock(&mu);
        }
    }
    return NULL;
}

int main(int argc, char *argv[])
{
    wide = argc > 1 && strcmp(argv[1], "wide") == 0;
    pthread_t t[4];
    struct timespec s, e;
    clock_gettime(CLOCK_MONOTONIC, &s);
    for (int i = 0; i < 4; i++) pthread_create(&t[i], NULL, work, NULL);
    for (int i = 0; i < 4; i++) pthread_join(t[i], NULL);
    clock_gettime(CLOCK_MONOTONIC, &e);
    double ms = (e.tv_sec - s.tv_sec) * 1e3 + (e.tv_nsec - s.tv_nsec) / 1e6;
    printf("%-6s counter=%ld (%.0f ms)\n", wide ? "wide" : "narrow", counter, ms);
    return 0;
}
