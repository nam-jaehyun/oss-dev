# 10강 Redis: kvd 앞에 Cache 두기

10강 「Redis: 자료구조와 Cache」의 "따라 해 보기" 실행 순서다. 9강에서 값을 MySQL에 저장한 kvd는 같은 Key를 읽을 때마다 데이터베이스까지 간다. Redis와 MySQL을 Docker Container로 띄우고, redis-cli와 redis-py로 다섯 가지 자료구조를 써 본 뒤, MySQL 앞에 Cache-Aside로 Redis를 두어 Hit와 Miss, 읽기 시간을 비교한다. 이어서 Sorted Set 순위표, SET NX EX로 만든 분산 Lock, Pipeline, maxmemory와 Eviction을 확인한다.

## 필요한 것

| 항목 | 값 |
|---|---|
| 서버 | 실습 VM (Ubuntu 24.04), 프롬프트 `student@ossw` |
| Docker | Docker Engine. 실습 계정이 `docker` 그룹에 있어야 한다 |
| Image | `redis:8` (Redis 8.x), `mysql:8.4` |
| Python | Python 3.12와 venv |
| Package | `requirements.txt`의 PyMySQL 1.1, cryptography, redis-py 6 |
| 포트 | Redis `127.0.0.1:6379`, MySQL `127.0.0.1:3307` |

## 이 폴더의 파일

| 파일 | 쓰는 단계 | 내용 |
|---|---|---|
| `db.env` | 3~8 | MySQL과 Redis 접속 정보(호스트, 포트, 계정 `kvd`, 비밀번호, DB 이름). 실습 VM 안에서만 쓰는 예시 값이다 |
| `common.py` | 4 | `db.env`를 읽어 MySQL 연결을 만든다 |
| `rconn.py` | 3~8 | `db.env`를 읽어 Redis 연결을 만든다(`decode_responses=True`로 bytes 대신 str) |
| `requirements.txt` | 3 | `PyMySQL==1.1.*`, `cryptography`, `redis==6.*` |
| `schema.sql`, `init_db.py` | 4 | 빈 실습 DB에 `kv` 테이블만 만든다 |
| `types_demo.py` | 3 | String, Hash, List, Set, Sorted Set을 하나씩 만들고 결과와 TYPE을 출력한다. 빈 논리 DB 1에서 실행한다 |
| `cache_aside.py` | 4 | MySQL `kv` 테이블 앞에 Redis Cache를 둔다. `seed N`, `get KEY`, `set KEY VALUE`(DB를 바꾸고 Cache를 무효화), `bench N` |
| `leaderboard.py` | 5 | 사용자 10,000명의 점수로 Sorted Set 순위표를 만든다(`random.seed(7)`로 점수 고정) |
| `lock_demo.py` | 6 | Process 4개가 재고 400에서 100번씩 1을 뺀다. `--nolock`이면 Lock 없이, 기본은 SET NX EX Lock |
| `extra/watch_demo.py` | 이론 | "MULTI, EXEC와 WATCH". WATCH한 Key를 다른 연결이 바꾸면 EXEC가 실패한다 |
| `extra/scan_demo.py` | 이론 | "KEYS 대신 SCAN". Key 20만 개에서 KEYS 한 번과 SCAN 여러 번의 시간을 비교한다 |
| `extra/lock_expire.py` | 6 | Lock을 쥔 채 TTL보다 오래 일하면 생기는 일 |
| `extra/pipeline.py` | 7 | SET 1만 번을 하나씩 보낼 때와 Pipeline으로 묶을 때의 시간을 잰다 |
| `extra/fill.py` | 8 | 1 KiB 값을 Key 5000개에 써서 maxmemory를 넘겨 본다 |

## 실행 순서

모든 단계는 `~/ch10`에서 실행한다. 2단계에서 만든 alias `rcli`를 이후 단계에서도 쓰므로 같은 Terminal에서 이어서 실행한다.

### 준비

