/* counter.c: 여러 Thread가 공유 변수 하나를 증가시킬 때의 Race Condition
 * usage: ./counter none|mutex|spin|atomic [threads] [loops]   (기본 4, 1000000) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <time.h>

static long counter;
static int loops;
static const char *mode;
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_spinlock_t spin;

static void *work(void *arg)
{
    (void)arg;
    for (int i = 0; i < loops; i++) {
        if (mode[0] == 'n') {                    /* none: 보호 없음 */
            counter++;
        } else if (mode[0] == 'm') {             /* mutex */
            pthread_mutex_lock(&mu);
            counter++;
            pthread_mutex_unlock(&mu);
        } else if (mode[0] == 's') {             /* spin */
            pthread_spin_lock(&spin);
            counter++;
            pthread_spin_unlock(&spin);
        } else {                                 /* atomic */
            __atomic_fetch_add(&counter, 1, __ATOMIC_SEQ_CST);
        }
    }
    return NULL;
}


static int number(const char *s, int lo, int hi)
{
    if (s && *s && strspn(s, "0123456789") == strlen(s)) {
        long n = strtol(s, NULL, 10);
        if (n >= lo && n <= hi) return (int)n;
    }
    fprintf(stderr, "expected integer in %d..%d\n", lo, hi);
    exit(2);
}

int main(int argc, char *argv[])
{
    if (argc < 2 || argc > 4 || (strcmp(argv[1], "none") && strcmp(argv[1], "mutex") &&
        strcmp(argv[1], "spin") && strcmp(argv[1], "atomic"))) {
        fprintf(stderr, "usage: %s none|mutex|spin|atomic [threads] [loops]\n", argv[0]);
        return 2;
    }
    mode = argv[1];
    int n = argc > 2 ? number(argv[2], 1, 64) : 4;
    loops = argc > 3 ? number(argv[3], 1, 10000000) : 1000000;
    if (pthread_spin_init(&spin, PTHREAD_PROCESS_PRIVATE)) return 1;
    pthread_t t[64];
    struct timespec a, b;
    clock_gettime(CLOCK_MONOTONIC, &a);
    for (int i = 0; i < n; i++)
        if (pthread_create(&t[i], NULL, work, NULL)) return 1;
    for (int i = 0; i < n; i++)
        if (pthread_join(t[i], NULL)) return 1;
    pthread_spin_destroy(&spin);
    clock_gettime(CLOCK_MONOTONIC, &b);
    double ms = (b.tv_sec - a.tv_sec) * 1e3 + (b.tv_nsec - a.tv_nsec) / 1e6;
    printf("%-6s expected %ld, got %ld (%.0f ms)\n", mode, (long)n * loops, counter, ms);
    return 0;
}
