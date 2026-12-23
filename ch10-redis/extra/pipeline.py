"""pipeline.py: SET 10000번을 하나씩 보낼 때와 Pipeline으로 묶어 보낼 때의 시간 비교
usage: python extra/pipeline.py   (ch10 디렉터리에서)"""
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))   # db.env 위치
import time
from rconn import redis_connect

N = 10000
r = redis_connect()
prefix = "p:" + os.urandom(8).hex() + ":"
warm = r.pipeline(transaction=False)
for i in range(N):
    warm.set(f"{prefix}{i}", -1)
warm.execute()
t = time.perf_counter()
for i in range(N):
    r.set(f"{prefix}{i}", i)                       # 명령마다 왕복 한 번
one = time.perf_counter() - t
for i in range(N):
    warm.set(f"{prefix}{i}", -1)
warm.execute()
t = time.perf_counter()
pipe = r.pipeline(transaction=False)
for i in range(N):
    pipe.set(f"{prefix}{i}", i)                    # 모아 두었다가
pipe.execute()                               # 한꺼번에 보내고 응답도 한꺼번에
batch = time.perf_counter() - t
print(f"one by one: {N} SET {one * 1000:.0f} ms")
print(f"pipeline  : {N} SET {batch * 1000:.0f} ms ({one / batch:.1f}x faster)")
r.delete(*[f"{prefix}{i}" for i in range(N)])
