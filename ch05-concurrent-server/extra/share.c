/* share.c: fork한 자식과 Thread가 전역 변수를 바꿨을 때 부모에게 보이는지 비교한다 */
#include <stdio.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/wait.h>

static int g = 1;

static void *work(void *arg)
{
    int local = 7;
    (void)arg;
    g = 100;
    printf("thread: &local=%p\n", (void *)&local);
    return NULL;
}

int main(void)
{
    int local = 7;
    pid_t pid = fork();
    if (pid == 0) {             /* 자식 Process: 복사본을 바꾼다 */
        g = 50;
        printf("child : g=%d\n", g);
        return 0;
    }
    waitpid(pid, NULL, 0);
    printf("parent: g=%d after fork child\n", g);

    pthread_t t;
    pthread_create(&t, NULL, work, NULL);
    pthread_join(t, NULL);
    printf("parent: g=%d after thread\n", g);
    printf("main  : &local=%p, &g=%p\n", (void *)&local, (void *)&g);
    return 0;
}
