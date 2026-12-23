/* udp_client.c: 메시지 하나를 Datagram으로 보내고 1초 동안 응답을 기다림
 * usage: ./udp_client host port message */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/time.h>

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
    if (argc != 4) {
        fprintf(stderr, "usage: %s host port message\n", argv[0]);
        return 2;
    }
    int port = parse_port(argv[2]);
    if (port < 1) { fprintf(stderr, "invalid port\n"); return 2; }
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) { perror("socket"); return 1; }
    struct timeval tv = {1, 0};
    if (setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv)) < 0) { perror("setsockopt"); return 1; }
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    if (strcmp(argv[1], "127.0.0.1") != 0) {
        fprintf(stderr, "bad address: %s\n", argv[1]); return 2;
    }
    if (inet_pton(AF_INET, argv[1], &addr.sin_addr) != 1) {
        fprintf(stderr, "bad address: %s\n", argv[1]); return 2;
    }

    if (strlen(argv[3]) > 1023) { fprintf(stderr, "message too long\n"); return 2; }
    if (sendto(fd, argv[3], strlen(argv[3]), 0, (struct sockaddr *)&addr, sizeof(addr)) < 0) { perror("sendto"); return 1; }
    char buf[1024];
    struct sockaddr_in src;
    socklen_t len = sizeof(src);
    ssize_t n = recvfrom(fd, buf, sizeof(buf) - 1, 0, (struct sockaddr *)&src, &len);
    if (n >= 0 && (src.sin_addr.s_addr != addr.sin_addr.s_addr || src.sin_port != addr.sin_port)) {
        fprintf(stderr, "unexpected sender\n"); return 1;
    }
    if (n < 0) { perror("recvfrom"); return 1; }
    buf[n] = '\0';
    printf("reply: %s\n", buf);
    close(fd);
    return 0;
}
