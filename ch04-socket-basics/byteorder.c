/* byteorder.c: 같은 정수가 메모리에 놓이는 순서와 htons/htonl 결과 */
#include <stdio.h>
#include <stdint.h>
#include <arpa/inet.h>

static void dump(const char *name, const void *p, int n)
{
    const unsigned char *b = p;
    printf("%-14s", name);
    for (int i = 0; i < n; i++)
        printf(" %02x", b[i]);
    printf("\n");
}

int main(void)
{
    uint16_t port = 9000;              /* 0x2328 */
    uint32_t ip = 0xC0000201;          /* 192.0.2.1 */
    uint16_t nport = htons(port);
    uint32_t nip = htonl(ip);
    dump("port (host)", &port, 2);
    dump("port (htons)", &nport, 2);
    dump("ip (host)", &ip, 4);
    dump("ip (htonl)", &nip, 4);
    printf("ntohs back    %u\n", ntohs(nport));
    return 0;
}
