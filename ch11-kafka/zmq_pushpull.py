"""zmq_pushpull.py: ZeroMQ PUSH/PULL로 작업 10개를 Worker 두 개에 나눠 준다
usage: python zmq_pushpull.py"""
import threading, time
import zmq

ctx = zmq.Context()

def worker(name, done):
    pull = ctx.socket(zmq.PULL)
    pull.setsockopt(zmq.RCVTIMEO, 5000)
    pull.connect("tcp://127.0.0.1:5557")
    got = []
    while True:
        try:
            msg = pull.recv_string()
        except zmq.Again:
            break
        if msg == "STOP":
            break
        got.append(msg)
    pull.close()
    done[name] = got

push = ctx.socket(zmq.PUSH)
push.setsockopt(zmq.SNDTIMEO, 5000)
push.setsockopt(zmq.LINGER, 1000)
push.bind("tcp://127.0.0.1:5557")
done = {}
ts = [threading.Thread(target=worker, args=(n, done)) for n in ("worker-1", "worker-2")]
for t in ts: t.start()
time.sleep(0.5)                          # 연결 준비 시간이며 완료를 보장하지는 않는다
for i in range(10):
    push.send_string(f"job-{i}")         # PUSH는 연결된 PULL에 돌아가며 보낸다
for _ in ts:
    push.send_string("STOP")
for t in ts: t.join()
for name in sorted(done):
    print(name, done[name])
push.close(); ctx.term()
if sorted(job for batch in done.values() for job in batch) != [f"job-{i}" for i in range(10)]:
    raise SystemExit("incomplete delivery; check both workers")
