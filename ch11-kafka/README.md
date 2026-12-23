# 11강 메시지 큐와 Kafka: kvd의 변경을 이벤트로 남기기

11강 "따라 해 보기"의 실행 순서다. kvd가 값을 바꿀 때마다 여러 서비스를 직접 부르는 대신, 변경을 Kafka Topic `kvd-events`에 이벤트로 남기고 관심 있는 서비스가 각자 읽어 가게 한다. Kafka를 KRaft 모드로 띄우고 ZeroMQ의 PUSH/PULL과 PUB/SUB을 비교한 뒤 Producer, Offset commit, 비정상 종료 뒤의 재처리, Consumer Group, kvd REST 서버의 이벤트 발행, Offset 되돌리기, Retention과 Segment 파일을 차례로 확인한다.

## 필요한 것

| 항목 | 값 |
|---|---|
| 서버 | 실습 VM (Ubuntu 24.04), 프롬프트 `student@ossw`, 개인 실습 전용 |
| Docker | Docker Engine. 실습 계정이 `docker` 그룹에 있어야 한다 |
| Image | `apache/kafka:4.1.1` (Broker와 Controller를 한 Process에서 실행하는 KRaft 모드, ZooKeeper 없음) |
| Python | Python 3.12와 venv |
| Package | `requirements.txt`의 kafka-python 2, pyzmq 27, Flask 3.1 |
| 도구 | curl |
| Terminal | 세 개 (5단계, 6단계) |
| 포트 | Kafka `127.0.0.1:9092`, kvd REST 8000, ZeroMQ 5557과 5558 |

## 이 폴더의 파일

| 파일 | 쓰는 단계 | 내용 |
|---|---|---|
| `requirements.txt` | 2 | `kafka-python==2.*`, `pyzmq==27.*`, `flask==3.1.*` |
| `zmq_pushpull.py` | 2 | ZeroMQ PUSH/PULL로 작업 10개를 Worker 두 개에 나눠 준다 |
| `zmq_pubsub.py` | 2 | ZeroMQ PUB/SUB에서 구독자가 앞글자(Topic)로 메시지를 고른다 |
| `producer.py` | 3, 5 | kvd 변경 이벤트 6개를 Key와 함께 `kvd-events`에 보내고 Partition과 Offset을 출력한다(`acks="all"`, `send().get()`) |
| `consumer.py` | 4~7 | Consumer Group에 들어가 `kvd-events`를 읽는다. `python consumer.py GROUP NAME [seconds]`. 처리한 뒤 commit한다(At Least Once) |
| `kvd_rest_kafka.py` | 6 | kvd REST 서버(GET, PUT, DELETE)가 PUT과 DELETE를 처리한 뒤 SET, DEL 이벤트를 발행한다 |
| `extra/async_send.py` | 3 | 메시지 2000개를 `get()`으로 하나씩 기다리며 보낼 때와 Callback으로 보낼 때를 비교한다 (Topic `bench`가 있어야 한다) |
| `extra/crash_consumer.py` | 4 | 처리했지만 commit하기 전에 비정상 종료되면 같은 메시지를 다시 읽는 것을 보인다 (`python extra/crash_consumer.py GROUP [--crash]`, Partition 0만 읽는다) |

## 실행 순서

모든 단계는 `~/ch11`에서 실행한다. Python은 venv 안에서 실행하고, 새 Terminal을 열면 `cd ~/ch11 && . .venv/bin/activate`로 venv를 켠다. Kafka 단계는 Topic `kvd-events` 하나를 계속 쓰므로, 앞 단계에서 보낸 이벤트가 뒤 단계 결과에 함께 나타난다. 순서를 바꾸면 Offset과 개수가 달라진다.

### 준비

