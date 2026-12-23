# 7강 REST API: Flask로 만든 kvd REST 서버

kvd의 저장 기능을 HTTP로 제공하는 Flask 서버를 만들고 curl과 requests로 요청을 보낸다. 같은 요청을 반복해 상태 코드와 저장된 값을 비교하고, pytest로 동작을 확인한다. 마지막으로 Worker 두 개가 각각 별도의 저장소를 사용하는 모습을 관찰한다.

본인 실습 VM의 루프백 주소에서 예시 데이터만 사용한다. 인증이 없고 서버가 종료되면 저장한 값은 사라진다. Key는 영문자, 숫자, 콜론, 밑줄, 하이픈으로 구성한 1~128자 문자열이다. `value` 필드는 필수이며 JSON의 `null`도 값으로 저장할 수 있다.

## 필요한 것

| 항목 | 값 |
|---|---|
| 서버 | 실습 VM (Ubuntu 24.04), 프롬프트 `student@ossw` |
| Python | Python 3.12와 venv (`python3.12-venv`) |
| Package | `requirements.txt`의 Flask 3.1, requests 2.32. 7단계에서 pytest, 8단계에서 Gunicorn을 더 설치한다 |
| 도구 | curl |
| Terminal | 두 개. 서버는 Terminal 1, curl은 Terminal 2 |
| 포트 | 8000 (Flask 개발 서버), 8001 (Gunicorn) |

## 이 폴더의 파일

| 파일 | 쓰는 단계 | 내용 |
|---|---|---|
| `requirements.txt` | 1 | `flask==3.1.*`, `requests==2.32.*` |
| `kvd_rest.py` | 2~8, 미션 | kvd의 Key-Value 저장을 REST API로 제공하는 Flask 서버. `GET/POST /keys`(목록은 `limit`, `offset`), `GET/PUT/DELETE /keys/<key>`. `python kvd_rest.py 8000`으로 실행하고, Gunicorn에서는 `kvd_rest:app` |
| `client.py` | 6 | requests로 PUT, GET, DELETE, GET을 차례로 보낸다 (`python client.py [base_url]`, 기본 `http://127.0.0.1:8000`, 로컬 8000·8001만 허용) |
| `test_kvd_rest.py` | 7 | Flask test client로 API를 확인하는 테스트 여덟 개. client fixture가 테스트마다 store를 비운다 |

## 실행 순서

모든 단계는 `~/ch07`에서 실행한다. 서버는 Terminal 1의 venv 안에서, curl은 Terminal 2에서 실행한다.

### 준비

배포된 `ch07-rest-api` 폴더를 홈의 새 폴더 `~/ch07`로 복사한다. 이미 있다면 새 이름을 정하고 두 터미널에서 같은 복사본을 사용한다. 저장소를 이용할 때는 홈에서 `git clone https://github.com/nam-jaehyun/oss-dev`로 받거나 변경 사항이 없는 기존 복제본에서 `git pull --ff-only`로 갱신한 뒤 수업과 같은 버전의 폴더를 복사한다.

### 1단계: venv를 만들고 Flask 설치하기

```bash
python3 -m venv .venv
. .venv/bin/activate
pip install -q -r requirements.txt
pip list | grep -iE '^(flask|requests|werkzeug) '
```

터미널 1에서 설치를 마치면 터미널 2에서도 `~/ch07`로 이동해 `. .venv/bin/activate`를 실행한다. 각 터미널에서 `python`과 `pip`가 가상 환경 안의 프로그램을 가리키는지 확인한다.

### 2단계: 서버를 띄우고 PUT과 GET 보내기

```bash
# Terminal 1
python kvd_rest.py 8000
# Terminal 2
curl -s -X PUT -H 'Content-Type: application/json' \
  -d '{"value": "kim"}' http://127.0.0.1:8000/keys/user:1
curl -s -i http://127.0.0.1:8000/keys/user:1
```

확인: 서버는 `Running on http://127.0.0.1:8000`과 개발 서버 경고를 출력한다(실습에는 문제가 없다). PUT은 `{"key":"user:1","value":"kim"}`을 돌려주고, GET은 `HTTP/1.1 200 OK`, `Content-Type: application/json`과 같은 본문을 돌려준다.

