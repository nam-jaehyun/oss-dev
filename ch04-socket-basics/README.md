# 4강 소켓 프로그래밍 기초: kvd의 첫걸음, TCP Echo 서버

4강 "따라 해 보기"의 실행 순서다. 한 학기 동안 키울 Key-Value 서버 kvd의 첫 단계로, 받은 바이트를 그대로 돌려주는 C Echo 서버와 클라이언트를 빌드해 실행한다. ss와 tcpdump로 LISTEN, 3-way Handshake, 연결 종료와 TIME-WAIT를 직접 관찰하고, 두 번째 클라이언트가 기다리는 이유와 흔한 오류를 확인한 뒤 UDP와 비교한다.

## 필요한 것

| 항목 | 값 |
|---|---|
| 서버 | 실습 VM (Ubuntu 24.04), 프롬프트 `student@ossw` |
| 도구 | gcc 13.3, make, ss(iproute2), tcpdump (허가된 개인 실습 VM에서만 사용), nc (netcat-openbsd) |
| Terminal | 두 개 이상. 4단계는 세 개, 5단계는 네 개를 쓴다 |
| 포트 | 9000 (TCP Echo), 9001 (UDP Echo). 이론 장의 실험은 9220, 9300, 9400 |

## 이 폴더의 파일

| 파일 | 쓰는 단계 | 내용 |
|---|---|---|
| `Makefile` | 1 | `echo_server`, `echo_client`, `udp_server`, `udp_client`, `byteorder`와 이론 장의 실험 프로그램(`extra/`, `EXTRAS` 변수)을 `-Wall -O2`로 빌드한다 |
| `byteorder.c` | 1 | 같은 정수가 메모리에 놓이는 순서와 `htons`, `htonl` 결과를 바이트로 출력한다 |
| `echo_server.c` | 2~6, 미션 | 한 번에 클라이언트 하나를 받는 TCP Echo 서버 (`./echo_server [port]`, 기본 9000, SO_REUSEADDR 사용) |
| `echo_client.c` | 3~6, 미션 | 표준 입력의 줄을 서버에 보내고 돌아온 응답을 `echo:`를 붙여 출력한다 (`./echo_client host port`) |
| `udp_server.c` | 7 | 받은 Datagram을 보낸 쪽으로 돌려주는 UDP Echo 서버 (기본 9001) |
| `udp_client.c` | 7 | 메시지 하나를 보내고 1초 동안 응답을 기다린다 |
| `extra/once_server.c` | 이론 | "서버가 먼저 닫으면: TIME-WAIT와 bind 실패". 연결 하나를 받고 먼저 닫는다. `reuse`를 주면 SO_REUSEADDR를 켠다 |
| `extra/listen_only.c` | 이론 | "Backlog가 가득 차면 생기는 일". `listen(lfd, 2)`만 하고 accept하지 않는다 |
| `extra/slow_server.c` | 이론 | "TCP는 Byte Stream". 연결을 받고 1초 기다린 뒤 read한 크기를 출력한다 |
| `extra/burst_client.c` | 이론 | "TCP는 Byte Stream". write를 세 번 따로 불러 `ab`, `cd`, `ef`를 보낸다 |

## 실행 순서

본인 전용 실습 VM에서만 진행한다. 서버는 루프백에 바인딩하며 클라이언트에는 `127.0.0.1`을 입력한다. 홈에서 시작하고, `~/ch04`가 이미 있으면 새 이름을 정해 이후 경로에도 쓴다. 준비가 끝나면 각 터미널에서 `~/ch04`로 이동한다. 서버는 Terminal 1, 클라이언트는 Terminal 2 이후에서 실행한다.

### 준비: 실습 파일 받기

```bash
git clone https://github.com/nam-jaehyun/oss-dev
# 이미 받아 두었다면 clone 대신 git -C ~/oss-dev pull --ff-only
cp -r ~/oss-dev/ch04-socket-basics ~/ch04
cd ~/ch04 && ls
```

저장소가 있으면 로컬 변경 사항을 확인한 뒤 clone 대신 위 주석의 명령을 쓴다. 빌드 전 서버 소스의 `INADDR_LOOPBACK` 설정을 확인한다.

### 1단계: 실습 파일 빌드와 Byte Order 확인

```bash
make
./byteorder
```

확인: `port (host)`가 `28 23`이면 이 CPU는 Little Endian이고, `htons` 뒤의 `23 28`이 네트워크로 나가는 순서다. `ip (htonl)`은 `c0 00 02 01`, `ntohs back`은 9000이다.

### 2단계: Echo 서버를 실행하고 LISTEN 확인하기

```bash
# Terminal 1
./echo_server 9000
# Terminal 2
ss -ltn 'sport = :9000'
./echo_server 9000
```

