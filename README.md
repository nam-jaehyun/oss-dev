# oss-dev

「오픈소스SW개발」 강의의 "따라 해 보기" 실습 파일 저장소입니다. 슬라이드에는 명령, 바꾸는 부분, 확인할 출력만 싣고, 강의마다 쓰는 소스 파일, 설정 파일, 스크립트와 실행 순서는 이 저장소에 둡니다. 실습은 모두 Ubuntu 24.04 VM 한 대에서 하며, 1~3강은 개발 도구와 텍스트 처리, 4강부터는 한 학기 동안 키우는 예제 서버 kvd를 다룹니다.

kvd는 클라이언트가 보낸 명령으로 Key와 값을 저장하고 돌려주는 작은 Key-Value 서버입니다. 4강에서 받은 줄을 그대로 돌려주는 C TCP Echo 서버로 시작해, 동시성 서버와 epoll Event Loop를 거쳐 REST API, gRPC와 WebSocket으로 바뀌고, 값을 MySQL과 MongoDB에 저장한 뒤 Redis Cache를 앞에 두고, 변경을 Kafka 이벤트로 남깁니다. 마지막에는 성능을 측정해 병목을 찾고, Jenkins Pipeline이 변경을 감지해 테스트, 정적 분석, 부하 측정을 실행하게 합니다. 2~3강은 가상 쇼핑몰 웹 서버의 접속 로그 `access.log`로 장애의 흔적을 찾습니다.

실습 VM의 홈 디렉터리에서 처음 한 번 받아 `~/oss-dev`에 둡니다. 배포본이 있으면 그 폴더를 사용하고, 수업과 같은 버전인지 확인합니다.

```bash
cd ~
git clone https://github.com/nam-jaehyun/oss-dev
```

강의마다 새 경로 `~/chNN`에 그 주의 폴더를 복사해 실습합니다. 기존 강의의 폴더가 있다면 별도 실습 VM이나 다른 경로를 사용하고 이후 명령에서도 경로를 맞춥니다. 파일을 고쳐도 저장소는 그대로 남고, 다음 주에는 `git -C ~/oss-dev pull --ff-only`로 새 파일을 받습니다.

```bash
cp -r ~/oss-dev/ch04-socket-basics ~/ch04 && cd ~/ch04
```

1강만은 2단계에서 저장소를 처음 받고, 복사한 `~/ch01`을 로컬 Git 저장소로 만들어 Commit합니다(원격으로 push하지는 않습니다).

## 강의별 폴더

