# 6강 I/O 멀티플렉싱과 Key-Value 서버: epoll로 만든 kvd

연결을 처리하는 방식에 따라 스레드 수와 대기 방식이 어떻게 달라지는지 살펴본다. 본인 실습 VM의 루프백 주소에서만 동작한다. 1,000개 연결 시도는 강의 도입부의 비교 예시다. 실습에서는 클라이언트 8개를 사용하고 시스템 호출을 셀 때는 10개를 사용한다. `bench`는 1~100개 클라이언트를 지원하며, 한 요청마다 `ping` 또는 `PONG`과 개행을 확인한다.

## 필요한 것

| 항목 | 값 |
|---|---|
| 서버 | 실습 VM (Ubuntu 24.04), 프롬프트 `student@ossw` |
| 도구 | gcc 13.3, make, nc, strace, ps, pgrep |
| Terminal | 서버는 터미널 1, 클라이언트는 터미널 2, 4단계에서 터미널 3 추가 |
| 포트 | 9000 |

## 이 폴더의 파일

| 파일 | 쓰는 단계 | 내용 |
|---|---|---|
| `Makefile` | 1 | `select_echo`, `lt_et`, `kvd`, `echo_thread`, `bench`와 이론 장의 실험 프로그램 `nb`, `fdset`(`extra/`, `EXTRAS` 변수)을 `-Wall -O2 -pthread`로 빌드한다 |
| `lt_et.c` | 1 | Pipe에 10바이트를 쓰고 epoll 알림마다 4바이트씩 읽는다. `./lt_et lt\|et` |
| `select_echo.c` | 2 | Thread 하나가 `select()`로 여러 Socket을 감시하는 Echo 서버 |
| `common.h` | 1, 2 | 듣는 Socket 만들기와 Echo 처리. `select_echo`, `kvd`, `echo_thread`, `extra/poll_echo`가 쓴다 |
| `bench.c` | 2, 5, 6 | 5강과 같은 부하 도구. `./bench port clients rounds [hold_ms]` |
| `kvd.c` | 3~6, 미션 | epoll Key-Value 서버. 명령은 한 줄에 하나(`SET key value`, `GET key`, `DEL key`, `PING`). `./kvd [-e] [port]` (`-e`는 Edge Triggered, 기본은 Level Triggered) |
| `echo_thread.c` | 5 | 연결마다 Thread를 만드는 Echo 서버 (비교 대상) |
| `ctxsw.sh` | 1, 5 | 1단계에서 실행 권한을 준다. 이름으로 찾은 Process의 모든 Thread가 겪은 Context Switch 수 합계를 출력한다 |
| `extra/poll_echo.c` | 이론, 2 | "poll(): fd와 이벤트를 배열로 전달하기". 2단계에서 빌드해 select 서버와 비교한다 |
| `extra/nb.c` | 이론 | "Non-blocking Socket: 기다리지 않고 EAGAIN". socketpair로 Blocking과 Non-blocking read를 비교한다 |
| `extra/fdset.c` | 이론 | "select의 한계: fd 1024부터는 넣을 수 없다". 예시 fd 번호를 FD_SETSIZE와 비교한다 |

## 실행 순서

모든 단계는 `~/ch06`에서 실행한다. 서버는 Terminal 1, 클라이언트는 Terminal 2에서 실행하고, 다음 서버를 띄우기 전에 앞 서버를 Ctrl+C로 끝낸다.

### 준비

배포된 `ch06-io-multiplexing` 폴더를 홈의 새 폴더 `~/ch06`으로 복사한다. 같은 이름이 이미 있다면 새 이름을 정하고 모든 터미널에서 그 경로를 쓴다. 강의용 저장소를 이용할 때는 홈에서 `git clone https://github.com/nam-jaehyun/oss-dev`로 받거나 로컬 변경이 없는 기존 복제본에서 `git pull --ff-only`로 갱신한다. 실습에는 수업과 같은 버전을 사용한다.

### 1단계: Level Triggered와 Edge Triggered 비교하기

```bash
make && chmod +x ctxsw.sh
./lt_et lt
./lt_et et
```

확인: `lt`는 알림 세 번으로 `0123`, `4567`, `89`를 모두 읽고 `left in buffer: 0 bytes`다. `et`는 첫 알림 한 번만 오고 `left in buffer: 6 bytes`가 남는다. 0.2초 동안 알림이 없으면 `timeout: no more events`로 끝난다.

### 2단계: select 서버에 클라이언트 8개 붙이기

```bash
# Terminal 1
./select_echo 9000
# Terminal 2
./bench 9000 8 20 50
```

