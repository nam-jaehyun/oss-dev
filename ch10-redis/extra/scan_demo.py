"""scan_demo.py: Key 20만 개에서 KEYS 한 번과 SCAN 여러 번의 시간 비교
usage: python extra/scan_demo.py"""
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))   # db.env 위치
import time
from rconn import redis_connect

r = redis_connect(db=2)
if r.dbsize():
    sys.exit("expected empty practice DB 2")
pipe = r.pipeline(transaction=False)
for i in range(200000):
    pipe.set(f"s:{i}", 1)
    if (i + 1) % 1000 == 0:
        pipe.execute()
t = time.perf_counter()
n = len(r.keys("s:*"))                       # 한 명령이 전부 훑는다
print(f"KEYS : {n} keys, 1 call, {(time.perf_counter() - t) * 1000:.0f} ms")
cursor, calls, total, worst = 0, 0, 0, 0.0
while True:
    t = time.perf_counter()
    cursor, keys = r.scan(cursor, match="s:*", count=1000)   # 조금씩 나눠 훑는다
    worst = max(worst, time.perf_counter() - t)
    calls += 1
    total += len(keys)
    if cursor == 0:
        break
print(f"SCAN : {total} keys, {calls} calls, longest call {worst * 1000:.1f} ms")
for i in range(0, 200000, 10000):
    r.delete(*[f"s:{j}" for j in range(i, i + 10000)])
