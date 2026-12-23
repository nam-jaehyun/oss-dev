# 3강 Shell Script 프로그래밍: 로그 분석 명령을 logreport.sh로 묶기

3강 "따라 해 보기"의 실행 순서다. 2강에서 한 줄씩 입력하던 로그 분석 명령을 `logreport.sh` 하나로 묶은 결과를 실행해 보며, 실행 권한, 인자 검사와 종료 상태, 반복문, bash -x와 shellcheck로 하는 디버깅, case 문, cron을 차례로 확인한다. 마지막 미션에서는 사용자별 자원 사용량을 보여 주는 스크립트를 혼자 만든다.

## 필요한 것

| 항목 | 값 |
|---|---|
| 서버 | 실습 VM (Ubuntu 24.04), 프롬프트 `student@ossw` |
| 도구 | GNU bash 5.2, GNU Awk, GNU coreutils, nano, ShellCheck |
| 데이터 | 2강 폴더의 가상 접속 로그 2,000줄을 복사한다 |

## 이 폴더의 파일

| 파일 | 쓰는 단계 | 내용 |
|---|---|---|
| `gen_access_log.py` | 참고 | 2강 가상 로그의 생성 원리를 보여 주는 예제 |
| `hello.sh` | 1 | 첫 스크립트. 사용자 이름과 오늘 날짜를 출력한다 |
| `logreport.sh` | 2, 3, 5, 7 | 접속 로그 요약 보고서. `-n 개수` 옵션, 인자 검사(사용법 오류는 2, 없는 파일은 1), 200·404·500 응답 수와 전체 요청 기준 IP 순위 |
| `readconf.sh` | 4 | `app.conf`를 `while read`로 한 줄씩 읽어 `key -> value`로 출력한다 |
| `app.conf` | 4 | 가상 쇼핑몰 API 서버의 설정 파일 |
| `buggy.sh` | 5 | 500 오류가 100건을 넘을 때만 알려야 하는데 항상 알리는 스크립트 (5번째 줄에 버그) |
| `calc.sh` | 6 | case 문으로 만든 정수 계산기. 곱하기는 `x`로 쓴다 |
| `hourly.sh` | 7 | 예약용 스크립트. 자신의 폴더로 이동해 `reports/`에 보고서를 저장한다 |

`*.sh` 파일은 실행 권한 없이 들어 있다. 1단계에서 권한 오류를 먼저 본 뒤 실행할 파일의 내용을 확인하고 `chmod u+x`로 소유자에게 실행 권한을 준다. `buggy.sh`는 읽기 전용 예제로만 사용한다.

## 실행 순서

홈에서 시작한다. `~/ch03`이 이미 있으면 다른 새 이름을 정하고 이후에도 그 이름을 쓴다. 준비 후에는 새 복사본에서 진행한다.

### 준비: 실습 파일 받기

```bash
git clone https://github.com/nam-jaehyun/oss-dev
# 이미 받아 두었다면 clone 대신 git -C ~/oss-dev pull --ff-only
cp -r ~/oss-dev/ch03-shell-script ~/ch03
cd ~/ch03 && ls
```

이미 받은 저장소는 로컬 변경이 없는지 확인한 뒤 clone 대신 위 주석의 명령으로 갱신한다.

### 1단계: 첫 스크립트 실행하기

```bash
cp -n ~/oss-dev/ch02-regex-text/access.log .
./hello.sh
chmod u+x hello.sh logreport.sh readconf.sh calc.sh hourly.sh
ls -l hello.sh
./hello.sh
```

확인: 처음 `./hello.sh`는 `Permission denied`로 실패한다. 초기 권한이 `-rw-r--r--`이면 `chmod u+x` 뒤에는 권한이 `-rwxr--r--`가 되고, `hello, student`와 오늘 날짜(`today: 2026-12-13` 꼴)가 나온다.

### 2단계: 인자 검사와 종료 상태 확인하기

```bash
./logreport.sh; echo "exit=$?"
./logreport.sh nofile.log; echo "exit=$?"
sed -n '15,19p' logreport.sh
```

확인: 인자가 없으면 `usage: ./logreport.sh [-n count] logfile`과 `exit=2`, 없는 파일이면 `error: no such file: nofile.log`와 `exit=1`이다. `sed -n '15,19p'`는 `-n` 값이 1~9999인지 확인하고 인자 개수를 검사하는 부분을 보여 준다.

### 3단계: logreport.sh로 보고서 만들기

```bash
./logreport.sh -n 5 access.log | sed -n '5,10p'
./logreport.sh access.log > report.txt
head -2 report.txt
```

확인: `-n 5`이면 `== top 5 IP` 아래에 IP 다섯 개가 나오고 1위는 `356 203.0.113.42`다. 201 응답 287건은 전체 요청 건수와 IP 집계에만 들어간다. 새 파일 `report.txt`로 저장하면 화면에는 아무것도 나오지 않고, 파일 첫 두 줄은 `== access.log (2000 lines)`, `status 200: 1393`이다.

### 4단계: 반복문으로 여러 파일과 설정 처리하기

```bash
mkdir logs && awk -F: '{print > ("logs/hour-" $2 ".log")}' access.log
for f in logs/hour-2?.log; do
    awk '$9==500{n++}END{print FILENAME,n+0}' "$f"
done
./readconf.sh
```

