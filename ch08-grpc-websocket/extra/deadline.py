"""deadline.py: 변경이 없는 prefix로 Watch를 열고 1초 Deadline을 건다
usage: python extra/deadline.py [port]"""
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))  # ch08의 kvd_pb2

import grpc
import kvd_pb2
import kvd_pb2_grpc

port = sys.argv[1] if len(sys.argv) > 1 else "50051"
if len(sys.argv) > 2 or not (port.isascii() and port.isdigit() and len(port) <= 5 and 1 <= int(port) <= 65535):
    sys.exit("port must be 1..65535")
with grpc.insecure_channel(f"127.0.0.1:{port}") as ch:
    stub = kvd_pb2_grpc.KvdStub(ch)
    try:
        for ev in stub.Watch(kvd_pb2.WatchRequest(prefix="x:"), timeout=1.0):
            print(ev)
    except grpc.RpcError as e:
        print(e.code().name, "-", e.details())
