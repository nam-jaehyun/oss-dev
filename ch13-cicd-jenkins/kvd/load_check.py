"""load_check.py: kvd를 띄우고 요청 N개를 보내, p99 지연 시간이 기준을 넘으면 실패(exit 1)

usage: python load_check.py --requests 1000 --max-p99-ms 20
"""
import argparse
import http.client
import json
import math
import sys
import threading
import time

from werkzeug.serving import WSGIRequestHandler, make_server
from kvd.app import app

p = argparse.ArgumentParser()
p.add_argument("--requests", type=int, default=1000)
p.add_argument("--max-p99-ms", type=float, default=20.0)
args = p.parse_args()
if not 1 <= args.requests <= 10000:
    p.error("requests must be 1..10000")
if not math.isfinite(args.max_p99_ms) or args.max_p99_ms <= 0:
    p.error("limit must be positive and finite")

class QuietHandler(WSGIRequestHandler):
    def log_request(self, *args):                            # 요청마다 찍는 로그를 끈다
        pass


server = make_server("127.0.0.1", 0, app, threaded=True,     # 빈 포트에 띄운다
                     request_handler=QuietHandler)
thread = threading.Thread(target=server.serve_forever, daemon=True)
thread.start()
conn = http.client.HTTPConnection("127.0.0.1", server.server_port, timeout=5)
lat = []
try:
    for i in range(args.requests):
        key = f"k{(i // 2) % 100}"
        value = i - i % 2
        t0 = time.perf_counter()
        if i % 2 == 0:
            conn.request("PUT", f"/keys/{key}", json.dumps({"value": value}),
                         {"Content-Type": "application/json"})
            expected = 201 if i < 200 else 200
        else:
            conn.request("GET", f"/keys/{key}")
            expected = 200
        response = conn.getresponse()
        payload = response.read()
        elapsed = (time.perf_counter() - t0) * 1000
        if response.status != expected or json.loads(payload) != {"key": key, "value": value}:
            sys.exit(f"unexpected response at request {i + 1}")
        lat.append(elapsed)
finally:
    conn.close()
    server.shutdown()
    thread.join()
    server.server_close()

lat.sort()
# 0-based floor(N*p) 표본 선택: 12강 kvload와 같은 계산 관례.
p50, p99 = lat[len(lat) // 2], lat[len(lat) * 99 // 100]
print(f"{args.requests} requests: p50 {p50:.2f} ms, p99 {p99:.2f} ms (limit {args.max_p99_ms} ms)")
sys.exit(0 if p99 <= args.max_p99_ms else 1)
