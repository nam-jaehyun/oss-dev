/* echo_client.c: 표준 입력의 줄을 서버에 보내고 돌아온 응답을 출력
 * usage: ./echo_client host port */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>

#define BUF 1024

#include <errno.h>
#include <signal.h>

static int parse_port(const char *text)
{
    if (!text || !*text || strspn(text, "0123456789") != strlen(text))
        return -1;
    long value = strtol(text, NULL, 10);
    return value >= 1 && value <= 65535 ? (int)value : -1;
}

static int write_all(int fd, const char *buf, size_t size)
{
    while (size > 0) {
        ssize_t sent = write(fd, buf, size);
        if (sent < 0 && errno == EINTR) continue;
        if (sent <= 0) return -1;
        buf += sent;
        size -= (size_t)sent;
    }
    return 0;
}

int main(int argc, char *argv[])
{
    signal(SIGPIPE, SIG_IGN);
    if (argc != 3) {
        fprintf(stderr, "usage: %s host port\n", argv[0]);
        return 2;
    }
    int port = parse_port(argv[2]);
    if (port < 1) { fprintf(stderr, "invalid port\n"); return 2; }
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) { perror("socket"); return 1; }
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    if (strcmp(argv[1], "127.0.0.1") != 0) {
        fprintf(stderr, "bad address: %s\n", argv[1]); return 2;
    }
    if (inet_pton(AF_INET, argv[1], &addr.sin_addr) != 1) {
        fprintf(stderr, "bad address: %s\n", argv[1]);
        return 2;
    }
    if (connect(fd, (struct sockaddr *)&addr,
                sizeof(addr)) < 0) {
        perror("connect"); return 1;
    }
    char line[BUF], buf[BUF];
    while (fgets(line, sizeof(line), stdin)) {
        size_t want = strlen(line), got = 0;
        if (write_all(fd, line, want) < 0) { perror("write"); return 1; }
        while (got < want) {
            ssize_t n = read(fd, buf + got, want - got);
            if (n < 0 && errno == EINTR) continue;
            if (n < 0) { perror("read"); return 1; }
            if (n == 0) { fprintf(stderr, "incomplete echo\n"); return 1; }
            got += (size_t)n;
        }
        buf[got] = '\0';
        printf("echo: %s", buf);
    }
    close(fd);
    return ferror(stdin) ? 1 : 0;
}
