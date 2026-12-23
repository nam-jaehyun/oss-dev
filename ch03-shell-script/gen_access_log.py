#!/usr/bin/env python3
"""가상 웹 서버 접속 로그(access.log) 생성기. 같은 파이썬 환경에서 재현할 수 있도록 시드를 고정한다.
IP는 문서용 대역(RFC 5737), 형식은 Combined Log Format.
usage: python3 gen_access_log.py"""
import random

R = random.Random(2026)
IPS = [f'192.0.2.{n}' for n in (11, 23, 35, 47, 58)] + \
      [f'198.51.100.{n}' for n in (4, 17, 29, 66, 88)] + \
      [f'203.0.113.{n}' for n in (5, 9, 42, 77, 120)]
WEIGHTS = [8, 6, 5, 4, 3, 7, 5, 4, 3, 2, 6, 4, 14, 3, 2]   # 203.0.113.42가 가장 많다
PAGES = [('GET', '/', 200, 2048), ('GET', '/static/app.js', 200, 18432), ('GET', '/static/style.css', 200, 5120),
         ('GET', '/api/products', 200, 3500), ('GET', '/api/products/17', 200, 820), ('POST', '/api/login', 200, 310),
         ('POST', '/api/orders', 201, 450), ('GET', '/api/orders/1024', 200, 640)]
AGENTS = ['Mozilla/5.0 (X11; Linux x86_64)', 'Mozilla/5.0 (Windows NT 10.0; Win64; x64)', 'curl/8.5.0']
MON = 'Dec'


def line(sec, ip, m, url, st, size, ua):
    h, mi, s = sec // 3600, sec // 60 % 60, sec % 60
    return f'{ip} - - [12/{MON}/2026:{h:02d}:{mi:02d}:{s:02d} +0900] "{m} {url} HTTP/1.1" {st} {size} "-" "{ua}"'


rows = []
for _ in range(1800):                       # 평상시 요청
    sec = R.randrange(0, 86400)
    ip = R.choices(IPS, WEIGHTS)[0]
    m, url, st, size = R.choice(PAGES)
    if ip == '203.0.113.42' and R.random() < 0.6:     # 없는 주소를 훑는 클라이언트
        m, url, st, size = 'GET', R.choice(['/admin', '/wp-login.php', '/.env', '/backup.zip']), 404, 162
    elif R.random() < 0.02:
        st, size = 404, 162
    rows.append((sec, line(sec, ip, m, url, st, size + R.randrange(0, 64) if st == 200 else size, R.choice(AGENTS))))
for _ in range(200):                        # 23:00~23:29 주문 API 장애
    sec = 23 * 3600 + R.randrange(0, 1800)
    ip = R.choices(IPS, WEIGHTS)[0]
    ok = R.random() < 0.4
    rows.append((sec, line(sec, ip, 'POST', '/api/orders', 201 if ok else 500, 450 if ok else 87, R.choice(AGENTS[:2]))))
rows.sort()
print('\n'.join(r for _, r in rows))
