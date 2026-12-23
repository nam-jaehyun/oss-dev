/* burst_client.c: write를 세 번 따로 호출해 "ab" "cd" "ef"를 보낸다 */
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
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) { perror("socket"); return 1; }
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    int port = argc > 1 ? parse_port(argv[1]) : 9300;
    if (port < 1) { fprintf(stderr, "invalid port\n"); return 2; }
    addr.sin_port = htons(port);
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("connect"); return 1;
    }
    if (write(fd, "ab", 2) != 2) return 1;
    if (write(fd, "cd", 2) != 2) return 1;
    if (write(fd, "ef", 2) != 2) return 1;
    printf("write 3 times, 6 bytes\n");
    close(fd);
    return 0;
}
