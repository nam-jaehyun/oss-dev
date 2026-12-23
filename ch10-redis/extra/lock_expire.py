"""lock_expire.py: Lock을 쥔 채 TTL보다 오래 일하면 생기는 일
usage: python extra/lock_expire.py"""
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))   # db.env 위치
import time
import uuid
from rconn import redis_connect

RELEASE = """
if redis.call('GET', KEYS[1]) == ARGV[1] then
    return redis.call('DEL', KEYS[1])
end
return 0
"""
r = redis_connect()
release = r.register_script(RELEASE)
if r.exists("lock:job"):
    sys.exit("lock already in use")
ta, tb = str(uuid.uuid4()), str(uuid.uuid4())
print("A acquire:", r.set("lock:job", ta, nx=True, ex=1))   # TTL 1초
time.sleep(1.5)                                              # A가 1.5초 동안 일한다
print("B acquire:", r.set("lock:job", tb, nx=True, ex=5))   # A의 Lock은 이미 만료
print("A release with token:", release(keys=["lock:job"], args=[ta]))
print("lock owner is B:", r.get("lock:job") == tb)
print("B release with token:", release(keys=["lock:job"], args=[tb]))
