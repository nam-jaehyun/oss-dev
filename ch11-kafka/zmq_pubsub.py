"""zmq_pubsub.py: ZeroMQ PUB/SUB에서 구독자가 앞글자(Topic)로 메시지를 고른다
usage: python zmq_pubsub.py"""
import threading, time
import zmq

ctx = zmq.Context()

def subscriber(prefix, out):
    sub = ctx.socket(zmq.SUB)
    sub.connect("tcp://127.0.0.1:5558")
    sub.setsockopt_string(zmq.SUBSCRIBE, prefix)   # 이 앞글자로 시작하는 것만 받기
    sub.setsockopt(zmq.RCVTIMEO, 1000)
    got = []
    try:
        while True:
            got.append(sub.recv_string())
    except zmq.Again:                               # 1초 동안 없으면 끝
        pass
    sub.close()
    out[prefix] = got

pub = ctx.socket(zmq.PUB)
pub.bind("tcp://127.0.0.1:5558")
pub.send_string("user:0 sent before subscribers")  # 구독자가 없을 때 보낸 메시지
out = {}
ts = [threading.Thread(target=subscriber, args=(p, out)) for p in ("user:", "cart:")]
for t in ts: t.start()
time.sleep(0.5)
for m in ["user:1 kim", "cart:7 3", "user:2 park"]:
    pub.send_string(m)
for t in ts: t.join()
for p in sorted(out):
    print(f"sub {p:6} {out[p]}")
pub.close(); ctx.term()
