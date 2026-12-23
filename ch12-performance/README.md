# 12강 시스템 성능 분석: epoll kvd와 Thread Pool kvd의 병목 찾기

요청마다 계산을 반복하는 횟수와 Worker 수를 바꾸며 두 서버의 처리량과 지연 시간을 비교한다. CPU, 메모리, 디스크, 네트워크의 사용률과 포화 단서, 오류를 구분해 병목 가설을 세운다.

## 실습 환경

Ubuntu 24.04 개인 실습 VM에서 Bash, gcc 13, make, sysstat, procps, ss를 사용한다. 디스크 측정에는 fio 3.36과 직접 입출력이 가능한 파일 시스템이 필요하다. 예시는 4 vCPU 환경이며 하드웨어와 부하에 따라 숫자가 달라진다. 공유 서버나 운영 환경에서는 부하를 발생시키지 않는다. perf, 메모리 한도와 네트워크 조건은 제공된 예시로 분석한다.

## 이 폴더의 파일

| 파일 | 쓰는 단계 | 내용 |
|---|---|---|
| `Makefile` | 1 | `kvd`, `kvd_pool`, `kvload`를 `-Wall -O2 -pthread`로 빌드한다 |
| `kvd.c` | 2~6 | epoll Thread 하나로 처리하는 Key-Value 서버의 측정판. `./kvd [-c cost] [port]` (`-c`는 요청마다 반복할 계산 횟수, 기본 0, 포트 9000) |
| `kvd_pool.c` | 2, 3, 5, 6, 미션 | Worker Thread가 연결 하나씩 끝까지 맡는 Thread Pool 판. 같은 명령, 표는 Mutex 하나로 보호. `./kvd_pool [-c cost] [port] [workers]` (기본 0, 9000, 4) |
| `work.h` | 1 | 공통 입출력 함수와 스레드별로 계산 결과를 저장하는 `burn()` |
| `kvload.c` | 2~6, 미션 | 클라이언트 C개가 요청 R개씩 보내고(SET과 GET을 번갈아) 처리량과 p50, p99, max 지연 시간을 출력한다. `./kvload port clients requests` |
| `extra/memtouch.py` | 8 | MiB 단위 메모리를 잡고 모든 Page에 한 번씩 써서 실제로 쓰게 만든다 (`python memtouch.py MiB`) |
| `extra/Dockerfile.net` | 9 | `ubuntu:24.04`에 iproute2, iputils-ping, iperf3를 설치한 네트워크 측정용 Image |

## 실행 순서

서버는 각각 터미널 A와 B에서 전경으로 실행한다. C에서 부하와 관측 명령을 실행한다. 세 터미널 모두 같은 실습 복사본을 사용한다. 서버를 바꾸려면 해당 터미널에서 자신이 시작한 서버를 Ctrl+C로 중지하고 새 설정으로 실행한다. 포트나 PID가 예상과 다르면 측정을 멈추고 확인한다.

### 준비

배포된 `ch12-performance` 폴더를 홈의 새 폴더 `~/ch12`로 복사한다. 같은 이름이 있다면 새 이름을 정해 실습 내내 같은 복사본을 사용한다. 저장소를 이용할 때는 홈에서 `git clone https://github.com/nam-jaehyun/oss-dev`로 받거나 로컬 변경이 없는 기존 복제본에서 `git pull --ff-only`로 갱신한다. 수업과 같은 버전의 폴더를 복사한다.

### 1단계: 두 서버와 부하 도구 만들기

```bash
make
```

확인: `kvd`, `kvd_pool`, `kvload` 세 개가 `-pthread`로 빌드된다. 사용법은 각 소스 파일 첫 주석에 있다(`./kvd [-c cost] [port]`, `./kvd_pool [-c cost] [port] [workers]`, `./kvload port clients requests`).

### 2단계: 가벼운 요청

`ss -ltn`으로 9100과 9101이 비어 있는지 확인한다. A에서 `./kvd 9100`, B에서 `./kvd_pool 9101 4`를 실행한다. 두 서버의 시작 메시지에 표시되는 PID와 포트를 확인한다. 서버는 127.0.0.1에서만 연결을 받는다.

C에서 아래 명령을 실행한다. kvload는 9100 또는 9101에서 클라이언트 1~8개와 클라이언트당 요청 1~60,000건을 지원한다. SET과 GET은 각각 무작위 키를 고르므로 GET에 NOT_FOUND가 돌아올 수 있다.

```bash
for i in 1 2 3; do ./kvload 9100 4 40000 || break; done
for i in 1 2 3; do ./kvload 9101 4 40000 || break; done
```

