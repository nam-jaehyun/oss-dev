# 9강 SQL과 NoSQL: kvd의 값을 MySQL과 MongoDB에 저장하기

MySQL에 키와 값을 저장하고 주문을 집계한다. 두 계좌의 이체를 통해 커밋과 롤백을 비교하고, 두 연결로 격리 수준과 잠금 대기를 확인한다. MongoDB에서는 문서 조회와 인덱스 전후의 실행 계획을 살펴본다. 마지막으로 MySQL을 백업하고 별도 컨테이너에서 복원 결과를 확인한다.

개인 실습 VM에서만 진행한다. 실습 계정과 비밀번호는 예시이며 다른 용도로 재사용하지 않는다. 인증이 없는 MongoDB에는 예시 데이터만 저장한다. `d9-mysql`, `d9-mongo`, `d9-check`라는 이름이 비어 있고 지정된 호스트 포트를 다른 서비스가 쓰지 않는지 먼저 확인한다. 컨테이너 생성이 실패하면 기존 컨테이너에 접속하지 말고 원인을 확인한다.

## 필요한 것

| 항목 | 값 |
|---|---|
| 서버 | 실습 VM (Ubuntu 24.04), 프롬프트 `student@ossw`. 복원 단계는 컨테이너 세 개를 사용한다 |
| Docker | 컨테이너를 실행할 수 있도록 준비된 Docker Engine |
| Image | `mysql:8.4`, `mongo:8.0` |
| Python | Python 3.12와 venv |
| Package | `requirements.txt`의 PyMySQL 1.1, cryptography, pymongo 4 |
| 포트 | MySQL `127.0.0.1:3307`, MongoDB `127.0.0.1:27017` (둘 다 VM 안에서만 접속) |

## 이 폴더의 파일

| 파일 | 쓰는 단계 | 내용 |
|---|---|---|
| `db.env` | 1~8 | 접속 정보(MySQL 호스트, 포트 3307, 계정 `kvd`, 비밀번호, DB 이름, `MONGO_URL`). 실습 VM 안에서만 쓰는 예시 값이다 |
| `common.py` | 2~6 | `db.env`를 읽어 MySQL 연결을 만든다(autocommit 끔). 다른 스크립트가 import한다 |
| `requirements.txt` | 2 | `PyMySQL==1.1.*`, `cryptography`, `pymongo==4.*` |
| `schema.sql` | 2 | `kv`, `orders`, `accounts` 테이블과 예시 데이터. InnoDB를 사용한다 |
| `init_db.py` | 2 | `schema.sql`의 문장을 차례로 실행한다. 기존 테이블이 있으면 중단한다 |
| `sql_kv.py` | 3 | kvd의 `set`, `get`, `del`, `list`를 MySQL `kv` 테이블로 구현한다 |
| `sql_report.py` | 3, 미션 | 사용자별 주문 수와 합계 (`GROUP BY … HAVING`) |
| `transfer.py` | 4 | 포인트 이체를 Transaction으로 묶는다. `python transfer.py FROM TO AMOUNT [--crash]` |
| `nocommit.py` | 5 | 연결 A가 Commit 없이 넣은 행이 연결 B에 보이는지 확인한다 |
| `mongo_kv.py` | 7 | 같은 kvd 데이터를 MongoDB Document로 저장, 조회하고, 주문 20,000건에 Index를 만들어 실행 계획을 비교한다 |
| `extra/inject.py` | 이론, 3 | "SQL Injection과 Placeholder"의 실행 결과. 작은따옴표를 포함한 키를 매개변수로 조회한다 |
| `extra/lockwait.py` | 이론, 6 | "같은 행을 동시에 바꾸면: Row Lock"의 실행 결과. B의 Lock 대기 시간을 2초로 줄여 1205 오류를 본다 |

## 실행 순서

모든 단계는 `~/ch09`에서 실행한다. Python 스크립트는 `db.env`를 현재 디렉터리에서 읽으므로 다른 디렉터리에서 실행하면 실패한다.

### 준비

배포된 `ch09-sql-nosql` 폴더를 홈의 새 폴더 `~/ch09`로 복사한다. 같은 이름이 있다면 새 이름을 정해 실습 내내 같은 복사본을 사용한다. 저장소를 이용할 때는 홈에서 `git clone https://github.com/nam-jaehyun/oss-dev`로 받거나 로컬 변경이 없는 기존 복제본에서 `git pull --ff-only`로 갱신한다. 수업과 같은 버전의 폴더를 복사한다.

### 1단계: MySQL과 MongoDB 컨테이너 띄우기

