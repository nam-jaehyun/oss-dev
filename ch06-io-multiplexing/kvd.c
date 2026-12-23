/* kvd.c: epoll로 Thread 하나가 여러 클라이언트를 처리하는 Key-Value 서버
 * 명령(한 줄): SET key value | GET key | DEL key | PING
 * usage: ./kvd [-e] [port]   (-e: Edge Triggered, 기본 Level Triggered, port 9000) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/epoll.h>
#include "common.h"

#define MAXFD 4096
#define NBUCKET 1024
#define LINE 1024

struct entry { char *key, *val; struct entry *next; };
static struct entry *table[NBUCKET];   /* 체이닝 Hash Table */

struct conn {
    char buf[LINE], out[16384];
    int len, eof, failed;
    size_t pending;
    uint32_t mask;
};
static int ep;
static struct conn *conns[MAXFD];       /* fd마다 덜 받은 줄을 모아 둔다 */
static int edge;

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

static void reply(int fd, const char *msg)
{
    struct conn *c = conns[fd];
    size_t n = strlen(msg);
    if (n > sizeof(c->out) - c->pending) { c->failed = 1; return; }
    memcpy(c->out + c->pending, msg, n);
    c->pending += n;
}

static int flush_output(int fd)
{
    struct conn *c = conns[fd];
    while (c->pending) {
        ssize_t n = write(fd, c->out, c->pending);
        if (n < 0 && errno == EINTR) continue;
        if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) break;
        if (n <= 0) return -1;
        c->pending -= n;
        memmove(c->out, c->out + n, c->pending);
    }
    return 0;
}

static void execute(int fd, char *line)    /* 완성된 한 줄을 처리 */
{
    char *cmd = strtok(line, " "), *key = strtok(NULL, " "), *val = strtok(NULL, "");
    char out[LINE + 16];
    if (!cmd) return;
    if (!strcasecmp(cmd, "PING") && !key) {
        reply(fd, "PONG\n");
    } else if (!strcasecmp(cmd, "SET") && key && val && val[strspn(val, " ")]) {
        struct entry **pp = find(key);
        char *copy = strdup(val);
        if (!copy) { reply(fd, "ERROR memory\n"); return; }
        if (*pp) {
            free((*pp)->val);
        } else {
            struct entry *item = calloc(1, sizeof(*item));
            if (!item || !(item->key = strdup(key))) {
                free(item); free(copy); reply(fd, "ERROR memory\n"); return;
            }
            *pp = item;
        }
        (*pp)->val = copy;
        reply(fd, "OK\n");
    } else if (!strcasecmp(cmd, "GET") && key && !val) {
        struct entry *e = *find(key);
        if (e) { snprintf(out, sizeof(out), "VALUE %s\n", e->val); reply(fd, out); }
        else reply(fd, "NOT_FOUND\n");
    } else if (!strcasecmp(cmd, "DEL") && key && !val) {
        struct entry **pp = find(key), *e = *pp;
        if (e) {
            *pp = e->next;
            free(e->key); free(e->val); free(e);
            reply(fd, "DELETED\n");
        } else reply(fd, "NOT_FOUND\n");
    } else {
        reply(fd, "ERROR usage: SET k v | GET k | DEL k | PING\n");
    }
}

static int on_readable(int fd)     /* 0: 계속, -1: 연결 종료 */
{
    struct conn *c = conns[fd];
    for (;;) {
        ssize_t n = read(fd, c->buf + c->len, LINE - 1 - c->len);
        if (n == 0) { c->eof = 1; return 0; }
        if (n < 0 && errno == EINTR) continue;
        if (n < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) return 0;  /* 다 읽음 */
            return -1;
        }
        if (memchr(c->buf + c->len, 0, n)) return -1;
        c->len += n;
        char *start = c->buf, *nl;
        while ((nl = memchr(start, '\n', c->buf + c->len - start))) {
            *nl = '\0';
            if (nl > start && nl[-1] == '\r') nl[-1] = '\0';
            execute(fd, start);
            if (c->failed) return -1;
            start = nl + 1;
        }
        c->len -= start - c->buf;
        memmove(c->buf, start, c->len);
        if (c->len == LINE - 1) return -1;  /* LF 앞 1,023바이트 */
        if (!edge) return 0;       /* LT: 남은 데이터는 다음 이벤트에서 */
    }                              /* ET: EAGAIN이 날 때까지 계속 읽는다 */
}