요청별 지연은 전송 직전부터 한 줄의 응답을 받을 때까지 잰다. N개 표본을 오름차순으로 정렬한 뒤 0부터 센 floor(N×0.50), floor(N×0.99) 위치를 p50, p99로 읽는다. 이는 이 실습의 계산 관례이며 다른 관례와 비교할 경우 방법을 함께 기록한다. 전체 시간에는 스레드와 연결 준비도 포함된다. 한 번에 16만 건을 보낸다. 예시 처리량의 중앙값은 epoll 108,622 req/s, Pool 216,902 req/s다. 첫 실행과 반복 실행에서 테이블에 이미 있는 키의 수가 다를 수 있으므로 실행 순서도 함께 기록한다.

### 3단계: 계산이 많은 요청

A와 B에서 본인 서버를 중지하고 A에서 `./kvd -c 50000 9100`, B에서 `./kvd_pool -c 50000 9101 4`를 실행한다. 새 PID를 확인하고 C에서 다음을 실행한다.

```bash
for i in 1 2 3; do ./kvload 9100 4 5000 || break; done
for i in 1 2 3; do ./kvload 9101 4 5000 || break; done
```

한 번에 2만 건이다. 요청당 50,000회는 반복 횟수이며 실행 시간은 CPU에 따라 달라진다. 예시 처리량의 중앙값은 epoll 22,851 req/s, Pool 88,150 req/s로 약 3.86배다. 2단계와 비교하면 요청 수까지 다르므로 계산량의 영향만 분리하려면 cost 0에서도 같은 5,000건 조건을 적용한다.

### 4단계: epoll 서버의 CPU 관측

C에서 A의 시작 메시지에 나온 실제 PID를 입력한다. 부하가 끝나기 전에 관측한다. 추가 관측이 필요하면 앞선 부하가 끝난 뒤 같은 조건으로 다시 시작한다.

```bash
read -r -p 'epoll 서버 PID: ' ep
ps -p "$ep" -o pid,args
```

자신이 띄운 kvd와 일치하면 다음을 진행한다.

```bash
./kvload 9100 4 60000 &
load=$!
pidstat -u -p "$ep" 1 2
pidstat -t -p "$ep" 1 1
vmstat 1 4
mpstat -P ALL 1 1
wait "$load"
```

별도 관측 구간에서는 `top -b -d 1 -n 2 -o %CPU -u "$USER"`의 두 번째 화면과 `free -m`, `ss -tn`의 대기열도 확인한다. 스레드 한 개가 약 100%를 사용하면 논리 CPU 하나에 해당하는 처리 시간을 쓰는 셈이다. vmstat의 r에는 현재 실행 중인 태스크도 들어간다.

**perf 예시**에서 2초 동안 task-clock은 2,001.66 ms이고 문맥 교환은 8회다. CPU 약 한 개를 사용했다. 표본 중 main이 85.16%다. 최적화로 burn이 main에 포함될 수 있으므로 같은 요청 수에서 cost를 바꿔 가설을 확인한다.

### 5단계: Pool 서버의 스레드별 사용률

C에서 B의 실제 PID를 입력한 뒤 프로세스와 설정을 확인한다.

```bash
read -r -p 'Pool 서버 PID: ' pool
ps -p "$pool" -o pid,args
```

```bash
./kvload 9101 4 60000 &
load=$!
mpstat -P ALL 1 1
pidstat -t -p "$pool" 1 1
wait "$load"
```

부하가 끝난 시점의 표본은 비교에서 제외한다. 예시의 Worker 사용률은 92%, 91%, 92%, 92%로 합계 367%다. main은 연결을 받아 대기열에 넣는다. 같은 VM에서 부하 도구도 CPU를 사용한다.

### 6단계: 클라이언트 8개와 Worker 수 비교

먼저 Worker가 4개인 상태에서 C에서 실행한다.

```bash
for i in 1 2 3; do ./kvload 9101 8 5000 || break; done
```

B에서 본인 서버를 중지하고 `./kvd_pool -c 50000 9101 8`을 실행한다. 준비되면 C에서 Pool과 A의 epoll 서버를 각각 측정한다.

```bash
for i in 1 2 3; do ./kvload 9101 8 5000 || break; done
for i in 1 2 3; do ./kvload 9100 8 5000 || break; done
```

각 Worker는 연결을 끝까지 맡는다. 4개일 때 최대 지연이 265,598 μs라면 약 266 ms다. p99가 144 μs여도 일부 연결에서는 첫 요청이 오래 기다릴 수 있다. 처리량과 p50, p99, max를 함께 비교한다.

### 7단계: 디스크 읽기

개인 VM의 실습 파일 시스템에 512 MiB보다 넉넉한 여유 공간이 있는지 `df -h .`로 확인한다. 측정에는 새 임시 폴더 안의 일반 파일만 사용한다. 준비 명령이 실패하면 진행하지 않는다.

```bash
diskdir=$(mktemp -d ./disk.XXXXXXXX) &&
cd "$diskdir" &&
dd if=/dev/zero of=fio.dat bs=1M count=512 conv=excl,fdatasync
```

