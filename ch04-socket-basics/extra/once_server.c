/* once_server.c: 연결 하나를 받아 한 번 읽고 "bye"를 보낸 뒤 먼저 닫고 끝난다
 * usage: ./once_server port [reuse]   reuse를 주면 SO_REUSEADDR을 켠다 */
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
    signal(SIGPIPE, SIG_IGN);
    int port = argc > 1 ? parse_port(argv[1]) : 9220;
    if (port < 1) { fprintf(stderr, "invalid port\n"); return 2; }
    int lfd = socket(AF_INET, SOCK_STREAM, 0);
    if (lfd < 0) { perror("socket"); return 1; }
    if (argc > 2 && strcmp(argv[2], "reuse") == 0) {
        int on = 1;
        if (setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on)) < 0) { perror("setsockopt"); return 1; }
    }
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(port);
    if (bind(lfd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind"); return 1;
    }
    if (listen(lfd, 8) < 0) { perror("listen"); return 1; }
    int cfd = accept(lfd, NULL, NULL);
    if (cfd < 0) { perror("accept"); return 1; }
    char buf[64];
    if (read(cfd, buf, sizeof(buf)) <= 0) return 1;
    if (write(cfd, "bye\n", 4) != 4) return 1;
    close(cfd);                     /* 서버가 먼저 닫는다 */
    close(lfd);
    printf("closed first\n");
    return 0;
}
