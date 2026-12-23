"""producer.py: kvd 변경 이벤트를 Kafka Topic kvd-events에 보낸다
usage: python producer.py"""
import json
from kafka import KafkaProducer

producer = KafkaProducer(
    bootstrap_servers="127.0.0.1:9092",
    key_serializer=lambda k: k.encode(),
    value_serializer=lambda v: json.dumps(v).encode(),
    acks="all",                                   # 현재 ISR의 확인을 기다림
)
events = [("SET", "user:1", "kim"), ("SET", "cart:7", "3"), ("SET", "user:2", "park"),
          ("SET", "user:1", "lee"), ("DEL", "cart:7", None), ("SET", "user:3", "choi")]
for op, key, value in events:
    meta = producer.send("kvd-events", key=key, value={"op": op, "key": key, "value": value}).get(timeout=10)
    print(f"{op} {key:7} -> partition {meta.partition} offset {meta.offset}")
producer.flush()
producer.close()