확인: 서버는 `listening on port 9000`을 출력한다. ss에는 `LISTEN 0 8 127.0.0.1:9000`이 보이며, Send-Q의 8은 `listen()`에 준 Backlog 값이다. 같은 포트로 서버를 하나 더 띄우면 `bind: Address already in use`가 난다.

### 3단계: 클라이언트와 nc로 주고받기

```bash
printf 'hello\nkvd\n' | ./echo_client 127.0.0.1 9000
printf 'hi\n' | nc -q1 127.0.0.1 9000
./echo_client 127.0.0.1 9999 < /dev/null
```

확인: `echo: hello`, `echo: kvd`가 돌아오고, nc로 보낸 `hi`도 그대로 돌아온다. 9999번 포트가 비어 있는 경우 `connect: Connection refused`가 난다. Terminal 1의 서버 화면에는 연결마다 `connected:`와 `closed:` 줄이 찍힌다(클라이언트 포트는 실행마다 다르다).

### 4단계: tcpdump로 Handshake와 종료 보기

허가된 VM의 루프백에서 본인의 Echo 실습 트래픽만 관찰한다. 권한이 없으면 강의의 출력 예시를 읽는다. Terminal 2에서 캡처를 시작하고 Terminal 3에서 클라이언트를 실행한 뒤 Terminal 2에서 Ctrl+C로 캡처를 마친다.

```bash
# Terminal 2: 패킷 캡처, Terminal 3: 클라이언트
sudo tcpdump -i lo -nn 'tcp port 9000'
printf 'hi\n' | ./echo_client 127.0.0.1 9000
```

출력 예시에서 `[S]`, `[S.]`, `[.]` 세 줄이 3-way Handshake이고, `[P.]` 두 줄이 `"hi\n"` 3바이트의 왕복이며, 양쪽의 `[F.]`와 마지막 `[.]`가 연결 종료다. S는 SYN, F는 FIN, `.`은 ACK, P는 PSH다. 패킷 수와 플래그 조합은 달라질 수 있다. 데이터 길이는 length로 확인한다.

### 4단계 (계속): 연결 상태를 ss로 따라가기

```bash
( printf 'hi\n'; sleep 3 ) | ./echo_client 127.0.0.1 9000 > /dev/null &
ss -tan '( sport = :9000 or dport = :9000 )'
# 3초 뒤
ss -Htano state time-wait '( dport = :9000 )'
```

확인: 연결 중에는 같은 VM에서 하나의 연결이 양쪽 방향으로 `ESTAB` 두 줄로 보인다. 3초 뒤에는 먼저 닫은 클라이언트 쪽 포트에 `timer:(timewait,58sec,0)`처럼 TIME-WAIT가 남고, timer 값이 60초에서 줄어든다.

### 5단계: 두 번째 클라이언트는 왜 기다리는가

```bash
# Terminal 2: 첫 클라이언트를 실행해 두고 입력하지 않는다
./echo_client 127.0.0.1 9000
# Terminal 3: 두 번째 클라이언트
printf 'second\n' | ./echo_client 127.0.0.1 9000
# Terminal 4
ss -tan 'sport = :9000'
```

확인: LISTEN 줄의 Recv-Q가 1이면 accept를 기다리는 연결이 하나 있다는 뜻이다. 두 번째 연결도 Handshake는 끝나 `ESTAB`이지만 accept되지 않아 보낸 7바이트가 Recv-Q에 쌓여 있다. 첫 클라이언트를 Ctrl+D로 끝내면 두 번째 클라이언트가 `echo: second`를 받는다.

### 6단계: 오류 상황을 일부러 만들어 보기

```bash
# Terminal 1에서 echo_server 9000이 실행 중일 때
./echo_server 9000; echo "exit=$?"
# Terminal 1의 서버를 Ctrl+C로 끈 뒤
printf 'hi\n' | ./echo_client 127.0.0.1 9000; echo "exit=$?"
# Terminal 1에서 서버를 곧바로 다시 실행
./echo_server 9000
```

확인: 서버가 실행 중이면 `bind: Address already in use`, `exit=1`이다. 서버를 끈 뒤 접속하면 `connect: Connection refused`, `exit=1`이다. 이 예에서는 클라이언트가 먼저 닫고 서버도 SO_REUSEADDR를 사용한다. 재시작을 확인하면 본인 서버를 Ctrl+C로 종료한다.

### 7단계: UDP 서버와 Timeout 확인하기

```bash
# Terminal 1
./udp_server 9001
# Terminal 2
ss -lun 'sport = :9001'
./udp_client 127.0.0.1 9001 hello-udp
./udp_client 127.0.0.1 9002 nobody
```

