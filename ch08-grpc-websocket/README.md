# 8강 gRPC와 WebSocket: kvd gRPC 서비스와 Watch, 채팅

7강에서는 GET으로 값을 조회했다. 이번에는 `.proto`로 kvd 서비스를 정의하고, 키를 구독해 이후의 변경을 이벤트로 받는다. 같은 gRPC 채널에서 여러 호출이 진행되는 동안 HTTP/2 스트림이 어떻게 구분되는지 살펴본다. 이어서 WebSocket으로 두 사람이 대화하고 연결 전환 응답을 확인한다.

인증과 TLS가 없는 로컬 실습이다. 본인 VM의 루프백 주소와 예시 데이터만 사용한다. WebSocket 서버는 Origin 헤더가 없는 실습용 클라이언트만 허용한다.

## 필요한 것

| 항목 | 값 |
|---|---|
| 서버 | 실습 VM (Ubuntu 24.04), 프롬프트 `student@ossw` |
| Python | Python 3.12와 venv |
| Package | `requirements.txt`의 grpcio, grpcio-tools, websockets 15 |
| 도구 | curl |
| Terminal | 세 개. 서버는 Terminal 1, 클라이언트는 Terminal 2와 3 |
| 포트 | 50051 (gRPC), 8765 (WebSocket). 6단계는 아무도 듣지 않는 50099를 쓴다 |

## 이 폴더의 파일

| 파일 | 쓰는 단계 | 내용 |
|---|---|---|
| `requirements.txt` | 1 | `grpcio==1.*`, `grpcio-tools==1.*`, `websockets==15.*` |
| `kvd.proto` | 1, 미션 | kvd를 gRPC 서비스로 정의한다. `Set`, `Get`, `Delete`는 Unary, `Watch`는 Server Streaming(`stream`) |
| `kvd_grpc_server.py` | 3~6 | `Kvd` 서비스를 구현한 gRPC 서버 (`python kvd_grpc_server.py [port]`, 기본 50051). Watch를 열고 닫을 때 로그를 남긴다 |
| `kvd_grpc_client.py` | 3, 4, 미션 | 명령줄 클라이언트. `set KEY VALUE`, `get KEY`, `del KEY`, `watch [PREFIX]` |
| `size_compare.py` | 2 | 같은 Event를 Protocol Buffers와 JSON으로 바꿨을 때의 크기를 비교한다 |
| `ws_chat_server.py` | 7, 8 | 접속한 모든 클라이언트에게 메시지를 돌려 보내는 WebSocket 채팅 서버 (기본 8765) |
| `ws_chat_client.py` | 7 | 표준 입력 한 줄을 메시지 하나로 보내고 받은 메시지를 출력한다 (`python ws_chat_client.py NAME [url]`) |
| `extra/wire.py` | 2 | 메시지가 실제로 어떤 바이트가 되는지, 다른 메시지로 읽거나 기본값만 든 메시지를 직렬화하면 어떻게 되는지 본다 |
| `extra/h2_mux.py` | 5 | 한 채널에서 Watch를 등록하고 Set을 두 번 호출한다 |
| `extra/deadline.py` | 이론, 6 | "Deadline: 응답을 기다리는 시간 한도"의 코드. 변경이 없는 prefix로 Watch를 열고 1초 Deadline을 건다 (`python extra/deadline.py [port]`) |

`kvd_pb2.py`와 `kvd_pb2_grpc.py`는 저장소에 없다. 1단계에서 protoc로 만든다.

## 실행 순서

모든 단계는 `~/ch08`의 venv 안에서 실행한다. 새 Terminal을 열면 `cd ~/ch08 && . .venv/bin/activate`로 venv를 켠다.

### 준비

배포된 `ch08-grpc-websocket` 폴더를 홈의 새 폴더 `~/ch08`로 복사한다. 이미 같은 이름이 있다면 새 이름을 정하고 모든 터미널에서 같은 복사본을 사용한다. 저장소를 이용할 때는 홈에서 `git clone https://github.com/nam-jaehyun/oss-dev`로 받거나 로컬 변경이 없는 기존 복제본에서 `git pull --ff-only`로 갱신한다. 수업과 같은 버전의 폴더를 복사한다.

### 1단계: Package를 설치하고 코드 만들기

```bash
python3 -m venv .venv && . .venv/bin/activate
pip install -q -r requirements.txt
python -m grpc_tools.protoc -I. --python_out=. \
  --grpc_python_out=. kvd.proto
grep -n "unary_unary(\|unary_stream(" kvd_pb2_grpc.py | head -4
```

