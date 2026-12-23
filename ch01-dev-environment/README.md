# 1강 오픈소스 개발 환경: 평균을 잘못 내는 stats.c 고치기

1강 "따라 해 보기"의 실행 순서다. 실습 VM에서 오늘 쓸 도구의 버전을 확인하고, 평균을 잘못 계산하는 `stats.c`를 make로 빌드한 뒤 gdb로 원인을 찾아 고친다. venv에 Package를 설치해 `requirements.txt`로 패키지 목록을 재현하고, 파일을 나눈 판을 패턴 규칙으로 빌드한 다음, 고친 결과를 `~/ch01` 로컬 Git 저장소에 Commit한다. 원격 저장소로 push하지는 않는다.

## 필요한 것

| 항목 | 값 |
|---|---|
| 서버 | 실습 VM (Ubuntu 24.04), 사용자 `student`, 프롬프트 `student@ossw` |
| 도구 | gcc 13.3, GNU Make 4.3, gdb 15.1, Python 3.12, Git 2.43 |
| Package | `python3.12-venv` (venv를 만들 때 필요), `requests==2.34.2` (4단계에서 venv에 설치) |
| 네트워크 | 4단계의 pip 설치에 인터넷 연결이 필요하다 |

## 이 폴더의 파일

| 파일 | 쓰는 단계 | 내용 |
|---|---|---|
| `stats.c` | 2, 3 | 표준 입력의 정수들로 개수와 평균을 출력한다. `average()`의 반복문이 `i = 1`부터 시작하는 버그가 있다 |
| `Makefile` | 2, 3 | `-Wall -Wextra -g -O0`으로 `stats`를 빌드한다. `clean` 규칙이 있다 |
| `split/` | 5 | 같은 프로그램을 나눈 판: `main.c`, `avg.c`, `avg.h`와 패턴 규칙(`%.o: %.c`)을 쓴 `Makefile` (`make test` 규칙 포함). 반복문은 고친 상태다 |

## 실행 순서

1단계는 자기 컴퓨터에서 VM에 접속하는 것부터 시작한다. 2단계에서 저장소를 받아 `~/ch01`로 복사한 뒤로는 따로 적지 않으면 모두 `~/ch01`에서 실행한다.

### 1단계: VM 접속과 도구 확인

```bash
ssh student@<VM 주소>
gcc --version | head -1
make --version | head -1
gdb --version | head -1
python3 --version; git --version
```

확인: gcc 13.3.0, GNU Make 4.3, GNU gdb 15.1, Python 3.12.3, git 2.43.0이 나온다. `<VM 주소>`는 자기 VM의 주소로 바꾼다. 버전이 조금 달라도 되지만, 명령을 찾을 수 없다는 오류는 해결하고 넘어간다.

### 2단계: make로 빌드하고 실행하기

`~/ch01`이 아직 없는 상태에서 시작한다. 이미 저장소를 복제했다면 clone 대신 `git -C ~/oss-dev pull --ff-only`로 갱신한다. 아래 이름과 이메일은 이 실습 저장소에만 적용하는 예시다. Makefile과 소스를 확인하고 실행한다.

```bash
cd ~
git clone https://github.com/nam-jaehyun/oss-dev
cp -r ~/oss-dev/ch01-dev-environment ~/ch01 && cd ~/ch01
git init -q -b main
git config user.name "Kim Student"
git config user.email "student@example.com"
git add Makefile README.md stats.c split
git status --short
git commit -qm "Start from lab files"
make
printf '10 20 30\n' > in.txt
./stats < in.txt; echo "exit=$?"
```

확인: `make`가 `gcc -Wall -Wextra -g -O0 -o stats stats.c`를 실행한다. 10, 20, 30을 넣으면 `count=3 avg=16.67`, `exit=0`이 나온다. 평균은 20이어야 하므로 어딘가 틀렸다. `~/ch01`은 이 단계에서 로컬 Git 저장소가 된다.

### 3단계: gdb로 버그 찾기

```bash
gdb -q ./stats
```

gdb 프롬프트 `(gdb)`에서 다음을 차례로 입력한다.

```text
break average
run < in.txt
next
next
print i
print a[0]@n
```