확인: UDP Socket은 ss에서 `UNCONN` 상태로 보인다. `reply: hello-udp`가 돌아오고, 서버 화면에는 `from 127.0.0.1:… 9 bytes`가 찍힌다. 실습 VM의 9002번 포트가 비어 있으면 약 1초 뒤 `recvfrom: Resource temporarily unavailable`이 나올 수 있다. 응답 지연이나 손실도 같은 결과를 낼 수 있고 환경에 따라 다른 오류가 날 수 있다. 확인한 뒤 UDP 서버를 Ctrl+C로 종료한다.

### 8단계 미션: 대문자로 돌려주는 서버

`echo_server.c`를 새 파일 `upper_server.c`로 복사한다. ASCII 소문자를 대문자로 돌려주고 연결마다 받은 바이트 수를 출력하는 `upper_server`를 만든다.

- `<ctype.h>`를 포함하고 `read`가 반환한 길이만큼 `toupper((unsigned char)buf[i])`로 바꾸고, 받은 바이트 수를 연결마다 합산한다.
- `closed` 줄 끝에 `(N bytes)`를 출력하고, Makefile의 `PROGS`에 `upper_server`를 추가한다. `make upper_server`로 빌드한 뒤 기존 실습 서버가 종료됐는지 확인하고 `./upper_server 9000`을 실행한다.
- 확인: `printf 'hello kvd\nset k1 v1\n' | ./echo_client 127.0.0.1 9000`에 `echo: HELLO KVD`, `echo: SET K1 V1`이 돌아오고, 서버 화면에 `closed: 127.0.0.1:54010 (20 bytes)` 꼴의 줄이 찍히면 성공이다. 클라이언트 포트 번호는 실행마다 다르다.

## 이론 장의 실험 (extra/)

이론 슬라이드가 보여 주는 실험 프로그램이다. 1단계의 `make`가 `once_server`, `listen_only`, `slow_server`, `burst_client`를 `~/ch04`에 함께 빌드한다.

### 서버가 먼저 닫으면: TIME-WAIT와 bind 실패

```bash
# once_server: 연결 하나를 받고 먼저 닫는 실험용 서버
./once_server 9220 reuse &
# 수신 대기 상태를 확인하고 다음 명령을 실행한다
(printf 'hi\n'; sleep 2) | nc 127.0.0.1 9220
ss -tan state time-wait '( sport = :9220 )'
./once_server 9220
./once_server 9220 reuse
```

클라이언트 종료 후의 예시다. 서버 쪽 9220번에 TIME-WAIT가 남은 동안 옵션 없이 띄우면 `bind: Address already in use`이고, `reuse`를 주면 다른 충돌이 없으면 bind에 성공해 연결을 기다린다. 확인한 뒤 본인 서버를 Ctrl+C로 종료한다.

### Backlog가 가득 차면 생기는 일

```bash
# Terminal 1
./listen_only 9400
# Terminal 2에서 대기열 확인
ss -ltn '( sport = :9400 )'
```

17쪽은 본인 VM에서 다섯 연결을 시도한 상황의 예시다. 연결 요청 전에는 대기열이 비어 있다. 그림에서 Recv-Q는 3이고 클라이언트 중 세 개는 `ESTAB`, 두 개는 `SYN-SENT`다. 커널과 관찰 시점에 따라 달라질 수 있다. 상태 확인 후 Terminal 1에서 Ctrl+C로 종료한다.

### TCP는 Byte Stream: read 한 번이 write 한 번이 아니다

```bash
./slow_server 9300 &
# 서버가 연결을 기다리는지 확인한 뒤 다음 명령을 실행한다
./burst_client 9300
```

확인: 세 번 나눠 쓴 6바이트를 서버가 `read 6 bytes: abcdef` 한 번으로 받을 수도 있다. 여러 번으로 나뉘면 읽은 바이트 수의 합이 6인지 확인한다.

## 자주 만나는 오류

서버가 정말 떠 있는지는 `ss -ltn`으로, 패킷이 실제로 오가는지는 tcpdump로 나눠 확인한다.

| 메시지 (일부) | 원인 | 해결 |
|---|---|---|
| `connect: Connection refused` | 그 포트에 서버가 없음 | 서버 실행, 포트 번호 확인 |
| `bind: Address already in use` | 같은 포트의 서버가 실행 중 | 본인 서버를 확인하거나 다른 실습 포트 선택 |
| `bad address: localhost` | `inet_pton`에 이름을 넣음 | `127.0.0.1`처럼 숫자 주소 |
| `Resource temporarily unavailable` | UDP 응답이 Timeout 안에 없음 | 서버와 포트 확인 |
| `tcpdump: lo: You don't have permission` | 캡처 권한 부족 | 강의의 출력 예시 활용 |
| `warning: ignoring return value of 'write'` | write 결과를 확인하지 않음 | 오류와 부분 쓰기를 확인한다 |
