/* kvload.c: 클라이언트 C개가 동시에 요청 R개씩 보내고 처리량과 지연 시간을 잰다
 * 요청은 SET과 GET을 번갈아 보낸다 (Key는 클라이언트마다 1000개 중 하나)
 * usage: ./kvload port clients requests */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <time.h>
#include <arpa/inet.h>
#include <sys/socket.h>

#include <sys/time.h>
#include "work.h"
static int port, nreq;
static double *lat;                      /* 요청마다 걸린 시간(us) */

static double now_us(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e6 + t.tv_nsec / 1e3;
}

static void *client(void *arg)
{
    long id = (long)arg;
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(port) };
    inet_pton(AF_INET, "127.0.0.1", &a.sin_addr);
    struct timeval limit = { .tv_sec = 10 };
    if (fd < 0 || setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &limit, sizeof(limit)) ||
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &limit, sizeof(limit))) exit(1);
    if (connect(fd, (struct sockaddr *)&a, sizeof(a)) < 0) { perror("connect"); exit(1); }
    char req[64], buf[256];
    unsigned seed = (unsigned)id + 1;
    for (int i = 0; i < nreq; i++) {
        int k = rand_r(&seed) % 1000;
        int n = (i % 2 == 0) ? snprintf(req, sizeof(req), "SET c%ld:%d v%d\n", id, k, i)
                             : snprintf(req, sizeof(req), "GET c%ld:%d\n", id, k);
        double t0 = now_us();
        if (write_all(fd, req, n) < 0) { perror("write"); exit(1); }
        size_t len = 0;
        while (len < sizeof(buf) - 1) {
            ssize_t got = read(fd, buf + len, sizeof(buf) - 1 - len);
            if (got < 0 && errno == EINTR) continue;
            if (got <= 0) { fprintf(stderr, "incomplete response\n"); exit(1); }
            len += (size_t)got;
            if (buf[len - 1] == '\n') break;
        }
        buf[len] = '\0';
        if (!len || buf[len - 1] != '\n' ||
            (i % 2 == 0 ? strcmp(buf, "OK\n") != 0 :
             (strcmp(buf, "NOT_FOUND\n") != 0 && strncmp(buf, "VALUE ", 6) != 0))) {
            fprintf(stderr, "invalid response\n"); exit(1);
        }
        lat[id * nreq + i] = now_us() - t0;
    }
    close(fd);
    return NULL;
}

static int cmp(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

int main(int argc, char *argv[])
{
    if (argc < 4) { fprintf(stderr, "usage: %s port clients requests\n", argv[0]); return 1; }
    if (argc != 4) return 1;
    port = number(argv[1], 9100, 9101);
    int nc = number(argv[2], 1, 8);
    nreq = number(argv[3], 1, 60000);
    signal(SIGPIPE, SIG_IGN);
    lat = malloc(sizeof(double) * nc * nreq);
    if (!lat) return 1;
    pthread_t t[nc];
    double t0 = now_us();
    for (long i = 0; i < nc; i++) if (pthread_create(&t[i], NULL, client, (void *)i)) exit(1);
    for (int i = 0; i < nc; i++) if (pthread_join(t[i], NULL)) exit(1);
    double sec = (now_us() - t0) / 1e6;
    long total = (long)nc * nreq;
    if (sec <= 0) return 1;
    qsort(lat, total, sizeof(double), cmp);
    /* 0-based floor(N*p) 표본 선택법. 이 실습의 기존 측정 예시와 동일한 방식. */
    printf("%d clients x %d req: %.2f s, %.0f req/s, p50 %.0f us, p99 %.0f us, max %.0f us\n",
           nc, nreq, sec, total / sec, lat[total / 2], lat[total * 99 / 100], lat[total - 1]);
    free(lat);
    return 0;
}
