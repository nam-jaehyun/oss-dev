"""consumer.py: Consumer Group에 들어가 kvd-events를 읽는다
usage: python consumer.py GROUP NAME [seconds]
  처리한 뒤 commit하므로, 다시 실행하면 커밋한 위치부터 읽는다 (At Least Once)"""
import json, sys
from kafka import KafkaConsumer

if len(sys.argv) not in (3, 4):
    sys.exit(__doc__)
group, name = sys.argv[1], sys.argv[2]
seconds = float(sys.argv[3]) if len(sys.argv) > 3 else 10
if not 0 < seconds <= 600:
    sys.exit("expected 0 < seconds <= 600")
consumer = KafkaConsumer(
    "kvd-events",
    bootstrap_servers="127.0.0.1:9092",
    group_id=group,
    auto_offset_reset="earliest",                 # commit한 Offset이 없으면 처음부터
    enable_auto_commit=False,                     # 처리한 뒤 직접 commit
    value_deserializer=lambda b: json.loads(b),
    consumer_timeout_ms=int(seconds * 1000),      # 이 시간 동안 새 메시지가 없으면 끝
)
n = 0
for msg in consumer:
    e = msg.value
    print(f"[{name}] p{msg.partition} off {msg.offset}: {e['op']} {e['key']} {e['value']}", flush=True)
    consumer.commit()                             # 다음에 읽을 위치를 Broker에 기록
    n += 1
print(f"[{name}] assigned {sorted(tp.partition for tp in consumer.assignment())}, read {n}", flush=True)
consumer.close()
