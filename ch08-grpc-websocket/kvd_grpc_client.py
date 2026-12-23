"""kvd_grpc_client.py: kvd gRPC 서버를 호출하는 명령줄 클라이언트
usage: python kvd_grpc_client.py set KEY VALUE | get KEY | del KEY | watch [PREFIX]"""
import sys

import grpc
import kvd_pb2
import kvd_pb2_grpc

TARGET = "127.0.0.1:50051"


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    cmd, args = sys.argv[1], sys.argv[2:]
    counts = {"set": (2,), "get": (1,), "del": (1,), "watch": (0, 1)}
    if len(args) not in counts.get(cmd, ()):
        sys.exit(__doc__)
    with grpc.insecure_channel(TARGET) as channel:
        stub = kvd_pb2_grpc.KvdStub(channel)          # 생성된 코드가 만든 Stub
        try:
            if cmd == "set":
                reply = stub.Set(kvd_pb2.SetRequest(key=args[0], value=args[1]), timeout=5)
                print("created" if reply.created else "updated")
            elif cmd == "get":
                print(stub.Get(kvd_pb2.KeyRequest(key=args[0]), timeout=5).value)
            elif cmd == "del":
                stub.Delete(kvd_pb2.KeyRequest(key=args[0]), timeout=5)
                print("deleted")
            elif cmd == "watch":
                prefix = args[0] if args else ""
                for ev in stub.Watch(kvd_pb2.WatchRequest(prefix=prefix)):
                    name = kvd_pb2.Event.Type.Name(ev.type)
                    print(f"{name} {ev.key} {ev.value}".rstrip(), flush=True)
            else:
                sys.exit(__doc__)
        except grpc.RpcError as e:
            print(f"error: {e.code().name}: {e.details()}")
            sys.exit(1)
        except IndexError:                            # 인자가 모자람
            sys.exit(__doc__)
        except KeyboardInterrupt:
            pass


if __name__ == "__main__":
    main()
