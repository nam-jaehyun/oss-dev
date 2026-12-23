# 5강 동시성 서버: 네 가지 서버 구조와 Race Condition

5강 「동시성 서버: Process, Thread, Lock」의 "따라 해 보기" 실행 순서다. 클라이언트가 1개에서 8개로 늘자 전체 시간이 약 8배가 된 4강의 Echo 서버를 출발점으로, 같은 부하를 반복 서버, fork 서버, Thread 서버, Thread Pool 서버에 걸어 시간과 실행 흐름을 비교한다. 그 전에 공유 변수 하나를 여러 Thread가 늘릴 때의 Race Condition과 Lock별 비용을 확인하고, 마지막에는 Deadlock에 걸린 Process를 gdb로 들여다본다.

## 필요한 것

| 항목 | 값 |
|---|---|
| 서버 | 실습 VM (Ubuntu 24.04), 4 vCPU, 프롬프트 `student@ossw` |
| 도구 | gcc 13.3 (`-pthread`, `-fsanitize=thread`), make, ps, gdb (7단계), timeout |
| Terminal | 두 개. 서버는 Terminal 1, bench와 ps는 Terminal 2 |
| 포트 | 9000 |

모든 통신은 본인 전용 실습 VM의 루프백 주소 `127.0.0.1`에서만 진행한다. 서버의 바인딩 설정과 포트가 맞는지 확인한다. 시간 측정값은 코어 수와 부하에 따라 달라진다. 4 vCPU가 아니면 Thread 수와 시간의 관계가 슬라이드와 다르게 나올 수 있다.

## 이 폴더의 파일

| 파일 | 쓰는 단계 | 내용 |
|---|---|---|
| `Makefile` | 1 | `echo_server`, `echo_client`, `echo_fork`, `echo_thread`, `echo_pool`, `counter`, `bench`와 이론 장의 실험 프로그램(`extra/`, `EXTRAS` 변수)을 `-Wall -O2 -pthread`로 빌드한다 |
| `counter.c` | 1, 2 | 여러 Thread가 공유 변수 하나를 늘린다. `./counter none\|mutex\|spin\|atomic [threads] [loops]` (기본 4, 1000000) |
| `bench.c` | 3~6, 미션 | 클라이언트 C개가 동시에 접속해 각각 R번 왕복하는 시간을 잰다. `./bench port clients rounds [hold_ms]` |
| `common.h` | 1 | 듣는 Socket 만들기와 Echo 처리. fork, Thread, Pool 서버가 함께 쓴다 |
| `echo_server.c` | 3 | 한 번에 클라이언트 하나를 받는 반복 서버 (기준선) |
| `echo_client.c` | 1 | 4강과 같은 Echo 클라이언트 |
| `echo_fork.c` | 4 | 연결마다 `fork()`로 자식 Process를 만든다. 자식은 처리하는 fd를 출력한다 |
| `echo_thread.c` | 5 | 연결마다 Thread를 만든다. Thread는 처리하는 fd를 출력한다 |
| `echo_pool.c` | 6, 미션 | Worker Thread를 미리 만들고 연결을 Queue로 나눠 준다. `./echo_pool [port] [workers]` (기본 9000, 4) |
| `extra/argbug.c` | 이론 | "Thread에 반복 변수의 주소를 넘기면". `./argbug addr\|value` |
| `extra/share.c` | 이론 | "fork는 복사하고 Thread는 공유한다". 자식과 Thread가 전역 변수를 바꿨을 때 부모가 보는 값 |
| `extra/deadlock.c` | 이론, 7 | "Deadlock: 서로의 Lock을 기다리는 두 Thread". `./deadlock cross\|ordered`. 7단계에서 `-g`로 빌드해 gdb로 본다 |
| `extra/cs.c` | 이론 | "Critical Section은 짧게". `./cs wide\|narrow`로 Lock 안팎의 느린 일 비교 |

## 실행 순서

홈에서 시작한다. `~/ch05`가 이미 있으면 새 이름을 정해 이후 경로에도 적용한다. 준비 후 두 터미널 모두 새 복사본에서 진행한다. 서버는 Terminal 1, bench와 ps는 Terminal 2에서 실행하고, 다음 서버를 띄우기 전에 앞 서버를 Ctrl+C로 끝낸다.

### 준비: 실습 파일 받기

```bash
git clone https://github.com/nam-jaehyun/oss-dev
# 이미 받아 두었다면 clone 대신 git -C ~/oss-dev pull --ff-only
cp -r ~/oss-dev/ch05-concurrent-server ~/ch05
cd ~/ch05 && ls
```

기존 저장소는 로컬 변경이 없는지 확인하고 clone 대신 위 주석의 명령으로 갱신한다.

### 1단계: 빌드하고 Race Condition 확인하기

```bash
make
nproc
./counter none 1
./counter none
./counter none
```