배포된 `ch11-kafka` 폴더를 홈의 새 폴더 `~/ch11`로 복사한다. 같은 이름이 있다면 새 이름을 정해 실습 내내 같은 복사본을 사용한다. 저장소를 이용할 때는 홈에서 `git clone https://github.com/nam-jaehyun/oss-dev`로 받거나 로컬 변경이 없는 기존 복제본에서 `git pull --ff-only`로 갱신한다. 수업과 같은 버전의 폴더를 복사한다.

### 1단계: KRaft 모드 Kafka 띄우고 Topic 만들기

`docker ps -a`와 `ss -ltn`으로 이름과 포트가 비어 있는지 확인한다. 새 컨테이너 생성에 실패하거나 기존 서비스와 충돌하면 진행하지 않는다. 아래 목록 조회가 성공할 때까지 기다린다. 초기화 중에는 조회만 다시 한다.

```bash
docker run -d --name d11-kafka -p 127.0.0.1:9092:9092 \
  apache/kafka:4.1.1
docker exec d11-kafka /opt/kafka/bin/kafka-topics.sh --bootstrap-server localhost:9092 --list
```

새 실습 서버에서 다음 명령으로 토픽을 만든다.

```bash
docker exec d11-kafka /opt/kafka/bin/kafka-topics.sh \
  --bootstrap-server localhost:9092 --create --topic kvd-events \
  --partitions 2 --replication-factor 1
docker exec d11-kafka /opt/kafka/bin/kafka-topics.sh \
  --bootstrap-server localhost:9092 --describe --topic kvd-events
```

`Created topic kvd-events.`가 나온 뒤 describe에서 각 Partition의 Leader, Replicas, Isr를 확인한다. 예시에서 두 Partition은 각각 Broker 1에 사본 한 개만 둔다. 다른 Broker에 장애 대비용 사본은 없다.

### 2단계: ZeroMQ로 나누기와 방송 보기

```bash
python3 -m venv .venv && . .venv/bin/activate
pip install -q -r requirements.txt
python zmq_pushpull.py
python zmq_pubsub.py
```

작업 번호 0~9가 두 Worker의 결과를 합쳐 한 번씩 나타나는지 확인한다. 두 Worker가 모두 준비됐다면 각각 다섯 개씩 받을 수 있다. 연결 순서에 따라 배정은 달라진다. PUB/SUB에서 `cart:`는 `cart:7 3`을, `user:`는 `user:1 kim`과 `user:2 park`을 받는 예다. 연결과 구독이 전파되기 전에 보낸 메시지는 놓칠 수 있다.

### 3단계: Producer로 이벤트 보내기

```bash
python producer.py
```

확인: 이벤트 6개가 Partition과 Offset을 받는다. `user:1`의 두 이벤트가 모두 Partition 0에 Offset 0과 2로 쌓였으므로, 같은 Key의 순서는 그대로 지켜진다.

### 3단계 (계속): get()과 Callback으로 2000개 보내기

```bash
docker exec d11-kafka /opt/kafka/bin/kafka-topics.sh \
  --bootstrap-server localhost:9092 --create --topic bench --partitions 2
python extra/async_send.py
```

각 방식에서 100바이트 메시지 2,000개를 보낸다. 비동기 전송은 여러 요청을 모은 뒤 flush로 완료를 기다리고 성공 건수를 확인한다. 예를 들어 2.99초와 0.083초라면 약 36배 차이다. 화면에는 두 번째 값이 0.08초로 반올림된다. 키 없이 비동기로 보낸 분포가 `{0: 1006, 1: 994}`라면 두 수의 합은 2,000이다. 시간과 분포는 실행마다 달라진다. bench와 kvd-events는 별도 Topic이다.

### 4단계: 읽고 commit한 뒤 다시 실행하기

```bash
python consumer.py g1 c1 5
python consumer.py g1 c1 5
```

확인: 첫 실행은 이벤트 6개를 모두 읽고 `[c1] assigned [0, 1], read 6`이다. 같은 Group으로 다시 실행하면 `read 0`이다. 메시지는 남아 있지만 g1이 commit한 위치부터 이어 읽었다. 세 번째 인자 5는 새 메시지가 5초 동안 없으면 끝내라는 뜻이다.