확인: `kvd_pb2.py`와 `kvd_pb2_grpc.py`가 생긴다. 생성된 Stub에서 `Set`, `Get`, `Delete`는 `unary_unary`, `Watch`만 `unary_stream`이므로 `.proto`의 `stream`이 코드에 그대로 반영되었다.

### 2단계: 직렬화 크기 비교하기

```bash
python size_compare.py
```

확인: 같은 Event가 Protocol Buffers로는 17바이트, JSON으로는 52바이트다. 바이트를 다시 읽으면 `decoded : cart:7`이 나온다. `63 61 72 74 3a 37`이 `"cart:7"`의 ASCII 코드다. 바이너리에서 태그와 길이, 값을 읽을 수 있다. 필드 이름은 메시지 정의를 참조한다.

### 2단계 (계속): 필드 번호가 바이트가 되는 모습

```bash
python extra/wire.py
```

확인: `13 bytes: 0a 06 75 73 65 72 3a 31 12 03 6b 69 6d`이고, 같은 바이트를 KeyRequest로 읽어도 `'user:1'`이 나온다(두 메시지 모두 key가 1번 문자열 필드). 기본값만 든 SetRequest는 0바이트이고, `created=True`만 `08 01`이 된다. `0x0a`는 `(1 << 3) | 2`, `0x08`은 `(1 << 3) | 0`이다.

### 3단계: 서버를 띄우고 Unary RPC 부르기

```bash
# Terminal 1
python kvd_grpc_server.py
# Terminal 2
python kvd_grpc_client.py set user:1 kim
python kvd_grpc_client.py set user:1 lee
python kvd_grpc_client.py get user:1
python kvd_grpc_client.py del user:1
python kvd_grpc_client.py get user:1; echo "exit=$?"
```

확인: 서버는 `kvd gRPC server on port 50051`을 출력한다. `created`, `updated`, `lee`, `deleted`가 차례로 나오고, 지운 Key를 다시 get하면 `error: NOT_FOUND: key 'user:1' not found`와 `exit=1`이다.

### 4단계: Watch로 변경을 실시간으로 받기

```bash
# Terminal 2
python kvd_grpc_client.py watch user:
# 터미널 1에 watch start가 표시되면 터미널 3에서 실행
for kv in "user:1 kim" "cart:7 3" "user:2 park"; do
    python kvd_grpc_client.py set $kv; done
python kvd_grpc_client.py del user:1
```

확인: Terminal 2의 Watch에는 `user:`로 시작하는 변경만 `SET user:1 kim`, `SET user:2 park`, `DELETE user:1`로 나온다(Terminal 3에는 `created` 세 줄과 `deleted`). Ctrl+C로 Watch를 끝내면 서버 로그에 `watch start prefix='user:'`에 이어 `watch end prefix='user:'`가 찍힌다.

### 5단계: Watch와 Set의 HTTP/2 Frame 비교

터미널 1에서 서버를 계속 실행한다. 터미널 2에서 다음 명령을 실행하는 동안 다른 클라이언트에서는 값을 변경하지 않는다.

```bash
python extra/h2_mux.py
```

클라이언트는 서버가 초기 메타데이터로 구독 등록을 알린 뒤 Set을 두 번 호출한다. 두 이벤트를 수신한 뒤 구독을 취소한다. 예상 출력은 `events: [('user:1', 'kim'), ('user:2', 'park'), 'CANCELLED']`다.

다음은 한 연결을 사용하는 경우의 HTTP/2 흐름 예시다. 서로 다른 스트림 사이의 순서는 달라질 수 있다.

| 스트림 | 요청 | 응답 |
|---|---|---|
| 1 | Watch 요청, 마지막에 RST_STREAM으로 취소 | HEADERS로 등록 확인 후 DATA로 두 이벤트 전달 |
| 3 | 첫 Set 요청 | 응답 메시지와 상태 정보 |
| 5 | 두 번째 Set 요청 | 응답 메시지와 상태 정보 |

서버는 작업 스레드 8개 중 최대 6개를 Watch에 할당한다. 구독마다 이벤트를 최대 128개까지 대기시킨다. 큐가 가득 찬 상태에서 새 이벤트가 들어오면 해당 구독은 RESOURCE_EXHAUSTED로 끝난다. 명령줄 클라이언트의 단일 요청은 5초 제한을 사용한다.

### 6단계: Deadline과 연결 실패를 일부러 만들기

```bash
python extra/deadline.py
# 본인 VM에서 50099번 포트가 비어 있을 때만 실행
python extra/deadline.py 50099
```

확인: 변경이 없는 prefix의 Watch는 1초 뒤 `DEADLINE_EXCEEDED - Deadline Exceeded`로 끝난다. 50099번에서 연결이 거절되면 `UNAVAILABLE - failed to connect to all addresses; …Connection refused`가 한 줄로 나온다.

