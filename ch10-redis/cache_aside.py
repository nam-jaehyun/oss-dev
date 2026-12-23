"""cache_aside.py: MySQL kv 테이블 앞에 Redis Cache를 둔다 (Cache-Aside)
usage: python cache_aside.py seed N | get KEY | set KEY VALUE | bench N"""
import sys, time, random
from common import mysql_connect
from rconn import redis_connect

TTL = 60                                    # Cache 만료 시간(초)
db, r = mysql_connect(), redis_connect()

def db_get(key):
    with db.cursor() as cur:
        cur.execute("SELECT v FROM kv WHERE k = %s", (key,))
        row = cur.fetchone()
    db.commit()                             # 다음 SELECT가 최신 값을 보도록 읽기 Transaction 종료
    return row[0] if row else None

def get(key):
    value = r.get(f"cache:{key}")           # 1. Cache 먼저
    if value is not None:
        return value, "hit"
    value = db_get(key)                     # 2. 없으면 DB
    if value is not None:
        r.set(f"cache:{key}", value, ex=TTL)  # 3. Cache에 채우기
    return value, "miss"

def set_(key, value):
    with db.cursor() as cur:
        cur.execute("INSERT INTO kv (k, v) VALUES (%s, %s) "
                    "AS incoming ON DUPLICATE KEY UPDATE v = incoming.v", (key, value))
    db.commit()                             # DB를 먼저 바꾸고
    r.delete(f"cache:{key}")                # Cache는 지운다 (다음 get이 다시 채움)

def bench(n):
    keys = [f"item:{i % 1000}" for i in range(n)]
    random.Random(7).shuffle(keys)
    t = time.perf_counter()
    for k in keys:
        db_get(k)
    t_db = time.perf_counter() - t
    for k in keys:                          # 한 번씩 읽어 Cache를 채운다
        get(k)
    t = time.perf_counter()
    hits = sum(get(k)[1] == "hit" for k in keys)
    t_cache = time.perf_counter() - t
    print(f"DB only : {n} reads {t_db * 1000:.0f} ms ({t_db / n * 1e6:.0f} us/read)")
    print(f"cached  : {n} reads {t_cache * 1000:.0f} ms ({t_cache / n * 1e6:.0f} us/read), hit {hits}/{n}")

if __name__ == "__main__":
    if len(sys.argv) < 2 or len(sys.argv) - 2 != {"seed": 1, "bench": 1, "set": 2, "get": 1}.get(sys.argv[1]):
        sys.exit(__doc__)
    cmd = sys.argv[1]
    if cmd in ("seed", "bench"):
        raw = sys.argv[2]
        if not (raw.isascii() and raw.isdigit() and len(raw) <= 5 and 1 <= int(raw) <= 10000):
            sys.exit("N must be 1..10000")
    if cmd in ("set", "get") and not 1 <= len(sys.argv[2]) <= 255:
        sys.exit("invalid key length")
    if cmd == "seed":
        with db.cursor() as cur:
            cur.executemany("INSERT INTO kv (k, v) VALUES (%s, %s) AS incoming ON DUPLICATE KEY UPDATE v = incoming.v",
                            [(f"item:{i}", f"value-{i}") for i in range(int(sys.argv[2]))])
        db.commit()
        r.delete(*(f"cache:item:{i}" for i in range(int(sys.argv[2]))))
        print("seeded", sys.argv[2])
    elif cmd == "get":
        print(*get(sys.argv[2]))
    elif cmd == "set":
        set_(sys.argv[2], sys.argv[3])
        print("ok")
    elif cmd == "bench":
        bench(int(sys.argv[2]))
