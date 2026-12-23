/* slow_server.c: 연결을 받고 1초 기다린 뒤 read를 반복해 받은 크기를 출력한다 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>

#include <errno.h>
#include <signal.h>

static int parse_port(const char *text)
{
    if (!text || !*text || strspn(text, "0123456789") != strlen(text))
        return -1;
    long value = strtol(text, NULL, 10);
    return value >= 1 && value <= 65535 ? (int)value : -1;
}

int main(int argc, char *argv[])
{
    int lfd = socket(AF_INET, SOCK_STREAM, 0);
    if (lfd < 0) { perror("socket"); return 1; }
    int on = 1;
    if (setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on)) < 0) { perror("setsockopt"); return 1; }
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int port = argc > 1 ? parse_port(argv[1]) : 9300;
    if (port < 1) { fprintf(stderr, "invalid port\n"); return 2; }
    addr.sin_port = htons(port);
    if (bind(lfd, (struct sockaddr *)&addr, sizeof(addr)) < 0) { perror("bind"); return 1; }
    if (listen(lfd, 8) < 0) { perror("listen"); return 1; }
    int cfd = accept(lfd, NULL, NULL);
    if (cfd < 0) { perror("accept"); return 1; }
    sleep(1);                       /* 여러 번 쓴 데이터가 모일 수 있다 */
    char buf[64];
    ssize_t n;
    while ((n = read(cfd, buf, sizeof(buf))) > 0)
        printf("read %zd bytes: %.*s\n", n, (int)n, buf);
    if (n < 0) { perror("read"); return 1; }
    printf("read returned %zd (EOF)\n", n);
    close(cfd);
    return 0;
}