확인: `average`의 Breakpoint에서 멈춘 뒤 `next` 두 번이면 `sum += a[i];` 줄에 오고, `print i`는 `$1 = 1`, `print a[0]@n`은 `$2 = {10, 20, 30}`이다. `i`가 0이 아니라 1부터 시작해 첫 값 10이 빠졌다. gdb는 `quit`으로 끝낸다.

### 3단계 (계속): 고치고 다시 확인하기

```bash
sed -i 's/int i = 1/int i = 0/' stats.c
git diff
make
printf '10 20 30\n' | ./stats
printf '5\n' | ./stats; printf '1 2\n' | ./stats
```

확인: `git diff`에 `-    for (int i = 1; i < n; i++)`와 `+    for (int i = 0; i < n; i++)`가 보인다. 다시 빌드하면 `count=3 avg=20.00`이고, 경계 입력은 `count=1 avg=5.00`, `count=2 avg=1.50`이다.

### 4단계: venv에 Package 설치하고 라이선스 확인

```bash
python3 -m venv .venv && source .venv/bin/activate
python -m pip install requests==2.34.2
pip freeze | tee requirements.txt
pip show requests | grep -i license
```

확인: `requests` 하나를 설치했는데 `pip freeze`에 `certifi`, `charset-normalizer`, `idna`, `requests==2.34.2`, `urllib3` 다섯 개가 나온다. `requests`의 라이선스는 `Apache-2.0`이다. 함께 설치된 Package의 버전은 설치 시점에 따라 다를 수 있다.

### 4단계 (계속): 새 venv에서 같은 환경 만들기

```bash
deactivate
python3 -m venv .venv2 && source .venv2/bin/activate
pip install -q -r requirements.txt
pip freeze | diff - requirements.txt && echo same
deactivate
```

확인: `same`은 두 가상 환경의 `pip freeze` 출력이 같다는 뜻이다. 운영체제와 Python 자체의 버전은 별도로 확인한다.

### 5단계: 파일을 나눠 make로 빌드하기

```bash
cd split && ls
make
touch avg.c; make
make test
```

확인: 처음 `make`는 `main.c`와 `avg.c`를 각각 `-c`로 컴파일한 뒤 `gcc -o stats main.o avg.o`로 링크한다. `touch avg.c` 뒤에는 `avg.c`만 다시 컴파일되고 `main.c`는 그대로다. `make test`는 `count=3 avg=20.00`을 출력한다.

### 6단계: .gitignore 쓰고 Commit하기

```bash
cd ~/ch01
printf 'stats\n*.o\n.venv/\n.venv2/\n' > .gitignore
git status --short
git add .gitignore stats.c requirements.txt
git commit -m "Fix loop start in average"
```

확인: `git status --short`에 `stats`, `*.o`, `.venv`, `.venv2`가 보이지 않고 ` M stats.c`, `?? .gitignore`, `?? in.txt`, `?? requirements.txt`만 나온다. 설치 목록이 다섯 줄이면 `3 files changed, 10 insertions(+), 1 deletion(-)`이다. .gitignore 네 줄, 설치 목록 다섯 줄과 반복문 한 줄이 추가되고 이전 반복문 한 줄이 빠진다. Commit Hash는 실행할 때마다 다르다.

### 7단계: 새 복제본에서 빌드하기

홈 디렉터리에서 `ch01-check`가 아직 없는지 확인한다. 이미 있으면 다른 이름을 정해 두 명령에 함께 적용한다.

```bash
cd ~
git clone ch01 ch01-check
cd ch01-check && make
printf '10 20 30\n' | ./stats
git status --short
```

확인: 홈 디렉터리(`~`)에서 `ch01`을 `ch01-check`로 clone해 `make` 한 번으로 빌드하면 `count=3 avg=20.00`이 나온다. Commit한 파일만으로 결과를 다시 만들 수 있다는 뜻이다. 마지막 `git status --short`에는 빌드한 stats가 표시되지 않는다.

## 자주 만나는 오류

| 메시지 (일부) | 원인 | 해결 |
|---|---|---|
| `missing separator` | Recipe 줄이 공백으로 시작 | 줄 앞을 Tab으로 바꾼다 |
| `No symbol table is loaded` | `-g` 없이 gcc로 빌드함 | `-g`를 넣어 다시 빌드한다 |
| `ensurepip is not available` | `python3-venv`가 없음 | `sudo apt install python3.12-venv` |
| `not a git repository` | 저장소 밖에서 실행함 | `cd ~/ch01`로 이동한다 |
