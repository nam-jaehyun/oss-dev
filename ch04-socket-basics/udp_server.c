/* udp_server.c: 받은 Datagram을 보낸 쪽으로 돌려주는 UDP Echo 서버
 * usage: ./udp_server [port]   (기본 9001) */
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
    int port = argc > 1 ? parse_port(argv[1]) : 9001;
    if (port < 1) { fprintf(stderr, "invalid port\n"); return 2; }
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) { perror("socket"); return 1; }
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(port);
    if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind"); return 1;
    }
    printf("udp on port %d\n", port);
    fflush(stdout);
    for (;;) {                       /* listen, accept 없음 */
        char buf[1024];
        struct sockaddr_in cli;
        socklen_t len = sizeof(cli);
        ssize_t n = recvfrom(fd, buf, sizeof(buf), 0,
                             (struct sockaddr *)&cli, &len);
        if (n < 0) { if (errno == EINTR) continue; perror("recvfrom"); return 1; }
        printf("from %s:%d %zd bytes\n", inet_ntoa(cli.sin_addr), ntohs(cli.sin_port), n);
        fflush(stdout);
        if (sendto(fd, buf, n, 0, (struct sockaddr *)&cli, len) < 0) perror("sendto");
    }
}