| 폴더 | 강의 | 내용 | 환경 |
|---|---|---|---|
| [ch01-dev-environment](ch01-dev-environment/) | 1강 오픈소스 개발 환경 | 도구 버전 확인, make로 빌드한 `stats.c`의 버그를 gdb로 찾아 고치기, venv와 `requirements.txt`로 설치 목록 재현과 라이선스 확인, 파일을 나눈 판의 패턴 규칙 빌드, `.gitignore`와 Commit, 새 폴더에 clone해 다시 빌드 | Ubuntu 24.04 VM |
| [ch02-regex-text](ch02-regex-text/) | 2강 정규표현식과 텍스트 처리 | 가상 접속 로그 2,000줄로 장애의 세 질문(언제부터, 무엇이, 누가)에 답하기: grep으로 오류 줄 세기, sort와 uniq로 IP 순위, awk로 상태 코드와 시간대 집계, sed로 설정 파일 고치기, awk와 xargs로 시간대별 분할과 압축 | Ubuntu 24.04 VM |
| [ch03-shell-script](ch03-shell-script/) | 3강 Shell Script 프로그래밍 | 실행 권한, 인자 검사와 종료 상태(`logreport.sh`), for와 while read, bash -x와 shellcheck로 `buggy.sh` 고치기, case 문 계산기, cron 주기 해석과 보고서 수동 실행, 미션 `resource.sh` | Ubuntu 24.04 VM |
| [ch04-socket-basics](ch04-socket-basics/) | 4강 소켓 프로그래밍 기초 | C로 만든 TCP Echo 서버와 클라이언트, Byte Order, ss로 본 LISTEN과 TIME-WAIT, tcpdump로 본 3-way Handshake, accept되지 않은 두 번째 연결, bind 실패와 Connection refused, UDP와 Timeout, 미션 대문자 서버 | Ubuntu 24.04 VM |
| [ch05-concurrent-server](ch05-concurrent-server/) | 5강 동시성 서버: Process, Thread, Lock | Race Condition과 Lock 비교(Mutex, Spinlock, Atomic), ThreadSanitizer, 반복 서버, fork 서버, Thread 서버, Thread Pool에 같은 부하를 건 시간 비교, gdb로 본 Deadlock, 미션 연결 수를 세는 Pool 서버 | Ubuntu 24.04 VM (4 vCPU) |
| [ch06-io-multiplexing](ch06-io-multiplexing/) | 6강 I/O 멀티플렉싱과 Key-Value 서버 | Level Triggered와 Edge Triggered, select와 poll Echo 서버, epoll kvd의 `SET`·`GET`·`DEL`과 나뉘어 온 명령, 연결 8개 실습과 1,000개 예시의 Thread 수와 Context Switch, fd 한도, strace -c, 미션 `COUNT` 명령 | Ubuntu 24.04 VM |
| [ch07-rest-api](ch07-rest-api/) | 7강 REST API | Flask로 만든 kvd REST 서버, PUT·GET·DELETE·POST와 상태 코드(200, 201, 204, 404, 409), limit과 offset, curl -v로 본 HTTP 메시지, requests 클라이언트, pytest, Gunicorn Worker 두 개와 Process 메모리의 상태, 미션 prefix와 sort | Ubuntu 24.04 VM |
| [ch08-grpc-websocket](ch08-grpc-websocket/) | 8강 gRPC와 WebSocket | protoc로 만든 kvd gRPC 서비스, Protocol Buffers 바이트, Unary RPC와 Watch(Server Streaming), HTTP/2 Stream 예시 분석, Deadline과 UNAVAILABLE, WebSocket 채팅과 HTTP Upgrade(101, 426), 미션 Keys RPC | Ubuntu 24.04 VM |
| [ch09-sql-nosql](ch09-sql-nosql/) | 9강 SQL과 NoSQL | MySQL과 MongoDB Container, kvd 명령을 SQL로, JOIN과 Index, SQL Injection과 Placeholder, Transaction의 Commit과 Rollback, Commit 누락, Row Lock, MongoDB Document와 Index, mysqldump 백업과 별도 컨테이너 복원, 미션 aggregate | Ubuntu 24.04 VM, Docker (mysql 8.4, mongo 8.0) |
| [ch10-redis](ch10-redis/) | 10강 Redis: 자료구조와 Cache | AOF를 켠 Redis와 MySQL Container, redis-cli와 다섯 가지 자료구조, MySQL 앞의 Cache-Aside와 Hit·Miss, Sorted Set 순위표, SET NX EX 분산 Lock과 TTL, Pipeline, 별도 서버의 maxmemory와 Eviction, 미션 요청 횟수 제한 | Ubuntu 24.04 VM, Docker (redis 8, mysql 8.4) |
| [ch11-kafka](ch11-kafka/) | 11강 메시지 큐와 Kafka | ZeroMQ PUSH/PULL과 PUB/SUB, KRaft 모드 Kafka, Key와 Partition, get()과 Callback, Offset commit과 비정상 종료 뒤의 재처리, Consumer Group, kvd REST 서버의 이벤트 발행과 기록 확인, Offset 되돌리기, Retention과 Segment 파일, 미션 통계 Consumer Group | Ubuntu 24.04 VM, Docker (apache/kafka 4.1.1) |
| [ch12-performance](ch12-performance/) | 12강 시스템 성능 분석 | epoll kvd와 Thread Pool kvd의 처리량과 지연(p50, p99), pidstat·mpstat 관측과 perf 결과 해석, Worker보다 많은 클라이언트, fio로 잰 디스크, 메모리 한도와 스왑·네트워크 결과 해석, USE 표, 미션 Worker 2개 판정 | Ubuntu 24.04 VM (4 vCPU) |
| [ch13-cicd-jenkins](ch13-cicd-jenkins/) | 13강 CI/CD Pipeline과 Jenkins | Docker Compose로 띄운 Jenkins와 SonarQube, bare 저장소에 push한 kvd REST API, Jenkinsfile의 다섯 Stage(Build, Test, SonarQube Analysis, Quality Gate, Load Test), 첫 빌드 오류 예시와 모듈 경로 설정, polling 자동 빌드, Coverage가 떨어진 변경을 멈추는 Quality Gate, pre-push Hook, 미션 테스트로 Gate 통과 | Ubuntu 24.04 VM (메모리 8GB), Docker Compose |

## 예제 서버 kvd

| 폴더 | kvd의 단계 | 기술 | 포트 |
|---|---|---|---|
| ch04 | 받은 줄을 그대로 돌려주는 TCP Echo 서버 (`echo_server.c`) | C, Socket API | 9000 |
| ch05 | 여러 연결을 동시에 받는 Echo 서버: fork, Thread, Thread Pool (`echo_fork.c`, `echo_thread.c`, `echo_pool.c`) | C, pthread | 9000 |
| ch06 | Thread 하나의 Event Loop로 `SET`, `GET`, `DEL`, `PING`을 처리하는 kvd (`kvd.c`) | C, epoll, Hash Table | 9000 |
| ch07 | 같은 저장을 HTTP 자원 `/keys`로 제공하는 REST 서버 (`kvd_rest.py`) | Python, Flask, Gunicorn | 8000, 8001 |
| ch08 | `.proto`로 정의한 gRPC 서비스와 변경을 밀어 주는 Watch (`kvd.proto`, `kvd_grpc_server.py`) | gRPC, Protocol Buffers, WebSocket | 50051, 8765 |
| ch09 | 값을 MySQL `kv` 테이블과 MongoDB Document에 저장 (`sql_kv.py`, `mongo_kv.py`) | MySQL, MongoDB | 3307, 27017 |
| ch10 | MySQL 앞에 Redis Cache를 둔 Cache-Aside (`cache_aside.py`) | Redis, MySQL | 6379, 3307 |
| ch11 | PUT과 DELETE를 Kafka Topic `kvd-events`에 이벤트로 발행하는 REST 서버 (`kvd_rest_kafka.py`) | Kafka, Flask | 9092, 8000 |
| ch12 | 성능 측정판 epoll kvd와 Thread Pool kvd, 부하 도구 (`kvd.c`, `kvd_pool.c`, `kvload.c`) | C, epoll, pthread | 9100, 9101 |
| ch13 | Jenkins Pipeline이 빌드하는 kvd REST API (`kvd/`) | Flask, pytest, Jenkins, SonarQube | 8080, 9000 |

