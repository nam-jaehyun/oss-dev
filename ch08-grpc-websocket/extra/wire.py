"""wire.py: Protocol Buffers 메시지가 실제로 어떤 바이트가 되는지 본다
usage: python extra/wire.py   (ch08 디렉터리에서)"""
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))  # ch08의 kvd_pb2
import kvd_pb2

msg = kvd_pb2.SetRequest(key="user:1", value="kim")
b = msg.SerializeToString()
print(len(b), "bytes:", b.hex(" "))

# 두 메시지 모두 1번 필드가 문자열이므로 같은 key를 얻는다
other = kvd_pb2.KeyRequest.FromString(b)
print("as KeyRequest:", repr(other.key))

# 이 예의 proto3 기본형 필드는 기본값(빈 문자열, 0, false)이면 생략한다
print("empty SetRequest:", len(kvd_pb2.SetRequest().SerializeToString()), "bytes")
print("created=False:", len(kvd_pb2.SetReply(created=False).SerializeToString()), "bytes,",
      "created=True:", kvd_pb2.SetReply(created=True).SerializeToString().hex(" "))