### 3단계: DELETE와 POST의 상태 코드 확인하기

```bash
curl -s -o /dev/null -w "%{http_code}\n" \
  -X DELETE http://127.0.0.1:8000/keys/user:1
curl -s -w '%{http_code}\n' -X DELETE http://127.0.0.1:8000/keys/user:1
for i in 1 2; do curl -s -o /dev/null -w "%{http_code}\n" \
    -X POST -H 'Content-Type: application/json' \
    -d '{"key": "cart:7", "value": {"items": 3, "total": 42000}}' \
    http://127.0.0.1:8000/keys; done
```

확인: 첫 DELETE는 204, 두 번째는 `{"error":"key 'user:1' not found"}`(404)다. 같은 Key로 POST를 두 번 보내면 201, 409다. DELETE를 두 번 보내도 자원이 없는 상태는 같으므로 멱등이다.

### 4단계: 목록을 페이지로 나눠 받기

```bash
curl -s -o /dev/null -w "%{http_code}\n" -X PUT \
  -H 'Content-Type: application/json' -d '{"value": "kim"}' http://127.0.0.1:8000/keys/user:1
for i in 01 02 03 04 05 06 07 08 09 10 11 12; do
    curl -s -o /dev/null -X PUT -H 'Content-Type: application/json' \
      -d "{\"value\": \"v$i\"}" http://127.0.0.1:8000/keys/item:$i; done
curl -s 'http://127.0.0.1:8000/keys'
curl -s 'http://127.0.0.1:8000/keys?limit=5&offset=10'
curl -s 'http://127.0.0.1:8000/keys?limit=abc'
```

확인: 다시 넣은 `user:1`은 201이다. 기본 목록은 정렬된 순서로 10개(`"limit":10,"offset":0,"total":14`)이고, `limit=5&offset=10`은 `item:10`, `item:11`, `item:12`, `user:1` 네 개다. 이 실습의 정책은 정수로 변환할 수 없는 `limit`·`offset`을 각각 기본값 10·0으로 처리하는 것이다. 정수 범위(limit 1~100, offset 0 이상)를 벗어나면 400이다. 운영에서 엄격한 검증 정책을 택한다면 변환 실패도 400으로 반환하도록 별도로 검사한다. 테스트에서도 이 정책을 확인한다.

### 5단계: curl -v와 서버 로그로 요청 보기

```bash
curl -s -v http://127.0.0.1:8000/keys/user:1 2>&1 |
  grep -E '^[<>]' | tr -d '\r'
```

확인: `>` 줄은 보낸 요청(`GET /keys/user:1 HTTP/1.1`, `Host`, `User-Agent`, `Accept`), `<` 줄은 받은 응답(`HTTP/1.1 200 OK`, `Content-Type`, `Content-Length: 31`)이다. Terminal 1의 서버 로그에는 요청마다 메서드, 경로, 상태 코드가 한 줄씩 남는다.

### 5단계 (계속): 잘못된 Content-Type과 응답 시간

```bash
curl -s -i -X PUT -d '{"value": "lee"}' \
  http://127.0.0.1:8000/keys/user:2 | sed -n '1p;$p'
curl -s -v -X PUT -d '{"value": "lee"}' \
  http://127.0.0.1:8000/keys/user:2 2>&1 | grep '^> Content-Type'
curl -s -o /dev/null \
  -w '%{http_code} %{size_download}B %{time_total}s\n' http://127.0.0.1:8000/keys/user:1
```

확인: JSON 형식을 지정하지 않은 PUT은 `HTTP/1.1 400 BAD REQUEST`와 `{"error":"body must be {\"value\": any}"}`다. curl은 `-d`만 주면 `application/x-www-form-urlencoded`로 보내므로 `-H`로 형식을 알려야 한다. 마지막 명령은 `200 31B 0.001354s`처럼 상태 코드, 크기, 걸린 시간만 출력한다(시간은 실행마다 다르다).

### 6단계: requests로 같은 API 호출하기

```bash
# client.py (일부)
python client.py
```

확인: `PUT 200`(4단계에서 `user:1`이 이미 있었으므로 200), `GET 200 kim`, `DELETE 204`, `GET 404`가 차례로 나온다.