아래 세 명령은 같은 파일을 읽기 전용으로 사용한다. 직접 입출력을 지원하지 않으면 예시로 비교한다.

```bash
opts=(--filename=fio.dat --size=512M --direct=1 --ioengine=libaio --readonly)
opts+=(--runtime=8 --time_based)
fio "${opts[@]}" --name=seq --rw=read --bs=1M --iodepth=8
fio "${opts[@]}" --name=rand1 --rw=randread --bs=4k --iodepth=1
fio "${opts[@]}" --name=rand32 --rw=randread --bs=4k --iodepth=32
cd ..
```

임의 읽기를 측정할 때 다른 터미널에서 `iostat -y -x 1 2`로 해당 장치를 관측한다. 예시에서 4 KiB 임의 읽기의 초당 완료 건수는 2,216건에서 약 71,500건으로 늘었다. 평균 지연은 450.14 μs와 446.85 μs다. 대기열 깊이와 실제 평균 미완료 요청 수를 구분한다.

### 8단계: 컨테이너 메모리 결과 해석

memtouch.py가 300 MiB를 할당하고 페이지마다 접근하는 조건이다. 아래 값으로 메모리와 스왑의 합산 한도를 비교한다.

| 메모리 한도 | 합산 한도 | 허용 스왑 상한 | 결과 예 |
|---|---|---|---|
| 600 MiB | 600 MiB | 0 | 0.30초 |
| 200 MiB | 200 MiB | 0 | 메모리 부족으로 종료된 예, 코드 137 |
| 200 MiB | 600 MiB | 400 MiB | 4.06초 |

세 번째 조건은 호스트에 스왑 여유가 있는 경우다. 예시의 시간 비율은 4.06 ÷ 0.30 ≈ 13.5다. 종료 코드만으로 원인을 확정하지 말고 해당 컨테이너의 OOMKilled 상태와 같은 시간대의 메모리 지표를 함께 확인한다.

### 9단계: 네트워크 결과 해석

두 컨테이너 사이에서 5초씩 측정한 송신 측 결과 예다. 송신 방향의 추가 지연과 패킷 손실은 각각 별도로 적용한다.

| 조건 | 평균 ping RTT | TCP 처리량 | 재전송 |
|---|---|---|---|
| 기준 | 0.113 ms | 41.0 Gbit/s | 0회 |
| 50 ms 지연 추가 | 60.2 ms | 563 Mbit/s | 4회 |
| 손실률 2% | 0.094 ms | 5.32 Gbit/s | 46,838회 |

기준값을 41,000 Mbit/s로 환산한다. 지연 조건은 기준의 약 1.37%, 손실 조건은 약 13.0%다. 재전송 횟수와 패킷 손실률은 서로 다른 지표다.

### USE 판정

epoll 서버에 cost 50000 부하를 보낸 예다. 관측한 값과 가설을 구분한다.

| 자원 | 사용률 단서 | 포화 단서 | 오류 | 해석 |
|---|---|---|---|---|
| 전체 CPU | 약 29% | r 1~2, 4 vCPU | 미확인 | 전체에 여유 |
| kvd | 한 스레드 약 100% | 실행 대기 약 0% | 미확인 | 단일 스레드의 처리 한계 의심 |
| 메모리 | available 약 7 GiB | si와 so 0 | 미확인 | 압박 단서 적음 |
| 디스크 | vda 입출력 0 | aqu-sz 0 | 미확인 | 이 구간에 입출력 없음 |
| 네트워크 | 루프백 사용 | 대기열 미측정 | 미확인 | 판단 보류 |

### 10단계 미션: Worker 2개의 USE 판정

B에서 본인 서버를 중지하고 `./kvd_pool -c 50000 9101 2`를 실행한다. C에서 `./kvload 9101 4 5000`을 세 번 실행하고 3단계의 Worker 4개와 비교한다. 새 PID를 사용해 5단계의 긴 부하에서 스레드별 CPU도 관측한다.

예시에서 처리량은 약 36,000 req/s, 최대 지연은 약 277 ms다. 전체 idle이 약 52%이고 Worker가 각각 약 84%를 사용했다면 연결의 대기와 Worker 수의 관계를 살펴본다. 본인이 실행한 서버는 각 터미널에서 Ctrl+C로 중지한다.

### 측정이 예상과 다를 때

- 접속이 거절되면 서버의 시작 메시지와 포트 번호를 확인한다.
- 이미 사용 중인 포트라면 점유 주체를 확인하고 다른 서비스에 부하를 보내지 않는다.
- pidstat에 대상이 없으면 서버가 실행 중인지, 재시작으로 PID가 달라졌는지 확인한다.
- 실행 간 차이가 크면 다른 작업의 영향과 부하 구간을 확인하고 세 값을 모두 비교한다.