### 7단계: WebSocket 채팅에 두 사람 접속하기

```bash
# 터미널 1에서 gRPC 서버를 Ctrl+C로 끝낸 뒤 실행
python ws_chat_server.py
# 터미널 2
python ws_chat_client.py alice
# 터미널 3
python ws_chat_client.py bob
```

두 사람이 접속하면 alice가 `hello from A`를 입력한다. bob은 `hi alice`와 `bye`를 차례로 입력하고 두 메시지를 확인한 뒤 Ctrl+D로 종료한다. alice는 `[SYSTEM] leave, 1 online`을 확인하고 Ctrl+D로 종료한다. 터미널 1의 채팅 서버는 계속 실행한다.

이름은 최대 40자, 메시지는 최대 1,000자다. 두 필드 모두 제어 문자 없이 작성하고 공백만 보내지 않는다.

### 7단계 (계속): 명령줄 클라이언트로 접속하기

```bash
python -m websockets ws://127.0.0.1:8765
```

확인: `Connected to ws://127.0.0.1:8765.`과 `< [SYSTEM] join, 1 online`이 나온다. `{"user": "cli", "text": "hello"}`를 입력하면 `< [시각] cli: hello`가 돌아오고, Ctrl+D로 닫으면 `Connection closed: 1000 (OK).`이다.

### 8단계: curl로 Upgrade 요청 보내 보기

Terminal 1의 채팅 서버가 실행 중이어야 한다. venv 밖에서 실행해도 된다.

```bash
# Terminal 1의 채팅 서버가 실행 중인 상태
curl -s -D - -o /dev/null --max-time 2 -H 'Connection: Upgrade' \
  -H 'Upgrade: websocket' -H 'Sec-WebSocket-Version: 13' \
  -H 'Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==' \
  http://127.0.0.1:8765/ | tr -d '\r' | grep -Ei '^(HTTP/|Upgrade:|Connection:)'
curl -s -i http://127.0.0.1:8765/ | tr -d '\r' | head -1
```

첫 요청은 101 Switching Protocols와 전환 헤더를 반환한다. 연결이 열린 상태라 첫 명령이 2초 제한으로 끝날 수 있다. 두 번째 요청은 일반 HTTP 요청이므로 이 서버는 426 Upgrade Required를 반환한다. 첫 요청의 키는 RFC 6455의 예시이며 실제 WebSocket 클라이언트는 연결마다 키를 새로 만든다. 확인 후 터미널 1에서 Ctrl+C로 채팅 서버를 종료한다.

### 9단계 미션: 저장된 키와 값을 차례로 보내는 Keys RPC

`kvd.proto`에 Keys RPC를 더하고, 서버는 prefix가 맞는 Key를 정렬해 하나씩 보내며, 클라이언트는 `keys` 명령으로 받는다.

- `.proto`: `rpc Keys (WatchRequest) returns (stream SetRequest);`. 고친 뒤 protoc를 다시 실행한다.
- 서버는 잠금 안에서 조건에 맞는 키와 값을 복사한다. 잠금을 풀고 키순으로 정렬한 뒤 `yield`로 하나씩 보내고, 클라이언트는 받은 수를 `(N keys)`로 출력한다.
- 클라이언트의 명령 목록과 인자 검사에도 `keys [PREFIX]`를 추가한다. 서버를 새로 실행한다.
- 확인: `user:2 park`, `cart:7 3`, `user:1 kim`, `user:3 choi`를 차례로 set한 뒤 `python kvd_grpc_client.py keys user:`가 `user:1 kim`, `user:2 park`, `user:3 choi`, `(3 keys)`를 출력하면 성공이다. prefix 없이 부르면 `(4 keys)`, `none:`이면 `(0 keys)`다.

## 자주 만나는 오류

가상 환경과 생성 파일을 확인한다. websockets 15의 asyncio 서버는 연결 객체 하나를 핸들러에 전달한다.

| 메시지 (일부) | 원인 | 해결 |
|---|---|---|
| `No module named 'kvd_pb2'` | 코드 생성 전, 다른 디렉터리 | protoc 다시 실행 |
| `kvd.proto:15:3: Expected ";"` | `.proto` 문법 오류 | 줄 번호의 끝 확인 |
| `UNAVAILABLE: failed to connect …` | gRPC 서버가 꺼져 있음 | Terminal 1 확인 |
| `chat() missing … argument: 'path'` | 인자 두 개를 요구하는 함수 | 인자를 websocket 하나로 |
| `ConnectionRefusedError … 8765` | 채팅 서버가 꺼져 있음 | 서버 먼저 실행 |
| `426 Upgrade Required` | Upgrade 없이 HTTP 요청 | `ws://` 클라이언트로 접속 |
