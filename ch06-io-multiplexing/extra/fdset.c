/* 예시 번호가 fd_set 범위 안에 있는지 확인한다. */
#include <stdio.h>
#include <sys/select.h>

int main(void)
{
    int ids[] = {1023, 1024, 1102};
    printf("FD_SETSIZE %d\n", FD_SETSIZE);
    for (int i = 0; i < 3; ++i)
        printf("fd %d: %s\n", ids[i],
               ids[i] >= 0 && ids[i] < FD_SETSIZE ? "in range" : "out of range");
    return 0;
}