static int handle_event(int fd, uint32_t events)
{
    struct conn *c = conns[fd];
    if (events & (EPOLLERR | EPOLLHUP)) return -1;
    if ((events & EPOLLIN) && on_readable(fd) < 0) return -1;
    if (flush_output(fd) < 0 || (c->eof && !c->pending)) return -1;
    struct epoll_event ev = { .events = edge ? EPOLLET : 0, .data.fd = fd };
    if (!c->eof) ev.events |= EPOLLIN;
    if (c->pending) ev.events |= EPOLLOUT;
    if (ev.events != c->mask) {
        if (epoll_ctl(ep, EPOLL_CTL_MOD, fd, &ev) < 0) return -1;
        c->mask = ev.events;
    }
    return 0;
}

static int nonblock(int fd)
{
    int flags = fcntl(fd, F_GETFL);
    return flags < 0 ? -1 : fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

int main(int argc, char *argv[])
{
    int ai = 1;
    if (argc > 1 && !strcmp(argv[1], "-e")) { edge = 1; ai = 2; }
    if (argc > ai + 1) return 2;
    int port = argc > ai ? number(argv[ai], 1, 65535) : 9000;
    int lfd = listen_on(port);
    if (nonblock(lfd) < 0) return 1;
    ep = epoll_create1(0);
    if (ep < 0) return 1;
    struct epoll_event ev = { .events = EPOLLIN, .data.fd = lfd };
    if (epoll_ctl(ep, EPOLL_CTL_ADD, lfd, &ev) < 0) return 1;          /* 2 감시 대상 등록 */
    printf("kvd on port %d (%s triggered)\n", port, edge ? "edge" : "level");
    fflush(stdout);

    int spare = open("/dev/null", O_RDONLY);         /* fd가 바닥날 때 쓸 예비 fd */
    if (spare < 0) return 1;
    struct epoll_event events[64];
    for (;;) {
        int n = epoll_wait(ep, events, 64, -1);      /* 3 준비된 것만 받기 */
        if (n < 0 && errno == EINTR) continue;
        if (n < 0) { perror("epoll_wait"); return 1; }
        for (int i = 0; i < n; i++) {
            int fd = events[i].data.fd;
            if (fd == lfd) {
                int cfd = accept(lfd, NULL, NULL);
                if (cfd < 0 && errno == EMFILE) {    /* fd 한도: 받고 바로 닫는다 */
                    perror("accept");
                    close(spare);
                    int dropped = accept(lfd, NULL, NULL);
                    if (dropped >= 0) close(dropped);
                    spare = open("/dev/null", O_RDONLY);
                    if (spare < 0) return 1;
                    continue;
                }
                if (cfd < 0) {
                    if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR || errno == ECONNABORTED) continue;
                    perror("accept"); return 1;
                }
                if (cfd >= MAXFD) { close(cfd); continue; }
                if (nonblock(cfd) < 0) { close(cfd); continue; }
                conns[cfd] = calloc(1, sizeof(struct conn));
                if (!conns[cfd]) { close(cfd); continue; }
                ev.events = EPOLLIN | (edge ? EPOLLET : 0);
                ev.data.fd = cfd;
                conns[cfd]->mask = ev.events;
                if (epoll_ctl(ep, EPOLL_CTL_ADD, cfd, &ev) < 0) {
                    free(conns[cfd]); conns[cfd] = NULL; close(cfd);
                }
            } else if (handle_event(fd, events[i].events) < 0) {
                epoll_ctl(ep, EPOLL_CTL_DEL, fd, NULL);
                free(conns[fd]); conns[fd] = NULL;
                close(fd);
            }
        }
    }
}
