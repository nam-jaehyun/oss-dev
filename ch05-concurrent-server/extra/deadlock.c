/* deadlock.c: 두 Thread가 Lock 두 개를 서로 다른 순서로 잡는다
 * usage: ./deadlock cross|ordered   cross는 순서가 엇갈리고 ordered는 같은 순서다 */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>

static pthread_mutex_t a = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t b = PTHREAD_MUTEX_INITIALIZER;
static int ordered;

static void *t1(void *arg)
{
    (void)arg;
    pthread_mutex_lock(&a);
    usleep(100000);             /* 상대가 다른 Lock을 잡을 시간 */
    pthread_mutex_lock(&b);
    printf("t1 got a, b\n");
    pthread_mutex_unlock(&b);
    pthread_mutex_unlock(&a);
    return NULL;
}

static void *t2(void *arg)
{
    (void)arg;
    pthread_mutex_t *first = ordered ? &a : &b;
    pthread_mutex_t *second = ordered ? &b : &a;
    pthread_mutex_lock(first);
    usleep(100000);
    pthread_mutex_lock(second);
    printf("t2 got %s\n", ordered ? "a, b" : "b, a");
    pthread_mutex_unlock(second);
    pthread_mutex_unlock(first);
    return NULL;
}

int main(int argc, char *argv[])
{
    ordered = argc > 1 && strcmp(argv[1], "ordered") == 0;
    pthread_t x, y;
    pthread_create(&x, NULL, t1, NULL);
    pthread_create(&y, NULL, t2, NULL);
    pthread_join(x, NULL);
    pthread_join(y, NULL);
    printf("done\n");
    return 0;
}
