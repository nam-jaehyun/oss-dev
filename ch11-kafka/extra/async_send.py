"""async_send.py: 메시지 2000개를 하나씩 기다리며 보낼 때와 Callback으로 보낼 때 비교
usage: python extra/async_send.py   (Topic bench가 있어야 한다)"""
import time
from collections import Counter
from kafka import KafkaProducer

N = 2000
producer = KafkaProducer(bootstrap_servers="127.0.0.1:9092", acks="all")
if producer.partitions_for("bench") != {0, 1}:
    raise SystemExit("expected two bench partitions")
t = time.perf_counter()
for i in range(N):
    producer.send("bench", value=b"x" * 100).get(timeout=10)   # 응답까지 기다림
sync = time.perf_counter() - t

parts = Counter()
def on_ok(meta):                                 # Broker가 저장하면 불린다
    parts[meta.partition] += 1
def on_err(exc):
    print("failed:", exc)

t = time.perf_counter()
for i in range(N):
    producer.send("bench", value=b"x" * 100).add_callback(on_ok).add_errback(on_err)
producer.flush(timeout=30)                                 # 남은 메시지를 모두 보내고 기다린다
asyn = time.perf_counter() - t
if sum(parts.values()) != N:
    producer.close()
    raise SystemExit("delivery count mismatch")
print(f"get() each : {N} msgs {sync:.2f}s")
print(f"callback   : {N} msgs {asyn:.2f}s ({sync / asyn:.0f}x faster)")
print("no key -> partitions:", dict(sorted(parts.items())))
producer.close()