확인: 서버는 `select server, FD_SETSIZE 1024`를 출력하고 연결마다 `accept fd N (ready M)`을 찍는다. 클라이언트 8개가 약 1초(`1012 ms`)에 끝나므로, Thread를 늘리지 않고도 동시에 처리된다.

### 2단계 (계속): poll 서버에 같은 부하 걸기

```bash
gcc -Wall -O2 -o extra/poll_echo extra/poll_echo.c
# Terminal 1: ./extra/poll_echo 9000
./bench 9000 8 20 50
# Terminal 1: Ctrl+C 후 ./select_echo 9000
./bench 9000 8 20 50
```

두 서버 모두 8개 연결이 각자 20회 왕복하고 한 번에 50ms씩 쉰다. 대기 시간이 겹치면 전체 시간은 약 1초다. poll에는 fd_set의 번호 제한이 없다. 이 구현은 수신 대기 소켓을 포함해 4,096칸을 사용한다. 두 Echo 서버의 쓰기는 블로킹 방식이므로 상대가 읽지 않으면 다른 연결도 지연될 수 있다.

### 3단계: kvd를 실행하고 명령 보내기

```bash
# Terminal 1
./kvd 9000
# Terminal 2
printf 'SET cart:7 3 items\n' | nc -q1 127.0.0.1 9000
printf 'GET cart:7\n' | nc -q1 127.0.0.1 9000
ps -L -o pid,nlwp,cmd -p $(pgrep -x -u "$USER" kvd)
```

확인: 서버는 `kvd on port 9000 (level triggered)`를 출력한다. `SET`에 `OK`, 다른 연결의 `GET cart:7`에 `VALUE 3 items`가 돌아오므로 값은 연결이 아니라 서버 Process의 메모리에 있다. kvd의 `NLWP`는 1이다.

### 3단계 (계속): 잘못된 명령과 없는 Key 보내기

```bash
printf 'SET a\nPUT a 1\nGET nothing\nset b 2\nGET b\n' |
  nc -q1 127.0.0.1 9000
```

확인: 인자가 모자란 `SET a`와 없는 명령 `PUT a 1`에는 `ERROR usage: SET k v | GET k | DEL k | PING`이, 없는 Key에는 `NOT_FOUND`가 돌아온다. 소문자 `set b 2`도 `OK`이고 `GET b`는 `VALUE 2`다(명령 이름은 대소문자를 가리지 않는다).

### 4단계: 나뉘어 온 명령과 동시 연결 확인하기

```bash
(printf 'SET ci'; sleep 0.3; printf 'ty seoul\nGET city\n') |
  nc -q1 127.0.0.1 9000
# 터미널 2에서 연결을 열고 SET a 1을 입력한다.
nc 127.0.0.1 9000
# OK를 받은 후 터미널 3에서 실행한다.
printf 'SET b 2\nGET a\nGET b\n' | nc -q1 127.0.0.1 9000
```

첫 예시의 응답은 `OK`와 `VALUE seoul`이다. 쓰기를 두 번 해도 TCP에서 읽기 횟수는 달라질 수 있다. 두 번째 예시에서 터미널 3은 `OK`, `VALUE 1`, `VALUE 2`를 받는다. 터미널 2에서 `GET a`로 `VALUE 1`을 확인하고 Ctrl+D로 입력을 끝낸다.

kvd는 개행 앞에 최대 1,022바이트를 허용한다. 개행 전에 1,023바이트가 쌓이거나 NUL 문자가 들어오면 연결을 종료한다. 연결당 출력 버퍼는 16 KiB다. 공간이 부족하면 연결을 종료하고, 소켓이 일부만 받아 주면 남은 응답을 보관하고 EPOLLOUT 알림을 기다린다. `./kvd -e 9000`은 연결 소켓에만 ET를 적용한다.

### 5단계. 스레드와 문맥 전환 비교

```bash
# 터미널 1에서 앞 서버를 끝내고 ./echo_thread 9000 실행
# 터미널 2
./bench 9000 8 40 50 &
sleep 0.5; ./ctxsw.sh echo_thread
wait "$!"
# 터미널 1에서 Ctrl+C 후 ./kvd 9000 실행
# 터미널 2
./bench 9000 8 40 50 &
sleep 0.5; ./ctxsw.sh kvd
wait "$!"
```

본인 계정에서 같은 이름의 서버 하나만 실행한다. 연결 8개를 모두 처리 중이면 echo_thread는 메인 포함 스레드 9개, kvd는 1개다. RSS의 단위는 KiB다. 문맥 전환 값은 관측 시점에 남아 있는 각 스레드의 누적 횟수를 더한 값이다. 측정 중 종료된 스레드는 집계에서 빠질 수 있다.