확인: `hour-20`부터 `hour-22`까지는 0이고 `logs/hour-23.log`만 114다. `readconf.sh`는 `host -> 127.0.0.1`, `port -> 8080`, `log_dir -> /var/log/shop`, `debug -> true`를 출력한다.

### 5단계: 비교식 고치기와 실행 추적

원본 `buggy.sh`에서 `> 100`은 파일 100을 만들거나 덮어쓸 수 있다. 원본을 실행하지 않고 읽은 뒤 새 파일 `fixed.sh`에서 수정한다.

```bash
sed -n '4,5p' buggy.sh
cp -n buggy.sh fixed.sh
nano fixed.sh
```

4행과 5행을 다음 두 줄로 바꾼다.

```bash
n=$(awk '$9==500{n++}END{print n+0}' < "$log") || exit 1
if [ "$n" -gt 100 ]; then
```

수정한 두 줄을 확인하고 아래 명령을 실행한다. `bash -x`는 명령을 실행하며 변수 값을 보여 주므로 민감한 정보가 없는 실습 입력만 쓴다.

```bash
sed -n '4,5p' fixed.sh
bash -n fixed.sh && bash -x fixed.sh access.log 2>&1 | tail -3
bash fixed.sh logs/hour-22.log
```

전체 로그는 114건이므로 `too many errors: 114`가 나온다. 22시 파일은 0건이라 아무 알림도 나오지 않는다.

### 5단계 (계속): ShellCheck로 비교하기

```bash
shellcheck -f gcc buggy.sh; echo "exit=$?"
shellcheck -f gcc fixed.sh; echo "exit=$?"
```

원본의 SC2071은 비교 연산자, SC2086은 따옴표에 관한 진단이다. 수정본에서 두 진단이 사라지는지 확인한다. 버전에 따라 진단 문구가 다를 수 있다.

### 6단계: case로 만든 계산기 실행하기

```bash
./calc.sh 12 + 30
./calc.sh 7 / 2
./calc.sh 7 x 6
./calc.sh 7 * 6
./calc.sh 1 / 0; echo "exit=$?"
```

입력은 최대 아홉 자리의 십진 정수로 제한한다. 음수는 앞에 -를 붙이며 0 이외에는 맨 앞에 0을 쓰지 않는다.

확인: `12 + 30`과 `7 x 6`은 42, `7 / 2`는 3이다. `7 * 6`은 `*`가 현재 디렉터리의 파일 이름들로 바뀌어 사용법 오류가 난다. `1 / 0`은 `error: divide by zero`와 `exit=1`이다.

### 7단계: cron 주기 읽기와 보고서 실행 확인

다섯 칸은 분, 시, 일, 월, 요일 순서다. `* * * * *`는 매분, `0 * * * *`는 매시 정각, `*/10 * * * *`는 10분마다를 뜻한다. 첫 명령은 예시만 표시한다. 실제 예약은 변경하지 않고 스크립트를 한 번 실행한다.

```bash
echo '* * * * * /home/student/ch03/hourly.sh'
cat hourly.sh
./hourly.sh
ls reports
```

`reports/report-2026-12-13-195401.txt`처럼 날짜와 시각을 붙인 파일이 생긴다. 스크립트의 `set -C`는 같은 이름의 일반 파일을 덮어쓰지 않도록 한다.

### 8단계 미션: 사용자별 자원 사용량 스크립트

`ps`의 출력으로 유효 사용자별로 실습 VM에서 보이는 프로세스 수와 RSS 합계(KiB)를 보여 주는 `resource.sh`를 만든다.

- `./resource.sh 사용자`이면 그 사용자만, 인자 없이 `./resource.sh`이면 ps에 나타난 사용자별 합계를 출력한다. 공유 메모리가 중복 집계될 수 있다.
- `id`로 계정 존재 여부를 먼저 확인한다. 계정은 있으나 프로세스가 없으면 0으로 표시한다. 없는 사용자면 오류 메시지를 내고 `exit 1`로 끝난다. 힌트: `ps -u 이름 -o rss=`
- 확인: `./resource.sh student`가 `student       5 procs    17056 KiB` 꼴로, `./resource.sh nobody_user`가 `error: no such user: nobody_user`로 끝나면 성공이다. Process 수와 메모리 값은 실행 시점마다 다르다.

## 자주 만나는 오류

`bash -n`으로 문법부터 확인하고 내용과 입력을 검토한 안전한 예제에만 `bash -x`를 쓴다.

| 메시지·증상 (일부) | 원인 | 해결 |
|---|---|---|
| `./hello.sh: Permission denied` | 실행 비트가 없음 | `chmod u+x hello.sh` |
| `Command 'name' not found` | `=` 양쪽에 공백 | `name=kvd`처럼 붙여 쓴다 |
| `[ 114 ]` 처럼 조건이 항상 참 | 숫자 비교에 `>` 사용 | `-gt`, `-lt` 사용 |
| ``syntax error near unexpected token `fi'`` | `then`이 빠짐 | `bash -n`으로 줄 확인 |
| 인자 개수가 이상함 (usage) | `*` 가 파일 이름으로 바뀜 | `x`를 쓴다 |
| `unbound variable` | `set -u`에서 미설정 변수 참조 | 변수 이름 확인, `${1:-기본값}` |
