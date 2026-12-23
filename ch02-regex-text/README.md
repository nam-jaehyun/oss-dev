# 2강 정규표현식과 텍스트 처리: 접속 로그로 장애의 세 질문에 답하기

2강 "따라 해 보기"의 실행 순서다. "어젯밤 11시쯤 주문이 계속 실패했다"는 문의를 받았고, 단서는 가상 쇼핑몰 웹 서버의 접속 로그 `access.log`(2,000줄) 하나뿐이다. grep, sort, uniq, awk로 "언제, 어떤 요청에서, 어느 IP에서"의 세 질문에 답하고, sed로 설정 파일을 고친 뒤 awk와 xargs로 로그를 시간대별로 나눠 압축한다.

## 필요한 것

| 항목 | 값 |
|---|---|
| 서버 | 실습 VM (Ubuntu 24.04, Bash), 프롬프트 `student@ossw` |
| 도구 | GNU grep 3.11, GNU sed 4.9, GNU Awk 5.2, gzip |
| 데이터 | 가상의 접속 로그. IP는 문서용 대역(192.0.2.0/24, 198.51.100.0/24, 203.0.113.0/24)만 쓴다 |

## 이 폴더의 파일

| 파일 | 쓰는 단계 | 내용 |
|---|---|---|
| `gen_access_log.py` | 참고 | 가상 로그 생성 원리를 살펴보는 예제. 실습에는 제공된 로그를 쓴다 |
| `access.log` | 1~7 | 시간순으로 저장된 가상 로그 2,000줄(Combined Log Format) |
| `app.conf` | 5 | 가상 쇼핑몰 API 서버의 설정 파일(`host`, `port`, `log_dir`, `debug`). sed로 고친다 |

## 실행 순서

홈에서 시작한다. `~/ch02`가 이미 있으면 다른 새 이름을 정하고 이후 경로에도 같은 이름을 쓴다. 준비를 마친 뒤에는 이 복사본 안에서 진행한다.

### 준비: 실습 파일 받기

```bash
git clone https://github.com/nam-jaehyun/oss-dev
# 이미 받아 두었다면 clone 대신 git -C ~/oss-dev pull --ff-only
cp -r ~/oss-dev/ch02-regex-text ~/ch02
cd ~/ch02 && ls
```

이미 받은 저장소는 로컬 변경이 없는지 확인한 뒤 clone 대신 위 주석에 있는 명령으로 갱신한다. 복사본에서 실습하므로 파일을 고쳐도 저장소는 그대로 남는다.

### 1단계: 실습 로그의 형식 확인하기

```bash
test -s access.log
wc -l access.log
head -1 access.log
```

확인: `2000 access.log`이고, 첫 줄은 `203.0.113.42 - - [12/Dec/2026:00:00:59 +0900] "POST /api/login HTTP/1.1" 200 310 "-" "curl/8.5.0"`이다.

### 2단계: grep으로 오류 줄 세기

```bash
grep -c ' 500 ' access.log
awk '$9 == 500' access.log | wc -l
grep -c '" 404 ' access.log
grep -c 'wp-login' access.log
```

확인: `' 500 '`과 `$9 == 500` 모두 114건이다. 공백으로 감싼 500은 응답 크기에도 나올 수 있으므로 상태 코드 판정에는 `$9`를 쓴다. 404는 206줄, `wp-login`은 29줄이다.

### 3단계: IP별 요청 수와 500 분포 보기

```bash
grep -oE '^[0-9.]+' access.log | sort | uniq -c |
  sort -rn | head -3
awk '$9 == 500 {print $1}' access.log | sort | uniq -c |
  sort -rn | head -3
```

확인: 전체 요청 순위는 `203.0.113.42`(356), `192.0.2.11`(208), `198.51.100.4`(189)이고, 500 순위의 1위도 `203.0.113.42`(20)다. 여러 IP에서 500이 관측된다. 어떤 요청에서 발생했는지 메서드와 경로를 확인한다.

### 4단계: awk로 상태 코드와 시간대 집계하기

```bash
awk '{print $9}' access.log | sort | uniq -c
awk '$9 == 500 {print substr($4, 14, 4) "0"}' access.log |
  sort | uniq -c
```

확인: 상태 코드는 200이 1393, 201이 287, 404가 206, 500이 114줄이다. 500은 `23:00`(34), `23:10`(35), `23:20`(45)에만 나온다.

