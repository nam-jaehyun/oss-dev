"""rconn.py: db.env를 읽어 Redis 연결을 만든다"""
import os
import redis
import common  # db.env 읽기

def redis_connect(db=0):
    return redis.Redis(host=os.environ["REDIS_HOST"], port=int(os.environ["REDIS_PORT"]),
                       db=db, socket_connect_timeout=3, socket_timeout=10, decode_responses=True)   # bytes 대신 str로 받기