Key 예시 `user:1`, `cart:7`은 여러 강의에서 함께 씁니다. 2~3강의 `access.log`는 `gen_access_log.py`가 고정된 seed로 만드는 가상 로그이며, IP는 문서용 대역(192.0.2.0/24, 198.51.100.0/24, 203.0.113.0/24)만 씁니다.

## 실습 환경

- 운영체제는 Ubuntu 24.04 LTS입니다. 자기 컴퓨터의 Hypervisor(VirtualBox, VMware, UTM, Hyper-V 등)나 아무 Cloud의 VM 한 대를 만들어 씁니다.
- 슬라이드와 이 저장소의 예시는 사용자 `student`, Host 이름 `ossw`(프롬프트 `student@ossw`)를 기준으로 합니다.
- 권장 사양은 4 vCPU, 메모리 8GB입니다. 5강과 12강의 시간 측정은 4 vCPU 기준이고, 13강의 Jenkins와 SonarQube는 둘만으로 약 3 GiB를 사용하는 예입니다. 빌드에 필요한 여유 메모리도 확인합니다.
- 9강부터 Docker Engine을 씁니다. Docker 실행 권한이 있는 개인 실습 VM을 사용하며, 13강은 Compose Plugin(`docker compose`)도 필요합니다.
- Python 실습(7강 이후)은 실습 폴더마다 venv를 만들어 그 안에 Package를 설치합니다. Ubuntu 24.04는 시스템 Python에 pip 설치를 막습니다.

슬라이드의 "기준 환경"은 다음과 같습니다. 도구 버전에 따라 동작과 출력이 달라질 수 있습니다.

| 강의 | 기준 환경 |
|---|---|
| 1강 | Ubuntu 24.04, gcc 13.3, Python 3.12, Git 2.43 |
| 2강 | Ubuntu 24.04, GNU grep 3.11, GNU sed 4.9, GNU Awk 5.2 |
| 3강 | Ubuntu 24.04, GNU bash 5.2 |
| 4강 | Ubuntu 24.04, gcc 13.3, tcpdump, nc(netcat-openbsd) |
| 5강 | Ubuntu 24.04, gcc 13.3, 4 vCPU |
| 6강 | Ubuntu 24.04, gcc 13.3, strace, nc |
| 7강 | Ubuntu 24.04, Python 3.12, Flask 3.1, requests 2.32, pytest, Gunicorn |
| 8강 | Ubuntu 24.04, Python 3.12, grpcio 1.x, grpcio-tools 1.x, websockets 15.x |
| 9강 | Ubuntu 24.04, Python 3.12, MySQL 8.4, MongoDB 8.0, PyMySQL 1.1, pymongo 4.20 |
| 10강 | Ubuntu 24.04, Python 3.12, Redis 8.x, MySQL 8.4, redis-py 6.x, PyMySQL 1.1 |
| 11강 | Ubuntu 24.04, Python 3.12, Kafka 4.1 (KRaft), kafka-python 2.x, pyzmq 27 |
| 12강 | Ubuntu 24.04, gcc 13, 4 vCPU, sysstat 12.6, fio 3.36, iperf3 결과 예시 |
| 13강 | Ubuntu 24.04, 8 GiB 이상 권장, Docker Compose, Jenkins LTS, SonarQube Community Build |

## 주의

- 9·10강의 db.env는 개인 실습 VM용 예시입니다. 실제 서비스의 계정이나 데이터는 사용하지 않습니다.
- 실습 서비스의 호스트 포트는 127.0.0.1에 연결합니다. 실행 전 포트와 이름을 확인하고 충돌하면 중단합니다.
- 13강의 분석 토큰과 웹훅 서명용 비밀 값은 서로 다르게 설정합니다. 인증 정보가 화면 녹화, 로그, 커밋에 들어가지 않도록 합니다.
- Docker 사용 권한이 있는 계정으로는 신뢰할 수 있는 실습 파일만 사용합니다.
- PID, 커밋 해시와 응답 시간은 실행마다 달라집니다. 결과를 비교할 때 입력과 실행 환경을 함께 확인합니다.

## License

[MIT License](LICENSE)
