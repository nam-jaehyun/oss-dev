"""crash_consumer.py: 처리는 했지만 commit하기 전에 죽으면 같은 메시지를 다시 읽는다
usage: python extra/crash_consumer.py GROUP [--crash]   (Partition 0만 읽는다)"""
import json
import os
import sys
from kafka import KafkaConsumer, TopicPartition

if sys.argv[1:] not in (["gx"], ["gx", "--crash"]):
    sys.exit(__doc__)
group, crash = sys.argv[1], "--crash" in sys.argv
consumer = KafkaConsumer(bootstrap_servers="127.0.0.1:9092", group_id=group,
                         auto_offset_reset="earliest", enable_auto_commit=False,
                         value_deserializer=lambda b: json.loads(b), consumer_timeout_ms=10000)
tp = TopicPartition("kvd-events", 0)
consumer.assign([tp])
print("start at committed offset:", consumer.committed(tp))
for msg in consumer:
    e = msg.value
    print(f"process off {msg.offset}: {e['op']} {e['key']}", flush=True)
    if crash and msg.offset == 2:
        print("crash before commit", flush=True)
        os._exit(1)                              # commit하지 않고 Process 종료
    consumer.commit()
print("done, committed:", consumer.committed(tp))
consumer.close()
