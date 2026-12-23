/* echo_server.c: 한 번에 클라이언트 하나를 받는 TCP Echo 서버
 * usage: ./echo_server [port]   (기본 9000) */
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
    int port = argc > 1 ? parse_port(argv[1]) : 9000;
    if (port < 1) { fprintf(stderr, "invalid port\n"); return 2; }
    int lfd = socket(AF_INET, SOCK_STREAM, 0);          /* 1 socket */
    if (lfd < 0) { perror("socket"); return 1; }
    int on = 1;
    if (setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on)) < 0) { perror("setsockopt"); return 1; }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(port);
    if (bind(lfd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {   /* 2 bind */
        perror("bind"); return 1;
    }
    if (listen(lfd, 8) < 0) { perror("listen"); return 1; }        /* 3 listen */
    printf("listening on port %d\n", port);
    fflush(stdout);

    for (;;) {
        struct sockaddr_in cli;
        socklen_t len = sizeof(cli);
        int cfd = accept(lfd, (struct sockaddr *)&cli, &len);      /* 4 accept */
        if (cfd < 0) { perror("accept"); continue; }
        printf("connected: %s:%d\n", inet_ntoa(cli.sin_addr), ntohs(cli.sin_port));
        fflush(stdout);

        char buf[BUF];
        ssize_t n;
        while ((n = read(cfd, buf, sizeof(buf))) > 0)              /* 5 read */
            if (write_all(cfd, buf, n) < 0)                            /*   write */
                { perror("write"); break; }
        if (n < 0) perror("read");
        printf("closed: %s:%d\n", inet_ntoa(cli.sin_addr), ntohs(cli.sin_port));
        fflush(stdout);
        close(cfd);                                                /* 6 close */
    }
}