확인: Thread 1개는 `expected 1000000, got 1000000`으로 정확하다. `none`은 여러 스레드로 실행할 때 데이터 경쟁이 발생하는 오류 예제다. C에서 동작이 정의되지 않으므로 `got 1112295`, `got 1065520` 등은 예시일 뿐이다. 예상값이 나와도 동기화가 필요한 코드다.

### 2단계: Lock을 바꿔 가며 정확성과 시간 비교하기

```bash
./counter mutex
./counter spin
./counter atomic
./counter none 8; ./counter mutex 8; ./counter spin 8
```

확인: mutex, spin, atomic 모두 `got 4000000`으로 정확하고, 이 예에서는 atomic이 가장 짧다(각각 289, 436, 134ms). Thread 8개에서는 spin(1515 ms)이 mutex(538 ms)의 약 2.8배다. 스레드마다 100만 번씩 증가시키므로 8개일 때는 4개일 때보다 총 연산 수도 두 배다. 순위와 시간은 환경에 따라 달라진다.

### 2단계 (계속): ThreadSanitizer로 Race 위치 찾기

```bash
gcc -fsanitize=thread -g -O1 -o counter_tsan counter.c -pthread
./counter_tsan none 2 1000
./counter_tsan mutex 2 1000
```

진단 예시에서 `none`은 `WARNING: ThreadSanitizer: data race`와 함께 `counter.c:20`(counter++)과 전역 변수 `counter`를 가리킨다. `mutex`는 경고 없이 `expected 2000, got 2000`으로 끝난다. 도구가 시작되지 않는 환경에서는 29쪽 진단 예시를 활용한다. 경고가 없는 한 번의 실행만으로 데이터 경쟁이 없다고 단정하지 않는다.

### 3단계: 반복 서버로 기준선 재기

```bash
# Terminal 1
./echo_server 9000
# Terminal 2
./bench 9000 1 20 50
./bench 9000 8 20 50
```

확인: 클라이언트 하나는 20번 왕복하며 왕복마다 50ms를 쉬어 약 1초(`1014 ms`)가 걸리고, 8개는 약 8초(`8100 ms`)가 걸린다. 이 서버는 연결을 하나씩 처리한다. 50ms는 클라이언트가 응답을 받은 뒤 쉬는 시간이다. 연결 또는 응답 확인에 실패한 실행은 시간 비교에서 제외한다.

### 4단계: fork 서버의 자식 Process 확인하기

4~6단계의 17833, 17870, 18005는 예시다. 각 서버가 출력한 PID로 바꾼다. 4~5단계에서는 연결이 유지되는 약 2초 안에 ps를 실행한다. 측정이 겹치지 않도록 첫 실행이 끝난 뒤 다음 실행을 시작한다.

```bash
# Terminal 1: ./echo_fork 9000
./bench 9000 3 40 50 &
ps -o pid,ppid,stat,cmd --ppid 17833
wait "$!" && ./bench 9000 8 20 50
```

확인: `ps --ppid`에 부모 PID를 PPID로 가진 자식 셋이 보인다. 8개 bench는 약 1초다. 이 출력 예시에서 자식들은 모두 `handles fd 4`를 출력한다. 부모가 매번 `close(cfd)`로 4번을 비우기 때문이며, fd 표가 Process마다 따로라 서로 다른 연결을 가리킨다. PID는 실행마다 다르다.

### 5단계: Thread 서버의 Thread 확인하기

```bash
# Terminal 1: ./echo_thread 9000
./bench 9000 3 40 50 &
ps -L -o pid,lwp,nlwp,cmd -p 17870
wait "$!" && ./bench 9000 8 20 50
```

확인: PID는 하나인데 LWP가 넷(`NLWP 4`)이다. 메인 Thread와 연결 Thread 셋이며, 이들은 fd 4, 5, 6처럼 fd 표 하나를 나눠 쓴다. 8개 bench는 약 1초다.

### 6단계: Thread Pool의 Worker 수와 시간 비교하기

```bash
# Terminal 1: ./echo_pool 9000 4
ps -L -o pid,lwp,nlwp,cmd -p 18005 | head -3
./bench 9000 4 20 50; ./bench 9000 8 20 50
./bench 9000 16 20 50
# Terminal 1을 Ctrl+C로 끝내고 ./echo_pool 9000 16
./bench 9000 16 20 50
```

확인: `NLWP 5`는 메인 Thread 하나와 Worker 넷이다. Worker 4개에서 클라이언트 4, 8, 16개는 약 1, 2, 4초가 걸리고, Worker를 16개로 늘리면 16개도 약 1초다. Pool 크기가 동시 처리 수의 상한이다.

### 7단계: 멈춘 Process를 gdb로 들여다보기

본인 실습 프로그램을 gdb 안에서 실행한다.