배포된 `ch10-redis` 폴더를 홈의 새 폴더 `~/ch10`로 복사한다. 같은 이름이 있다면 새 이름을 정해 실습 내내 같은 복사본을 사용한다. 저장소를 이용할 때는 홈에서 `git clone https://github.com/nam-jaehyun/oss-dev`로 받거나 로컬 변경이 없는 기존 복제본에서 `git pull --ff-only`로 갱신한다. 수업과 같은 버전의 폴더를 복사한다.

### 1단계: Redis와 MySQL 컨테이너 띄우기

개인 실습 VM 안에서만 예시 계정과 새 컨테이너를 사용한다. `docker ps -a`와 `ss -ltn`으로 이름과 포트를 확인한다. 9강에서 본인이 만든 d9-mysql이 3307번을 사용 중이면 `docker stop d9-mysql`로 중지한다. 다른 서비스와 충돌하거나 생성에 실패하면 진행하지 않는다.

```bash
docker run -d --name d10-redis -p 127.0.0.1:6379:6379 \
  redis:8 redis-server --appendonly yes
docker run -d --name d10-mysql -p 127.0.0.1:3307:3306 \
  --env-file db.env -e MYSQL_RANDOM_ROOT_PASSWORD=yes \
  mysql:8.4
docker exec d10-redis redis-cli PING
docker exec d10-redis redis-cli CONFIG GET appendonly
```

Redis에서 `PONG`과 `appendonly`, `yes`를 확인한다. 기본 AOF 동기화 정책인 `everysec`에서는 장애 시 최근 약 1초의 쓰기가 유실될 수 있다. MySQL 초기화가 끝나면 아래 조회 결과가 1인지 확인한다. 초기화 중에는 잠시 기다린 뒤 조회만 다시 한다. 관리자 암호가 포함될 수 있는 컨테이너 로그는 공유하지 않는다.

```bash
docker exec -e MYSQL_PWD=kvdpw d10-mysql mysql -h127.0.0.1 -ukvd kvd -N -e "SELECT 1"
```

### 2단계: redis-cli로 명령 보내기

```bash
alias rcli='docker exec d10-redis redis-cli'
rcli SET user:1 kim
rcli SET session:abc user:1 EX 30
rcli TTL session:abc
rcli INCR page:views
rcli GET nothing
rcli LPUSH user:1 x
rcli TYPE user:1
```

확인: `SET`은 `OK`, `TTL session:abc`는 바로 조회하면 약 30초, `INCR page:views`는 1이다. 없는 Key의 `GET`은 빈 줄(nil, redis-py에서는 None)이고, String Key에 `LPUSH`를 하면 `WRONGTYPE Operation against a key holding the wrong kind of value`, `TYPE user:1`은 `string`이다. `docker exec -it`로 실행하면 redis-cli가 `(integer) 30`, `(nil)`처럼 형식을 붙여 보여 준다.

### 3단계: 다섯 가지 자료구조 써 보기

```bash
python3 -m venv .venv && . .venv/bin/activate
pip install -q -r requirements.txt
python types_demo.py
```

확인: Hash의 `points`가 문자열 `'7500'`으로 나오므로 이 연결에서 Hash 필드 값을 문자열로 받음을 알 수 있다. ZSet은 점수 내림차순으로 `park`, `kim`, `lee`이고, TYPE은 `['string', 'hash', 'list', 'set', 'zset']`이다.

### 4단계: MySQL 앞에 Cache 두기

빈 실습 DB에서 한 번만 초기화한다. 첫 get부터 세 번째 bench까지 60초 안에 이어서 실행한다.

```bash
python init_db.py
python cache_aside.py seed 1000
rcli INFO stats | grep -E '^keyspace_(hits|misses)' 
python cache_aside.py get item:7
python cache_aside.py get item:7
python cache_aside.py set item:7 changed
python cache_aside.py get item:7
python cache_aside.py get item:7
```

확인: `seeded 1000` 뒤 같은 Key를 두 번 읽으면 `value-7 miss`, `value-7 hit`이다. `set` 뒤 첫 get이 `changed miss`이므로, 무효화 덕분에 옛 값 `value-7`이 Cache에서 나오지 않았다. 다음 get은 `changed hit`이다.

### 4단계 (계속): DB 직접 읽기와 Cache 읽기 비교하기

