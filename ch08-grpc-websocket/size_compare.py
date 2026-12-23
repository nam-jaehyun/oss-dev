"""size_compare.py: 같은 Event를 Protocol Buffers와 JSON으로 바꿨을 때의 크기"""
import json

import kvd_pb2

ev = kvd_pb2.Event(type=kvd_pb2.Event.SET, key="cart:7", value="3 items")
pb = ev.SerializeToString()
js = json.dumps({"type": "SET", "key": "cart:7", "value": "3 items"}).encode()
print(f"protobuf {len(pb):3d} bytes: {pb.hex(' ')}")
print(f"json     {len(js):3d} bytes: {js.decode()}")
print("decoded :", kvd_pb2.Event.FromString(pb).key)