```bash
docker run -d --name d9-mysql -p 127.0.0.1:3307:3306 \
  --env-file db.env -e MYSQL_RANDOM_ROOT_PASSWORD=yes \
  mysql:8.4
docker run -d --name d9-mongo -p 127.0.0.1:27017:27017 mongo:8.0
docker exec -e MYSQL_PWD=kvdpw d9-mysql mysql -h127.0.0.1 -ukvd kvd -N -e "SELECT 1"
docker ps --format '{{.Names}}  {{.Image}}  {{.Ports}}'
```

MySQL이 초기화되는 동안은 연결에 실패할 수 있다. 새 컨테이너 두 개가 모두 실행 중인지 확인하고 MySQL 조회 명령만 다시 실행한다. TCP로 실습 계정에 접속해 `SELECT 1`의 결과가 1이면 다음 단계로 넘어간다. MySQL에서 생성한 관리자 암호가 포함될 수 있으므로 컨테이너 로그는 공유하지 않는다.

### 2단계: Package를 설치하고 테이블 만들기

```bash
python3 -m venv .venv && . .venv/bin/activate
pip install -q -r requirements.txt
python init_db.py
```

비어 있는 kvd에서 한 번만 실행한다. `database: kvd (empty)` 다음에 테이블 생성 세 줄과 예시 데이터 삽입 두 줄이 나온다. 기존 테이블이 있으면 프로그램이 멈춘다. MySQL의 테이블 생성은 암묵적으로 커밋되므로 오류가 나면 현재 상태를 먼저 확인한다.

### 3단계: kvd 명령을 SQL로 실행하기

```bash
python sql_kv.py set user:1 kim
python sql_kv.py set user:1 lee
python sql_kv.py set cart:7 3
python sql_kv.py del user:9
python sql_kv.py list
python sql_report.py
```

확인: 처음 set은 `created`, 기존 Key의 값을 변경하면 `updated`(Primary Key 충돌을 UPDATE로 처리), 같은 값이면 `unchanged`다. 없는 Key의 del은 `NOT_FOUND`다. `list`는 `cart:7 3`과 `user:1 lee`를 시각과 함께 보여 준다. `sql_report.py`는 `user:1 3 238000`, `user:2 2 73000`이다.

### 3단계 (계속): mysql 클라이언트로 JOIN과 Index

```bash
docker exec -e MYSQL_PWD=kvdpw d9-mysql mysql -ukvd kvd -t -e \
  "SELECT o.id, o.user_id, o.item, a.points FROM orders o
   JOIN accounts a ON o.user_id = a.user_id ORDER BY o.id"
docker exec -e MYSQL_PWD=kvdpw d9-mysql mysql -ukvd kvd -e \
  "CREATE INDEX idx_user ON orders (user_id); SHOW INDEX FROM orders" | cut -f3,5
```

확인: JOIN 결과는 주문 1, 2, 3, 5, 6번과 각 사용자의 포인트(user:1은 10000, user:2는 5000)다. Index 목록에는 자동으로 있는 `PRIMARY`(id)와 직접 만든 `idx_user`(user_id)가 보인다.

### 3단계 (계속). Placeholder로 키 조회하기

```bash
python extra/inject.py
```

쿼리는 `SELECT k FROM kv WHERE k = %s`로 고정한다. 두 입력값을 각각 튜플로 전달하면 `user:1`은 한 행, 작은따옴표가 든 `O'Neil`은 0행이다. 따옴표도 키의 일부로 비교된다.

### 4단계: Commit과 두 가지 Rollback 확인하기

서로 다른 두 계좌와 양의 정수 금액을 사용한다. 두 계좌를 정해진 순서로 잠근 뒤 처리한다. 아래 순서대로 각각 한 번 실행한다.

```bash
python transfer.py user:1 user:2 3000
python transfer.py user:1 user:2 3000 --crash
python transfer.py user:1 user:2 9000
```

확인: 첫 이체는 `commit`으로 user:1=7000, user:2=8000이 된다. `--crash`는 출금 뒤 예외로 `rollback: crash after withdraw`, 잔액보다 큰 9000은 `rollback: (3819, "Check constraint 'accounts_chk_1' is violated.")`이며, 두 경우 모두 잔액이 그대로다. 각 명령 직후 `echo $?`를 실행하면 정상 이체는 0, 두 Rollback은 1을 반환한다.

### 5단계: Commit하지 않은 변경 확인하기

```bash
python nocommit.py
```

확인: `conn A: 1`, `conn B: 0`, `after close: 0`이다. 오류 메시지 없이 행이 사라졌으므로, 저장되지 않을 때는 commit 호출이 빠지지 않았는지 먼저 본다.

### 6단계: 같은 행을 두 연결이 바꾸기

```bash
python extra/lockwait.py
```