### 7단계: pytest로 API를 자동 확인하기

```bash
# test_kvd_rest.py (일부)
pip install pytest
python -m pytest -q test_kvd_rest.py
```

확인: `8 passed`가 나온다. test_client는 서버를 띄우지 않고 앱 함수에 요청을 직접 넣으므로 Terminal 1의 서버와 상관없이 돌아간다.

### 8단계: Gunicorn Worker 두 개로 실행하기

터미널 1에서 Ctrl+C로 본인의 Flask 개발 서버를 종료한 뒤 다음 명령으로 Gunicorn을 실행한다.

```bash
pip install gunicorn
gunicorn -w 2 -b 127.0.0.1:8001 kvd_rest:app
```

터미널 2에서 `ps -o pid,ppid,cmd --ppid 91337`을 실행한다. 91337 자리에는 터미널 1의 Listening at 줄에 표시된 실제 부모 프로세스 번호를 넣는다.

이어서 Terminal 2에서 PUT 한 번 뒤 같은 Key를 여덟 번 GET한다(이론 슬라이드 "상태를 Process 메모리에 두면 생기는 일"의 명령).

```bash
curl -s -X PUT -H 'Content-Type: application/json' \
  -d '{"value": "kim"}' http://127.0.0.1:8001/keys/user:1 -w '%{http_code}\n'
for i in 1 2 3 4 5 6 7 8; do
    curl -s -o /dev/null -w '%{http_code} ' http://127.0.0.1:8001/keys/user:1; done
```

부모 프로세스 아래에 Worker 두 개가 보인다. 새 서버에서 첫 PUT은 201이다. PUT을 받은 Worker에만 키가 있어 GET이 그 Worker에 도착하면 200, 다른 Worker에 도착하면 404가 온다. 여덟 번 모두 같은 응답이 올 수도 있다. 터미널 1에서 Ctrl+C로 직접 실행한 Gunicorn을 종료한다.

### 9단계 미션: 목록에 필터와 정렬 더하기

`kvd_rest.py`를 복사해 `kvd_rest2.py`를 만들고, `GET /keys`에 `prefix` 필터와 `sort` 정렬 쿼리 파라미터를 더한다.

- `prefix`: 그 문자열로 시작하는 Key만 돌려준다. `total`은 필터 뒤의 개수다.
- 기본값 `sort=key`는 오름차순, `sort=-key`는 내림차순이고, 그 밖의 `sort` 값은 400이다.
- `python kvd_rest2.py 8000`으로 새 서버를 시작한다. 필터를 적용하고 전체 개수를 계산한 뒤 정렬과 페이징을 적용한다.
- 확인: `user:1`~`user:3`, `item:01`~`item:02` 다섯 Key를 넣은 뒤 `GET /keys?prefix=user:&sort=-key&limit=2`가 `{"keys":["user:3","user:2"],"limit":2,"offset":0,"total":3}`이고, `GET /keys?sort=value`가 400 `sort must be key or -key`이면 성공이다.

테스트 파일을 `test_kvd_rest2.py`로 복사하고 복사본에서 `import kvd_rest`를 `import kvd_rest2 as kvd_rest`로 바꾼다. `python -m pytest -q test_kvd_rest2.py`로 기존 여덟 가지 동작을 확인한다.

## 자주 만나는 오류

4xx가 오면 요청을, 연결 자체가 되지 않으면 서버 Process와 포트를 먼저 확인한다.

| 메시지·증상 (일부) | 원인 | 해결 |
|---|---|---|
| `400 {"error":"body must be …"}` | 형식 오류, value 누락 | 헤더와 JSON 객체 확인 |
| 400 (값이 01) | 정수부 앞의 불필요한 0 | `"01"` 문자열로 |
| `405 METHOD NOT ALLOWED` | 정의하지 않은 메서드 | Allow 헤더 확인 |
| `Port 8000 is in use by another program` | 앞 단계 서버가 실행 중 | 본인 서버와 포트 확인 |
| curl 종료 코드 7, `ConnectionError` | 서버 중지 또는 포트 오류 | Terminal 1 확인 |
| `externally-managed-environment` | venv 밖에서 pip 실행 | `. .venv/bin/activate` |
