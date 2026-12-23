/* argbug.c: Thread에 반복 변수의 주소를 넘기면 생기는 버그
 * usage: ./argbug addr|value */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>

static void *by_addr(void *arg)
{
    usleep(10000);              /* 그동안 main이 i를 바꾼다 */
    printf("addr : got %d\n", *(int *)arg);
    return NULL;
}

static void *by_value(void *arg)
{
    usleep(10000);
    printf("value: got %d\n", (int)(long)arg);
    return NULL;
}

int main(int argc, char *argv[])
{
    int value = argc > 1 && strcmp(argv[1], "value") == 0;
    pthread_t t[4];
    int i;
    for (i = 0; i < 4; i++) {
        if (value)
            pthread_create(&t[i], NULL, by_value, (void *)(long)i);
        else
            pthread_create(&t[i], NULL, by_addr, &i);   /* 같은 i의 주소 */
    }
    for (int k = 0; k < 4; k++)
        pthread_join(t[k], NULL);
    return 0;
}