```bash
python cache_aside.py bench 5000
python cache_aside.py bench 5000
python cache_aside.py bench 5000
```

각 실행에서 같은 키 1,000개를 다섯 번씩 섞어 쓴다. MySQL 직접 조회에는 매번 트랜잭션을 마치는 비용도 포함된다. 캐시를 채우는 5,000회는 시간 측정에서 제외하지만 Redis 통계에는 들어간다. 만료가 없다면 측정 구간의 예상 결과는 `hit 5000/5000`이다. 속도 차이는 장비와 부하에 따라 달라진다.

### 4단계 (계속): INFO로 Hit와 Miss 세기

세 번째 측정 직후 아래 명령으로 누적값을 읽고 첫 get 직전 값과의 차이를 각각 구한다.

```bash
rcli INFO stats | grep -E '^keyspace_(hits|misses)'
```

다른 키 조회나 만료가 없고 캐시 조회만 집계되면 총 4 + 3 × (5,000 + 5,000) = 30,004회다. 서로 다른 키 1,000개를 처음 읽을 때와 `item:7`을 무효화한 뒤 한 번씩 Miss가 발생한다. 예상 증가량은 Miss 1,001회, Hit 29,003회로 적중률은 약 96.7%다. 서버 누적 통계에는 다른 클라이언트의 조회도 포함될 수 있다.

### 5단계: Sorted Set 순위표 만들기

```bash
python leaderboard.py
```

확인: `members: 10000`, 상위 3명은 `user:8769`, `user:3151`(둘 다 99987), `user:8744`이고, `user:42: rank 2367 score 75868`, `>= 99000: 96 users`다. 점수가 고정되어 있어 같은 결과가 나온다. ZREVRANGE는 점수가 같으면 멤버를 사전 역순으로 돌려준다.

### 6단계: Lock 없이, Lock으로 재고 줄이기

```bash
python lock_demo.py --nolock
python lock_demo.py
python lock_demo.py --nolock
```

다른 실험과 동시에 실행하지 않는다. 잠금이 없으면 갱신 일부가 사라져 재고가 247개처럼 남을 수 있다. 실행 순서에 따라 0이 나올 수도 있다. 모든 작업이 잠금 유효 시간 안에 끝나고 오류가 없으면 잠금 사용 시 `stock=0`을 기대한다. 대기 한도 초과나 잠금 만료로 실패한 실행은 비교에서 제외한다. 단일 카운터 감소에는 원자적인 DECR을 쓸 수 있다.

### 6단계 (계속): Lock TTL보다 오래 일하면

```bash
python extra/lock_expire.py
```

A의 잠금은 1초 뒤 만료된다. 1.5초 후 B가 5초짜리 잠금을 얻으면 A의 토큰으로는 해제할 수 없다. A의 반환값은 0이고 `lock owner is B: True`다. B가 유효 시간 안에 자신의 토큰으로 해제하면 `B release with token: 1`이 나온다. 토큰 비교는 만료 후 A의 작업이 계속되는 것까지 막지는 못한다.

### 7단계: Pipeline으로 왕복 줄이기

```bash
python extra/pipeline.py
python extra/pipeline.py
```

같은 키 1만 개를 각 측정 전에 같은 값으로 준비한다. 개별 전송과 일괄 전송에 각각 833 ms와 72 ms가 걸리면 약 11.6배, 1,003 ms와 71 ms라면 약 14.1배 차이다. 실제 시간에는 명령 준비와 응답 처리 비용도 포함된다.

### 8단계: 별도 Redis 두 대에서 메모리 정책 비교하기

이름과 포트가 비어 있는지 확인한 뒤 새 서버 두 대를 만든다. 각 서버에서 PONG을 확인한 뒤 한 번씩만 실행한다. 6379번 서버는 그대로 둔다.

```bash
docker run -d --name d10-no -p 127.0.0.1:6380:6379 \
  redis:8 redis-server --maxmemory 3mb --maxmemory-policy noeviction
docker run -d --name d10-lru -p 127.0.0.1:6381:6379 \
  redis:8 redis-server --maxmemory 3mb --maxmemory-policy allkeys-lru
docker exec d10-no redis-cli PING
docker exec d10-lru redis-cli PING
python extra/fill.py 6380
python extra/fill.py 6381
docker exec d10-lru redis-cli INFO stats | grep '^evicted_keys'
```

