/* kvd_pool.c: Thread Pool로 연결을 나눠 처리하는 Key-Value 서버 (kvd.c와 같은 명령)
 * Worker 하나가 연결 하나를 끝날 때까지 맡고, 표는 Mutex 하나로 보호한다
 * usage: ./kvd_pool [-c cost] [port] [workers]   (기본 cost 0, 9000, 4) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <pthread.h>
#include <arpa/inet.h>
#include <sys/socket.h>

#define NBUCKET 1024
#define LINE 1024
#define QSIZE 1024

static long cost;
#include "work.h"

struct entry { char *key, *val; struct entry *next; };
static struct entry *table[NBUCKET];
static pthread_mutex_t table_mu = PTHREAD_MUTEX_INITIALIZER;

static int queue[QSIZE], head, tail, count;
static pthread_mutex_t qmu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t not_empty = PTHREAD_COND_INITIALIZER;

static unsigned hash(const char *s)
{
    unsigned h = 5381;
    while (*s) h = h * 33 + (unsigned char)*s++;
    return h % NBUCKET;
}

static struct entry **find(const char *key)
{
    struct entry **pp = &table[hash(key)];
    while (*pp && strcmp((*pp)->key, key) != 0)
        pp = &(*pp)->next;
    return pp;
}

static void execute(char *line, char *out, size_t outsz)
{
    char *save, *cmd = strtok_r(line, " ", &save), *key = strtok_r(NULL, " ", &save);
    char *val = strtok_r(NULL, "", &save);
    if (!cmd) { out[0] = '\0'; return; }
    burn(cost);                                     /* 계산은 Lock 밖에서 */
    pthread_mutex_lock(&table_mu);
    if (!strcasecmp(cmd, "PING") && !key) {
        snprintf(out, outsz, "PONG\n");
    } else if (!strcasecmp(cmd, "SET") && key && val && val[strspn(val, " ")]) {
        struct entry **pp = find(key);
        char *copy = strdup(val);
        if (!copy) goto failure;
        if (*pp) free((*pp)->val);
        else {
            struct entry *item = calloc(1, sizeof(*item));
            if (!item || !(item->key = strdup(key))) {
                free(item); free(copy); goto failure;
            }
            *pp = item;
        }
        (*pp)->val = copy;
        snprintf(out, outsz, "OK\n");
    } else if (!strcasecmp(cmd, "GET") && key && !val) {
        struct entry *e = *find(key);
        if (e) snprintf(out, outsz, "VALUE %s\n", e->val);
        else snprintf(out, outsz, "NOT_FOUND\n");
    } else if (!strcasecmp(cmd, "DEL") && key && !val) {
        struct entry **pp = find(key), *e = *pp;
        if (e) { *pp = e->next; free(e->key); free(e->val); free(e); snprintf(out, outsz, "DELETED\n"); }
        else snprintf(out, outsz, "NOT_FOUND\n");
    } else {
        snprintf(out, outsz, "ERROR usage: SET k v | GET k | DEL k | PING\n");
    }
    pthread_mutex_unlock(&table_mu);
    return;
failure:
    pthread_mutex_unlock(&table_mu);
    snprintf(out, outsz, "ERROR memory\n");
}

static void serve(int fd)                           /* 연결이 끝날 때까지 한 줄씩 처리 */
{
    char buf[LINE], out[LINE + 16];
    int len = 0;
    for (;;) {
        ssize_t n = read(fd, buf + len, LINE - 1 - len);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0 || memchr(buf + len, 0, n)) break;
        len += n;
        char *start = buf, *nl;
        while ((nl = memchr(start, '\n', buf + len - start))) {
            *nl = '\0';
            if (nl > start && nl[-1] == '\r') nl[-1] = '\0';
            execute(start, out, sizeof(out));
            if (out[0] && write_all(fd, out, strlen(out)) < 0) { close(fd); return; }
            start = nl + 1;
        }
        len -= start - buf;
        memmove(buf, start, len);
        if (len == LINE - 1) break;
    }
    close(fd);
}

static void *worker(void *arg)
{
    (void)arg;
    for (;;) {
        pthread_mutex_lock(&qmu);
        while (count == 0)
            pthread_cond_wait(&not_empty, &qmu);
        int fd = queue[head];
        head = (head + 1) % QSIZE;
        count--;
        pthread_mutex_unlock(&qmu);
        serve(fd);
    }
    return NULL;
}

int main(int argc, char *argv[])
{
    int ai = 1;
    if (argc > 2 && !strcmp(argv[1], "-c")) { cost = number(argv[2], 0, 100000); ai = 3; }
    if (argc > ai + 2) return 2;
    int port = argc > ai ? number(argv[ai], 1, 65535) : 9000;
    int nworkers = argc > ai + 1 ? number(argv[ai + 1], 1, 16) : 4;
    int lfd = listen_on(port);
    for (int i = 0; i < nworkers; i++) {
        pthread_t t;
        if (pthread_create(&t, NULL, worker, NULL) != 0) return 1;
    }
    printf("kvd (pool) pid %d on port %d, cost %ld, %d workers\n", getpid(), port, cost, nworkers);
    fflush(stdout);
    for (;;) {
        int cfd = accept(lfd, NULL, NULL);
        if (cfd < 0 && errno == EINTR) continue;
        if (cfd < 0) { perror("accept"); return 1; }
        pthread_mutex_lock(&qmu);
        if (count == QSIZE) { pthread_mutex_unlock(&qmu); close(cfd); continue; }
        queue[tail] = cfd;
        tail = (tail + 1) % QSIZE;
        count++;
        pthread_cond_signal(&not_empty);
        pthread_mutex_unlock(&qmu);
    }
}