### 4단계 (계속): 시간대 표와 500 오류의 주소

```bash
awk '{h=substr($4,14,2); t[h]++; if ($9==500) e[h]++}
    END {for (h in t) printf "%s시 %5d %4d\n", h, t[h], e[h]+0}' access.log |
  sort | tail -3
awk '$9 == 500 {print substr($6,2),$7}' access.log | sort | uniq -c
awk '$9 == 500 {print $1}' access.log | sort -u | wc -l
```

확인: 23시는 요청 269건에 오류 114건이고 21시, 22시는 오류가 0이다. 500은 모두 `POST /api/orders` 요청에서 나왔고, 500을 받은 IP는 전체 15곳 중 14곳이다.

### 5단계: sed로 설정 파일 고치기

텍스트 편집용 예제이며 서버를 실행할 필요는 없다. 새 복사본에서 첫 명령은 한 번만 실행한다. 17쪽에서 이미 적용했다면 .bak을 보존하기 위해 두 번째 sed부터 진행한다.

```bash
sed -i.bak -e 's/^port=.*/port=9090/' \
    -e 's/^debug=true$/debug=false/' app.conf
sed -i 's|^log_dir=/var/log/shop$|log_dir=/srv/shop/log|' app.conf
cat app.conf
```

확인: `cat app.conf`에 `port=9090`, `log_dir=/srv/shop/log`, `debug=false`가 보인다. 결과가 이상하면 `cp app.conf.bak app.conf`로 되돌린다.

### 6단계: 시간대별로 나누고 xargs로 압축하기

```bash
# logs가 없는 새 작업 폴더에서 진행한다
mkdir logs
awk -F: '{print > ("logs/hour-" $2 ".log")}' access.log
ls logs | wc -l
wc -l logs/hour-{22..23}.log
grep -lZ '/\.env' logs/*.log | xargs -0 -r gzip -k --
ls logs | grep -c '\.gz$'
```

확인: `logs`에 파일 24개가 생기고, `hour-22.log`는 79줄, `hour-23.log`는 269줄이다. `/.env`를 요청한 줄이 든 파일 19개가 `.gz`로 압축되며 원본도 남는다.

### 7단계: 세 질문의 답 정리하기

앞 단계의 출력에서 세 질문의 답을 한 줄씩 적고, 각 답 옆에 그 답을 낸 명령을 함께 적는다.

| 질문 | 답 | 근거 |
|---|---|---|
| 언제부터? | 23:00 ~ 23:29 | 500이 10분마다 34, 35, 45건 (4단계 awk 집계) |
| 무엇이? | POST /api/orders | 주문 API가 500을 114건 반환 (4단계 awk 집계) |
| 어느 IP에서? | 전체 IP 15개 중 14개 | 사용자 수와 원인은 추가 확인 필요 (3·4단계 집계) |

시간순 로그에서 첫 500 응답은 23:00:31, 마지막은 23:29:51이다(UTC+9). 실제 장애의 시작과 복구 시각은 추가 자료로 확인해야 한다.

```bash
awk '$9==500 {print substr($4,14)}' access.log | sed -n '1p;$p'
```

## 자주 만나는 오류

텍스트 처리 명령은 문법이 틀려도 오류 없이 0이나 엉뚱한 결과를 낼 수 있으므로, 결과를 꼭 확인한다.

| 메시지·증상 (일부) | 원인 | 해결 |
|---|---|---|
| `grep -E '\d{3}'`가 숫자를 못 찾음 | ERE에서 `\d`의 의미가 보장되지 않음 | `[0-9]` 사용 또는 `grep -P` |
| `grep '([0-9]{1,3}\.){3}'` 결과가 0 | BRE에서 `(` `{` 가 글자 | `-E`를 붙인다 |
| ``unknown option to `s'`` | 경로의 `/` 가 구분자와 겹침 | `s\|A\|B\|` 처럼 구분자 변경 |
| `unexpected newline or end of string` | awk 중괄호를 닫지 않음 | `'{print $9}'` 짝 확인 |
| `awk "{print $1}"`이 줄 전체 출력 | 셸의 `$1`이 비어 있음 | 작은따옴표로 감싼다 |
| `wc: my: No such file or directory` | xargs가 공백에서 나눔 | `find -print0 \| xargs -0` |
