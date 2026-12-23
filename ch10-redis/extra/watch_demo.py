"""watch_demo.py: WATCH한 Key를 다른 연결이 바꾸면 EXEC가 실패한다
usage: python extra/watch_demo.py"""
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))   # db.env 위치
import redis
from rconn import redis_connect

a, b = redis_connect(), redis_connect()
a.set("stock", 10)
pipe = a.pipeline()                          # MULTI/EXEC로 묶는 Pipeline
pipe.watch("stock")
stock = int(pipe.get("stock"))
print("A read stock:", stock)
b.decr("stock")                              # 그 사이 B가 바꾼다
print("B decr -> stock:", b.get("stock"))
pipe.multi()
pipe.set("stock", stock - 1)
try:
    pipe.execute()
except redis.WatchError:
    print("A EXEC: WatchError (stock changed, nothing written)")
print("final stock:", a.get("stock"))