### 4단계 (계속): commit 전에 비정상 종료된 Consumer

첫 명령은 의도적으로 종료 코드 1을 반환한다. 실습용 새 그룹 gx에서 두 명령을 한 줄씩 실행한다.

```bash
python extra/crash_consumer.py gx --crash
python extra/crash_consumer.py gx
```

확인: 첫 실행은 `start at committed offset: None`(gx에 commit 기록이 없음)에서 시작해 Offset 2를 처리한 뒤 `crash before commit`으로 끝난다. 다시 실행하면 `start at committed offset: 2`부터 읽어 Offset 2가 두 번 처리되고 `done, committed: 4`다.

### 5단계: 같은 Group의 Consumer 두 개로 나눠 읽기

Terminal 1과 2에서 거의 동시에 Consumer A와 B를 띄운 뒤 Terminal 3에서 producer.py를 한 번 더 실행한다.

```bash
python consumer.py g2 A 20     # Terminal 1
python consumer.py g2 B 20     # Terminal 2
python producer.py  # Terminal 3
```

두 Consumer가 동시에 실행되는 동안 한 번만 더 발행한다. 새 그룹 g2는 앞선 6건과 새 6건을 모두 읽는다. 예를 들어 A가 P1의 Offset 0~3을, B가 P0의 Offset 0~7을 읽을 수 있다. 할당이 바뀌면 처리 건수도 달라진다. 커밋 전에 장애가 나면 같은 이벤트를 다시 처리할 수 있다. 두 Consumer가 종료된 뒤 다음 단계로 넘어간다.

### 6단계: kvd REST 서버가 이벤트를 발행하게 하기

```bash
python kvd_rest_kafka.py               # Terminal 1
python consumer.py g3 watch 60         # Terminal 3
# Terminal 2: Terminal 3에서 앞선 12건이 나온 뒤 60초 안에 실행
curl -s -X PUT -H 'Content-Type: application/json' \
  -d '{"value": "kim"}' http://127.0.0.1:8000/keys/user:9
curl -s -o /dev/null -w '%{http_code}\n' -X DELETE \
  http://127.0.0.1:8000/keys/user:9
```

빈 메모리 저장소에서 첫 PUT은 201과 `{"key":"user:9","value":"kim"}`을, DELETE는 204를 반환한다. 앞선 12건 이후 `[watch] p0 off 8: SET user:9 kim`과 `[watch] p0 off 9: DEL user:9 None`을 확인한다.

서버는 메모리를 변경하고 Kafka의 확인을 기다린다. Consumer의 완료까지 기다리지는 않는다. 메모리 변경과 이벤트 발행은 하나의 트랜잭션이 아니므로 503이나 시간 초과가 발생하면 재시도 전에 저장소와 이벤트를 모두 확인한다. 운영에서 영속 DB를 사용한다면 변경과 발행 대상 이벤트를 같은 DB 트랜잭션으로 기록하고 별도 발행 작업이 전송하는 Transactional Outbox를 고려한다. 이는 중복 발행을 없애는 보장이 아니므로 Consumer의 멱등성도 설계한다. Consumer 출력만 놓쳤다면 같은 g3로 이어 읽는다. 이미 성공한 요청을 반복하면 이벤트 수가 달라진다.

### 7단계: g1의 Offset을 처음으로 되돌리기

```bash
docker exec d11-kafka /opt/kafka/bin/kafka-consumer-groups.sh \
  --bootstrap-server localhost:9092 --describe --group g1 | awk '{print $3, $4, $5, $6}'
docker exec d11-kafka /opt/kafka/bin/kafka-consumer-groups.sh \
  --bootstrap-server localhost:9092 --group g1 --topic kvd-events \
  --reset-offsets --to-earliest --dry-run
```

실습용 g1의 모든 Consumer가 종료되었고 미리보기에서 kvd-events의 두 새 위치가 모두 0인지 확인한다. 대상이나 값이 다르면 진행하지 않는다.