3 MiB 한도에서 서로 다른 키 5,000개에 각각 1 KiB 값을 쓴다. noeviction은 한도에 도달하면 추가 쓰기를 거절한다. allkeys-lru에서는 쓰기가 성공해도 일부 키가 밀려날 수 있다. 빈 서버에서 다른 쓰기나 만료가 없다면 `written`과 `dbsize`의 차이를 `evicted_keys`와 비교한다. 남은 키 수는 환경에 따라 달라진다.

### 9단계 미션: INCR과 EXPIRE로 요청 횟수 제한

사용자마다 고정된 10초 구간에 5번까지만 허용하는 `rate_limit.py`를 만든다.

- Key는 `rate:<user>:<10초 창 번호>`로 정하고, INCR로 횟수를 1 올린다. 처음(1)이면 `EXPIRE 10`을 건다.
- 5를 넘으면 rejected로 처리한다.
- 확인: `python rate_limit.py alice 7`이 request 1~5는 `allowed (count 1~5)`, request 6과 7은 `rejected (count 6)`, `rejected (count 7)`을 출력하면 성공이다. 실행 중 10초 창이 바뀌면 횟수가 1부터 다시 센다.

Redis TIME의 초 값을 10으로 나눠 내림한 값을 구간 번호로 사용한다. 하나의 Lua 스크립트에서 구간을 구하고 INCR과 첫 만료 설정을 함께 처리한다. 구간 경계 직전과 직후에는 짧은 시간에 최대 10건까지 허용될 수 있다.

## 이론 장의 실험 (extra/)

### MULTI, EXEC와 WATCH

```bash
python extra/watch_demo.py
```

확인: A가 `stock: 10`을 읽은 뒤 B가 DECR하면 A의 EXEC는 `WatchError`로 아무것도 쓰지 않고, 최종 값은 9다.

### KEYS 대신 SCAN

```bash
python extra/scan_demo.py
```

전용 서버의 빈 논리 DB 2에서만 실행한다. 20만 개 키를 한 번에 읽는 KEYS의 응답 시간과 SCAN의 최장 호출 시간을 구분한다. 응답 시간에는 통신과 결과 처리도 포함된다. COUNT는 힌트이므로 호출 수가 달라질 수 있고 중복 키도 나올 수 있다.

## 자주 만나는 오류

값이 `b'v'`처럼 나오는 것은 오류가 아니라 bytes이므로, 연결 옵션 하나로 문자열로 바꿀 수 있다.

| 메시지·증상 (일부) | 원인 | 해결 |
|---|---|---|
| `ConnectionError: Error 111 … 6379` | Redis Container가 꺼짐 | `docker ps`, 포트 확인 |
| `WRONGTYPE Operation …` | String Key에 List 명령 | Key 이름을 용도별로 |
| `b'v'`처럼 bytes로 나옴 | `decode_responses` 없음 | `decode_responses=True` |
| 재시작 뒤 값이 사라짐 | 저장 정책 또는 장애 시점 | AOF와 동기화 주기 확인 |
| Lock이 풀리지 않음 | EX 없이 SET NX | 항상 EX로 만료 지정 |
| `Bind for 127.0.0.1:3307 failed` | 3307번을 쓰는 Container가 남음 | 점유 서비스 확인 후 본인 실습 컨테이너만 중지 |

실습을 마친 뒤에는 이번에 직접 만든 컨테이너만 `docker stop`으로 중지한다.

### 운영 환경에서의 Lock

이 실습은 단일 Redis의 SET NX EX와 토큰 비교·삭제를 설명한다. 만료 후 기존 소유자가 쓰는 것까지 막는 것은 아니며, 장애 조치가 개입하면 상호 배제를 보장할 수 없다. 보호 대상이 오래된 소유자의 쓰기를 거부하는 Fencing Token 등을 검토하고, 단순 감소 연산은 DECR로 처리할 수 있는지도 판단한다.
