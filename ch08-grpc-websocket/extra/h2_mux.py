"""h2_mux.py: 한 Channel 위에서 Watch를 열어 둔 채 Set을 두 번 부른다
usage: python extra/h2_mux.py   (ch08 디렉터리에서, 서버는 50051)"""
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))  # ch08의 kvd_pb2
import threading

import grpc
import kvd_pb2
import kvd_pb2_grpc

with grpc.insecure_channel("127.0.0.1:50051") as ch:
    stub = kvd_pb2_grpc.KvdStub(ch)
    stream = stub.Watch(kvd_pb2.WatchRequest(prefix="user:"), timeout=15)
    if ("watch-ready", "yes") not in (stream.initial_metadata() or ()):
        stream.cancel()
        sys.exit("check the server and Watch registration")
    got = []
    ready = threading.Event()

    def collect():
        try:
            for e in stream:
                got.append(e)
                if len(got) == 2:
                    ready.set()
        except grpc.RpcError as e:                 # cancel()하면 CANCELLED로 끝난다
            got.append(e.code().name)

    t = threading.Thread(target=collect, daemon=True)
    t.start()
    try:
        stub.Set(kvd_pb2.SetRequest(key="user:1", value="kim"), timeout=5)
        stub.Set(kvd_pb2.SetRequest(key="user:2", value="park"), timeout=5)
        if not ready.wait(3):
            sys.exit("two events did not arrive in time")
    finally:
        stream.cancel()
        t.join(timeout=2)
    if t.is_alive():
        sys.exit("watch did not close in time")
    print("events:", [x if isinstance(x, str) else (x.key, x.value) for x in got])