`ulimit -Sn`으로 현재 셸의 한도를 확인한다. 한도가 64인 경우를 가정하면 표준 입출력과 오류, 수신 대기 소켓, epoll 인스턴스, 예비 fd에 6개가 필요하다. 그 외에 열린 파일이 없다면 최대 58개를 추가 연결에 쓸 수 있다. kvd는 fd 번호 4,096 미만의 연결만 등록한다.

### 6단계: strace -c로 kvd의 System Call 세기

```bash
# 터미널 1에서 이전 서버를 끝낸 뒤 실행
strace -c -f -o kvd.strace ./kvd 9000
# 터미널 2에서 서버가 준비된 뒤 실행
./bench 9000 10 20 0
# 측정이 끝나면 터미널 1에서 Ctrl+C로 종료한 뒤 실행
head -9 kvd.strace
```

추적을 허용한 실습 VM에서 본인 서버만 관찰한다. 요청 200건을 처리할 때 read와 write 횟수는 데이터 분할과 로그 출력 등에 따라 달라진다. 연결 10개가 모두 정상적으로 등록·해제되고 관심 이벤트 변경이 없으면 수신 대기 소켓 등록까지 epoll_ctl은 21회다. 같은 방법으로 `./echo_thread 9000`을 사용하면 `thr.strace`라는 별도 파일에 요약을 저장해 비교할 수 있다.

### 7단계 미션: 저장된 Key 수를 돌려주는 COUNT

`kvd.c`를 복사해 `kvd_count.c`를 만들고, 저장된 Key 수를 세다가 `COUNT` 명령에 `COUNT n`으로 답하게 한다.

- 전역 변수 `nkeys`를 추가하고, 새 Key 저장에 성공하면 1 늘리고 삭제에 성공하면 1 줄인다. 같은 Key를 다시 SET하거나 없는 Key를 DEL하면 그대로 둔다.
- usage 문구에 `COUNT`를 추가한다. Thread가 하나뿐이므로 이 변수에는 Lock이 필요 없다.
- `make kvd_count`로 빌드하고 앞 서버를 종료한 뒤 `./kvd_count 9000`을 실행한다. 새 서버에 nc로 `COUNT`, `SET a 1`, `SET b 2`, `SET a 3`, `COUNT`, `DEL b`, `COUNT`, `DEL zz`, `COUNT`를 한 줄씩 보내 `COUNT 0`, `OK`, `OK`, `OK`, `COUNT 2`, `DELETED`, `COUNT 1`, `NOT_FOUND`, `COUNT 1`이 돌아오면 성공이다.

## 이론 장의 실험 (extra/)

이론 슬라이드는 `~/ch06`에서 `./nb`, `./fdset`처럼 실행한다. 1단계의 `make`가 두 프로그램을 함께 빌드한다. `poll_echo`는 2단계 (계속)에서 직접 빌드한다.

### Non-blocking Socket: 기다리지 않고 EAGAIN

```bash
./nb
```

확인: Non-blocking read는 곧바로 `n=-1 errno=EAGAIN`을 돌려주고, Blocking read는 자식이 1초 뒤 쓸 때까지 약 1001 ms 동안 멈춘다.

### select의 한계: fd 1024부터는 넣을 수 없다

```bash
./fdset
```

FD_SETSIZE가 1,024인 환경에서 1,023은 범위 안이고 1,024와 1,102는 범위 밖이다. 예시 번호의 범위만 검사한다.

## 자주 만나는 오류

서버가 응답하지 않으면 먼저 ET에서 끝까지 읽었는지, 그다음 fd 한도에 걸렸는지를 확인한다.

| 메시지·증상 (일부) | 원인 | 해결 |
|---|---|---|
| `accept: Too many open files` | fd 한도(`ulimit -n`)에 닿음 | fd 누수와 연결 수 확인 |
| ET에서 응답이 오지 않음 (left 6 bytes) | EAGAIN까지 읽지 않음 | read를 반복, LT로 시험 |
| `ptrace(…): Operation not permitted` | 실행 중 Process에 붙기 제한 | 허용된 실습 예시 확인 |
| `bind/listen: Address already in use` | 앞 단계 서버가 실행 중 | 본인 서버만 종료 후 재시작 |
| `ERROR usage: SET k v \| …` | 명령 형식이 틀림 | SET은 Key와 값 둘 다 |
| `socket: Too many open files` (bench) | bench 쪽 fd 한도 초과 | 클라이언트 수를 줄임 |
