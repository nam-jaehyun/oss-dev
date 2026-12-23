"""types_demo.py: Redis의 다섯 가지 자료구조를 redis-py로 써 본다"""
from rconn import redis_connect

r = redis_connect(db=1)
if r.dbsize():
    raise SystemExit("expected empty practice DB 1")

# String: 값 하나, 숫자면 INCR로 원자적 증가
r.set("user:1", "kim")
r.set("page:views", 0)
for _ in range(3):
    r.incr("page:views")
print("String :", r.get("user:1"), r.get("page:views"))

# Hash: Key 하나 안에 필드 여러 개
r.hset("profile:1", mapping={"name": "kim", "city": "seoul", "points": 7000})
r.hincrby("profile:1", "points", 500)
print("Hash   :", r.hgetall("profile:1"))

# List: 양쪽 끝에서 넣고 빼기 (Queue)
r.rpush("jobs", "job-1", "job-2", "job-3")
print("List   :", r.lpop("jobs"), r.lrange("jobs", 0, -1))

# Set: 중복 없는 집합과 집합 연산
r.sadd("tags:user:1", "vip", "seoul", "vip")
r.sadd("tags:user:2", "seoul", "new")
print("Set    :", sorted(r.smembers("tags:user:1")), sorted(r.sinter("tags:user:1", "tags:user:2")))

# Sorted Set: 점수로 정렬된 집합
r.zadd("rank", {"kim": 300, "park": 450, "lee": 120})
print("ZSet   :", r.zrevrange("rank", 0, -1, withscores=True))

# TTL: 만료 시간
r.set("session:abc", "user:1", ex=30)
print("TTL    :", r.ttl("session:abc"), "seconds left")
print("TYPE   :", [r.type(k) for k in ("user:1", "profile:1", "jobs", "tags:user:1", "rank")])