```bash
docker exec d11-kafka /opt/kafka/bin/kafka-consumer-groups.sh \
  --bootstrap-server localhost:9092 --group g1 --topic kvd-events \
  --reset-offsets --to-earliest --execute
python consumer.py g1 c1 5 | tail -1
```

확인: g1의 LAG는 Partition 0이 6, Partition 1이 2다. `--to-earliest`로 두 Partition의 Offset을 0으로 되돌린 뒤 다시 읽으면 `read 14`다. LAG 8개가 아니라 지금까지의 이벤트 14개(3단계 6개, 5단계 6개, 6단계 2개)를 처음부터 다시 처리했다.

### 8단계: Retention을 바꾸고 Segment 파일 보기

이번에 만든 개인 실습 서버의 kvd-events에만 적용한다.

```bash
docker exec d11-kafka /opt/kafka/bin/kafka-configs.sh \
  --bootstrap-server localhost:9092 --alter --entity-type topics \
  --entity-name kvd-events --add-config retention.ms=86400000
docker exec d11-kafka ls /tmp/kraft-combined-logs/kvd-events-0
docker exec d11-kafka \
  /opt/kafka/bin/kafka-dump-log.sh --print-data-log --files \
  /tmp/kraft-combined-logs/kvd-events-0/00000000000000000000.log | grep offset: | head -1
```

86,400,000밀리초는 하루다. 보관 정책은 Segment 단위로 적용된다. `.log`, `.index`, `.timeindex` 파일을 찾고 첫 레코드의 `key: user:1`과 JSON 값 `{"op": "SET", "key": "user:1", "value": "kim"}`을 확인한다. 경로가 다르면 실습 Broker의 log.dirs 설정을 확인한다.

### 9단계 미션: 통계를 내는 새 Consumer Group

Group `stats`로 `kvd-events`를 처음부터 읽어 연산별 횟수와 가장 많이 바뀐 Key 세 개를 출력하는 `stats_consumer.py`를 만든다.

- `group_id="stats"`, `auto_offset_reset="earliest"`로 Consumer를 만들고, Counter로 op와 key를 센다.
- 5초 동안 새 메시지가 없으면 결과를 출력한다.
- 연산은 이름 오름차순, 키는 횟수 내림차순으로 정렬한다. 횟수가 같으면 키 오름차순으로 정한다.
- 3, 5, 6단계에서 각각 6건, 6건, 2건을 발행한 뒤 `python stats_consumer.py`의 예상 결과는 다음과 같다.

```text
ops : {'DEL': 3, 'SET': 11}
keys: [('cart:7', 4), ('user:1', 4), ('user:2', 2)]
```

user:2, user:3, user:9가 각각 2건으로 동점이다. 실습을 마치면 본인이 시작한 Flask 서버에서 Ctrl+C를 누르고 이번에 만든 컨테이너만 `docker stop d11-kafka`로 중지한다.

## 자주 만나는 오류

받는 쪽이 형식을 해석하지 못하면 그 메시지에서 멈추므로, Topic마다 메시지 형식을 정해 두고 지킨다.

| 메시지·증상 (일부) | 원인 | 해결 |
|---|---|---|
| `NoBrokersAvailable` | Kafka가 꺼졌거나 포트가 다름 | `docker ps`, 9092 확인 |
| `ZMQError: Address already in use` | 같은 주소에 bind 두 번 | 포트 점유 주체 확인 |
| `JSONDecodeError: Expecting value` | JSON이 아닌 메시지 | Topic의 형식 통일 |
| `assigned [], read 0` | 할당 대기 또는 유휴 | 그룹과 담당 현황 확인 |
| 다시 실행하면 `read 0` | 이미 commit한 Group | 새 Group 이름 사용 |
| PUB/SUB 첫 메시지 누락 | 구독 전에 보냄 | 구독 전파 후 보내기 |