확인: 4단계에서 user:1에 7,000점이 남은 상태에서 한 번 실행한다. B는 2초 기다린 뒤 `1205 Lock wait timeout exceeded`로 실패하고, A가 Commit한 뒤에는 같은 UPDATE가 `update ok after 0.01s`처럼 짧은 시간에 끝날 수 있다. 마지막 줄은 `user:1 points: 6500`이다. B는 `SET SESSION innodb_lock_wait_timeout = 2`로 기다리는 시간을 줄였고, 첫 시도에서 실패한 B의 +500은 rollback했다.

### 7단계: 같은 데이터를 MongoDB에 저장하기

```bash
python mongo_kv.py
```

확인: `count: 3`, `get`, `set`, `vip`, `total` 질의 결과가 나오고, 실행 계획의 예는 생성 전 `COLLSCAN`, 생성 후 `FETCH IXSCAN`이다. 실제 선택은 달라질 수 있다. 기존 kv나 orders 컬렉션이 있으면 저장 전에 중단한다. 마지막 줄은 `user:7 orders: 40`이다.

### 8단계. 새 컨테이너에 MySQL 백업 복원하기

각 명령이 성공했는지 확인한 뒤 다음 명령을 실행한다. 같은 터미널에서 진행한다. `mktemp`가 만든 개인용 파일 경로는 `$dump`에 저장한다.

```bash
dump=$(mktemp) && chmod 600 "$dump"
docker exec -e MYSQL_PWD=kvdpw d9-mysql mysqldump -ukvd --no-tablespaces \
  --skip-add-drop-table --set-gtid-purged=OFF kvd > "$dump"
grep "^CREATE TABLE" "$dump"
```

`accounts`, `kv`, `orders`의 생성문을 확인한다. 원본과 별개로 호스트에 포트를 공개하지 않는 새 MySQL 컨테이너를 만든다.

```bash
docker run -d --name d9-check --env-file db.env -e MYSQL_RANDOM_ROOT_PASSWORD=yes mysql:8.4
docker exec -e MYSQL_PWD=kvdpw d9-check mysql -h127.0.0.1 -ukvd kvd -N -e "SELECT 1"
```

초기화가 끝나고 1이 반환되면 방금 생성한 빈 `d9-check`에만 복원한다. `-i`로 덤프 파일을 표준 입력에 전달한다.

```bash
docker exec -i -e MYSQL_PWD=kvdpw d9-check mysql -ukvd kvd < "$dump"
docker exec -e MYSQL_PWD=kvdpw d9-check mysql -ukvd kvd -N -e \
  "SELECT COUNT(*), SUM(price) FROM orders"
docker exec -e MYSQL_PWD=kvdpw d9-mysql mysql -ukvd kvd -N -e \
  "SELECT COUNT(*), SUM(price) FROM orders"
```

두 결과 모두 6건, 합계 318,000인지 확인한다. 합계에는 3단계에서 HAVING 조건에 걸려 제외된 user:3의 주문 7,000도 포함된다.

### 9단계 미션: GROUP BY를 MongoDB aggregate로

3단계의 사용자별 주문 집계(`sql_report.py`)를 MongoDB의 aggregate Pipeline으로 옮긴 `mongo_agg.py`를 만든다.

- 새 `shop_orders` 컬렉션에 schema.sql의 주문 6건만 저장한다. 7단계의 2만 건과 구분한다.
- `$group`으로 user_id별 개수와 합계를 구하고, `$match`로 합계 50000 이상만 남긴 뒤, `$sort`로 합계 내림차순 정렬한다. `$match`가 `$group` 뒤에 있으므로 SQL의 HAVING에 해당한다.
- 확인: `python mongo_agg.py`가 `user:1 3 238000`, `user:2 2 73000`을 출력하면 성공이다.

실습을 마치면 본인이 시작한 세 컨테이너의 이름을 확인하고 `docker stop d9-check d9-mongo d9-mysql`로 중지한다.

## 자주 만나는 오류

오류 번호(1045, 2003, 1062)로 원인을 먼저 나누면 접속 문제와 데이터 문제를 빨리 구분할 수 있다.

| 메시지 (일부) | 원인 | 해결 |
|---|---|---|
| `(1045, "Access denied for user 'kvd'…` | 비밀번호가 다름 | `db.env` 값 확인 |
| `(2003, "Can't connect to MySQL…` | 포트가 다르거나 서버 꺼짐 | `docker ps`로 포트 확인 |
| `(1062, "Duplicate entry 'user:1'…` | Primary Key 중복 INSERT | 중복 키와 처리 규칙 확인 |
| `ServerSelectionTimeoutError` | MongoDB 서버에 접속 실패 | `MONGO_URL` 확인 |
| `No such file or directory: 'db.env'` | 다른 디렉터리에서 실행 | `~/ch09`에서 실행 |
| 변경이 저장되지 않음 (오류 없음) | commit 누락 | commit 호출 확인 |