```bash
gcc -g -O0 -o deadlock_g extra/deadlock.c -pthread
gdb -q --args ./deadlock_g cross
```

gdb 프롬프트에서 다음 두 명령을 입력한다.

```text
set disable-randomization off
run
```

두 스레드가 멈추면 Ctrl+C로 일시 정지하고 `thread apply all bt`로 호출 스택을 확인한다. 예시에서 t1은 `deadlock.c:17`에서 b를, t2는 `deadlock.c:31`에서 a를 기다린다. 스레드 번호는 달라질 수 있다. `quit`으로 세션을 마친 뒤 `./deadlock ordered`에서 잠금 순서를 통일한 결과와 비교한다.

### 8단계 미션: 처리를 시작한 연결 수를 세는 Pool 서버

`echo_pool.c`를 새 파일 `pool_count.c`로 복사한다. 모든 Worker가 함께 쓰는 연결 수를 Mutex로 보호해 늘리고, 로그에 total로 출력하는 `pool_count`를 만든다.

- 전역 변수 `served`와 전용 Mutex를 추가하고, Worker가 연결을 꺼낸 뒤 전용 Mutex를 잡고 1 늘린 다음 그 값을 지역 변수에 복사한다. 잠금을 푼 뒤 지역 변수로 출력하고 `fflush(stdout)`을 호출한다.
- 출력은 `worker … handles fd … (total N)` 꼴로 하고, Makefile의 `PROGS`와 `common.h` 의존 대상에 `pool_count`를 추가한다. `make pool_count`로 빌드한다. 앞 서버를 종료하고 새 로그 파일을 사용해 `./pool_count 9000 4 > pc.log`로 실행한다.
- 다른 터미널에서 `./bench 9000 16 20 50`을 한 번 실행한다. `tail -3 pc.log`는 마지막 세 줄만 보여 준다. 아래 명령으로 전체 번호를 정렬해 1~16이 각각 한 번씩 나오는지 확인한다. 출력 순서는 달라질 수 있다. 코드에서도 모든 공유 카운터 접근이 같은 잠금으로 보호되는지 확인한다.

```bash
awk '/\(total / {sub(/\)$/, "", $NF); print $NF}' pc.log | sort -n | uniq -c
```

## 이론 장의 실험 (extra/)

이론 슬라이드는 `~/ch05`에서 `./argbug`처럼 실행한다. 1단계의 `make`가 `argbug`, `share`, `deadlock`, `cs`를 함께 빌드한다.

### Thread에 반복 변수의 주소를 넘기면

```bash
./argbug addr
./argbug value
```

확인: `addr`은 같은 반복 변수에 대한 데이터 경쟁이 있어 출력값을 보장할 수 없다. `value`는 0~3이 순서 없이 나온다.

### fork는 복사하고 Thread는 공유한다

```bash
./share
```

확인: 자식이 `g=50`으로 바꿔도 부모는 `g=1`이고, Thread가 `g=100`으로 바꾸면 부모도 100을 본다. 지역 변수의 주소는 Thread마다 다르다(주소 값은 실행마다 다르다).

### Deadlock: 서로의 Lock을 기다리는 두 Thread

```bash
timeout 3 \
  ./deadlock cross
echo "exit=$?"
timeout 3 \
  ./deadlock ordered
```

확인: `cross`에서 교착 상태가 발생하면 3초 뒤 시간 초과로 `exit=124`가 나온다. 시간 초과만으로 교착을 확정할 수는 없다. `ordered`는 `done`까지 출력한다.

### Critical Section은 짧게: 느린 일은 Lock 밖으로

```bash
./cs wide
./cs narrow
```

확인: 둘 다 `counter=400`인데 `wide`는 약 400ms, `narrow`는 약 100ms다.

## 자주 만나는 오류

값이 맞다가 틀리다가 하면 Race Condition을, 시간이 갑자기 늘면 Lock 경쟁이나 Pool 크기를 먼저 의심한다.

| 메시지·증상 (일부) | 원인 | 해결 |
|---|---|---|
| `bind/listen: Address already in use` | 앞 단계 서버가 아직 실행 중 | 본인 서버를 Ctrl+C로 끝내고 다시 실행 |
| `connect: Connection refused` (bench) | 서버를 띄우지 않음 | Terminal 1에서 서버 먼저 |
| `got 1112295`처럼 값이 모자람 | 보호 없는 공유 변수 | Mutex나 Atomic 사용 |
| `[sleep] <defunct>` (STAT Z) | 부모가 자식을 거두지 않음 | SIGCHLD에서 waitpid |
| Pool 서버만 시간이 배로 늘어남 | Worker 수보다 연결이 많음 | Worker 수를 측정으로 조정 |
| `usage: ./counter none\|mutex\|…` | 모드 인자를 빠뜨림 | `./counter mutex`처럼 실행 |
