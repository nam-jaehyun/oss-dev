/* listen_only.c: listen만 하고 accept하지 않는 서버 (backlog 2)
 * usage: ./listen_only port */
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
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int port = argc > 1 ? parse_port(argv[1]) : 9400;
    if (port < 1) { fprintf(stderr, "invalid port\n"); return 2; }
    addr.sin_port = htons(port);
    if (bind(lfd, (struct sockaddr *)&addr, sizeof(addr)) < 0) { perror("bind"); return 1; }
    if (listen(lfd, 2) < 0) { perror("listen"); return 1; }
    printf("listening, never accept\n");
    fflush(stdout);
    pause();
    return 0;
}
