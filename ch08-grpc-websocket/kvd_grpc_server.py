"""kvd_grpc_server.py: kvd.proto의 Kvd 서비스를 구현한 gRPC 서버
usage: python kvd_grpc_server.py [port]   (기본 50051)"""
import queue
import sys
import threading
from concurrent import futures

import grpc
import kvd_pb2
import kvd_pb2_grpc


class Kvd(kvd_pb2_grpc.KvdServicer):
    def __init__(self):
        self.store = {}
        self.lock = threading.Lock()
        self.overflow = set()
        self.watchers = []                       # Watch마다 Queue 하나

    def _publish(self, event):
        # 저장소를 변경한 순서대로 같은 잠금 안에서 발행한다.
        for prefix, q in self.watchers:
            if event.key.startswith(prefix) and not q.full():
                q.put_nowait(event)
            elif event.key.startswith(prefix):
                # 구독자가 뒤처지면 변경을 조용히 누락하지 않고 스트림을 종료한다.
                self.overflow.add(q)

    def Set(self, request, context):
        with self.lock:
            created = request.key not in self.store
            self.store[request.key] = request.value
            self._publish(kvd_pb2.Event(type=kvd_pb2.Event.SET,
                                        key=request.key, value=request.value))
        return kvd_pb2.SetReply(created=created)

    def Get(self, request, context):
        with self.lock:
            if request.key not in self.store:
                context.abort(grpc.StatusCode.NOT_FOUND, f"key '{request.key}' not found")
            value = self.store[request.key]
            return kvd_pb2.GetReply(value=value)

    def Delete(self, request, context):
        with self.lock:
            if self.store.pop(request.key, None) is None:
                context.abort(grpc.StatusCode.NOT_FOUND, f"key '{request.key}' not found")
            self._publish(kvd_pb2.Event(type=kvd_pb2.Event.DELETE, key=request.key))
        return kvd_pb2.DeleteReply()

    def Watch(self, request, context):
        q = queue.Queue(maxsize=128)
        entry = (request.prefix, q)
        with self.lock:
            if len(self.watchers) >= 6:
                context.abort(grpc.StatusCode.RESOURCE_EXHAUSTED, "too many watches")
            self.watchers.append(entry)
        print(f"watch start prefix={request.prefix!r}", flush=True)
        try:
            context.send_initial_metadata((("watch-ready", "yes"),))
            while context.is_active():           # 클라이언트가 끊으면 끝
                try:
                    event = q.get(timeout=0.5)
                    with self.lock:
                        if q in self.overflow:
                            context.abort(grpc.StatusCode.RESOURCE_EXHAUSTED, "watch queue full")
                    yield event
                except queue.Empty:
                    pass
        finally:
            with self.lock:
                self.watchers.remove(entry)
                self.overflow.discard(q)
            print(f"watch end prefix={request.prefix!r}", flush=True)


def main():
    if len(sys.argv) > 2 or (len(sys.argv) == 2 and not (sys.argv[1].isascii() and sys.argv[1].isdigit() and len(sys.argv[1]) <= 5)):
        sys.exit("expected a port number")
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 50051
    if not 1 <= port <= 65535:
        sys.exit("port must be 1..65535")
    server = grpc.server(futures.ThreadPoolExecutor(max_workers=8))
    kvd_pb2_grpc.add_KvdServicer_to_server(Kvd(), server)
    server.add_insecure_port(f"127.0.0.1:{port}")
    server.start()
    print(f"kvd gRPC server on port {port}", flush=True)
    server.wait_for_termination()


if __name__ == "__main__":
    main()
