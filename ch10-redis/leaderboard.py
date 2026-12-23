"""leaderboard.py: Sorted Set으로 점수 순위표를 만든다"""
import random
from rconn import redis_connect

r = redis_connect()
if r.exists("board"):
    raise SystemExit("expected a fresh leaderboard")
random.seed(7)
for i in range(1, 10001):                   # 사용자 10,000명의 점수
    r.zadd("board", {f"user:{i}": random.randint(0, 100000)})
r.zincrby("board", 5000, "user:42")         # user:42가 점수를 얻음

print("members:", r.zcard("board"))
print("top 3  :", r.zrevrange("board", 0, 2, withscores=True))
rank = r.zrevrank("board", "user:42")
print("user:42: rank", rank + 1, "score", int(r.zscore("board", "user:42")))
print(">= 99000:", r.zcount("board", 99000, "+inf"), "users")
