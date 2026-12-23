"""lock_demo.py: SET NX EX로 분산 Lock을 잡고, 자기 Token일 때만 푼다
usage: python lock_demo.py [--nolock]
  Process 4개가 같은 재고(stock)를 100번씩 1 줄인다. 처음 재고는 400.
  단일 Redis 실습 예제로, 장애 조치나 TTL 만료 후 쓰기에 대한 보호는 제공하지 않는다."""
import sys, time, uuid
from multiprocessing import Process
from rconn import redis_connect

RELEASE = """
if redis.call('GET', KEYS[1]) == ARGV[1] then
    return redis.call('DEL', KEYS[1])
end
return 0
"""

def acquire(r, name, ttl=5):
    token = str(uuid.uuid4())
    deadline = time.monotonic() + 10
    while not r.set(name, token, nx=True, ex=ttl):  # 없을 때만, 5초 뒤 자동 만료
        if time.monotonic() >= deadline:
            raise TimeoutError("lock wait exceeded")
        time.sleep(0.001)
    return token

def worker(use_lock):
    r = redis_connect()
    release = r.register_script(RELEASE)
    for _ in range(100):
        token = acquire(r, "lock:stock") if use_lock else None
        try:
            stock = int(r.get("stock"))
            r.set("stock", stock - 1)  # 잠금 유효 시간 안에 끝나는 경우를 비교한다.
        finally:
            if use_lock and not release(keys=["lock:stock"], args=[token]):
                raise RuntimeError("lock expired during update")

if __name__ == "__main__":
    if sys.argv[1:] not in ([], ["--nolock"]):
        sys.exit(__doc__)
    use_lock = "--nolock" not in sys.argv
    r = redis_connect()
    r.set("stock", 400)
    ps = [Process(target=worker, args=(use_lock,)) for _ in range(4)]
    t = time.perf_counter()
    for p in ps: p.start()
    for p in ps: p.join()
    if any(p.exitcode != 0 for p in ps):
        sys.exit("worker failed; result unavailable")
    print(f"lock={use_lock} stock={r.get('stock')} (expected 0) {time.perf_counter() - t:.2f}s")
