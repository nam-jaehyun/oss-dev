# 13강 CI/CD Pipeline과 Jenkins: push마다 도는 kvd Pipeline

kvd의 변경이 테스트, 정적 분석, 품질 판정, 응답 시간 검사에 어떤 영향을 주는지 확인한다. 처음에는 Jenkins에서 빌드를 시작하고, 이후에는 변경을 한 번에 하나씩 전송한다. 각 빌드 결과를 확인한 뒤 다음 단계로 넘어간다.

## 준비할 환경

- 개인 실습 VM에 Ubuntu 24.04, 메모리 8 GiB 이상, Git, Python 3.12와 venv, curl, Docker Engine과 Compose v2를 준비한다. 자료 내려받기와 플러그인 설치에는 인터넷이 필요하다.
- 실습용 VM에서만 내장 노드에 직접 빌드를 맡긴다. 신뢰할 수 있는 수업 코드와 예제 데이터만 사용한다. 운영 계정이나 다른 사람의 프로젝트와 공유하지 않는다.
- Jenkins와 SonarQube는 VM의 127.0.0.1에서만 접근한다. 실습 화면은 VM 안의 브라우저에서 연다. 인증과 비밀 값 입력은 화면 공유 및 녹화를 중지하고 진행한다.
- SonarQube Community Build의 호스트 요구 사항을 갖춘 개인 VM을 사용한다. 기동 전에 `sysctl vm.max_map_count fs.file-max`로 각각 524288 이상, 131072 이상인지 확인한다. 컨테이너의 nofile 한도는 131072 이상, 스레드 한도는 8192 이상이어야 한다. Compose에 nofile·nproc 한도를 지정했으며 호스트 제한도 충족해야 한다. 부족하면 실습 VM 관리자에게 설정을 요청한다. [공식 Linux 요구 사항](https://docs.sonarsource.com/sonarqube-community-build/server-installation/pre-installation/linux)을 확인한다.

### 준비

배포된 `ch13-cicd-jenkins` 폴더를 홈의 새 폴더 `~/ch13`로 복사한다. 같은 이름이 있다면 새 이름을 정해 실습 내내 같은 복사본을 사용한다. 저장소를 이용할 때는 홈에서 `git clone https://github.com/nam-jaehyun/oss-dev`로 받거나 로컬 변경이 없는 기존 복제본에서 `git pull --ff-only`로 갱신한다. 수업과 같은 버전의 폴더를 복사한다.

### 1단계. 세 서비스 시작

`docker compose ls -a`, `docker ps -a`, `docker volume ls`와 `ss -ltn`으로 기존 kvd13 프로젝트와 볼륨, jenkins와 sonarqube 이름, 포트 8080과 9000이 비어 있는지 확인한다. 충돌하면 기존 자원에 연결하지 않고 새 실습 환경을 사용한다. 일반 사용자로 아래 명령을 한 줄씩 실행한다. 새 폴더 생성에 실패하면 진행하지 않는다.

```bash
cd ~/ch13/ci
mkdir ../repos
export LAB_UID=$(id -u) LAB_GID=$(id -g)
docker compose up -d --build
docker compose ps --services --status running
docker compose images
docker compose exec sonarqube cat /proc/self/limits
curl -fsS http://127.0.0.1:9000/api/system/status
curl -s -o /dev/null -w "%{http_code}\n" http://127.0.0.1:8080/login
docker stats --no-stream jenkins sonarqube
free -m
```

재현성을 위해 docker compose images의 이미지 ID, Jenkins와 SonarQube 버전, 플러그인 버전 및 Python 패키지 설치 목록을 실습 기록에 남긴다. 운영에서는 검증된 버전이나 Digest를 고정한다. 이동하는 태그는 같은 이름이어도 내용이 변경될 수 있다. 세 서비스 gitrepo, jenkins, sonarqube가 실행 중이고 SonarQube가 UP, Jenkins 로그인 화면이 HTTP 200이면 시작할 수 있다. 초기화 중에는 상태 조회만 다시 한다. 새 셸에서 Compose를 사용하려면 ci 폴더에서 LAB_UID와 LAB_GID를 다시 지정한다.

`ci/compose.yaml`은 Jenkins와 SonarQube를 같은 네트워크에 연결한다. 별도의 내부망에는 Jenkins와 gitrepo만 연결한다. Git 서비스는 `../repos`를 읽기 전용으로 마운트하며 실습용 kvd.git만 제공한다. Git 포트를 호스트에 공개하지 않는다. `ci/Dockerfile`의 gitserver와 controller가 각 이미지의 빌드 대상이다.

### 2단계. 초기 설정

- Jenkins는 `http://127.0.0.1:8080`에서 초기 설정 마법사를 따른다. 본인의 새 컨테이너에서만 화면에 표시된 위치의 초기 잠금 해제 값을 확인한다. 관리자 계정을 만들고 Jenkins URL을 저장한다. Pipeline, Git, JUnit, Credentials Binding, SonarQube Scanner 플러그인이 활성화돼 있는지 확인한다.
- SonarQube는 `http://127.0.0.1:9000`에서 초기 로그인을 마치고 관리자 비밀번호를 변경한다. 로컬 프로젝트를 만들고 프로젝트 키는 `kvd`, 기본 브랜치는 `main`으로 설정한다.
- 두 서비스는 서로 다른 비밀번호를 사용한다. 토큰을 포함한 화면이나 출력은 공유하지 않는다.

### 3단계. VM 안의 저장소와 로컬 테스트

새 복사본에 기존 .git 디렉터리가 없고 `~/ch13/repos`가 비어 있는지 확인한다. 1강의 로컬 Git 설정은 이 저장소로 전달되지 않으므로 작성자 정보를 여기서 다시 설정한다.

```bash
git init -q --bare -b main ~/ch13/repos/kvd.git
cd ~/ch13/kvd
git init -q -b main
git config user.name "Kim Student"
git config user.email "student@example.com"
ls -a
git add .gitignore Jenkinsfile kvd load_check.py requirements.txt sonar-project.properties tests
git diff --cached --stat
```

실습 파일만 스테이징됐는지 확인한다. .venv와 분석 보고서, 인증 정보는 포함하지 않는다.

```bash
git commit -m "kvd REST API와 Jenkinsfile"
git remote add origin ../repos/kvd.git
git remote get-url --push origin
```

전송 대상이 이 VM의 `../repos/kvd.git`인지 확인한 뒤 진행한다.

```bash
git push -u origin main
git log --oneline
python3 -m venv .venv
.venv/bin/python -m pip install -r requirements.txt
.venv/bin/python -m pytest -q --cov=kvd --cov-report=term-missing
```

Flask 테스트 클라이언트로 확인하는 기본 테스트는 8개다. `python -m pytest`는 현재 디렉터리를 모듈 검색 경로에 추가한다. 보고서의 Stmts, Miss와 Missing을 보고 실행하지 않은 코드를 찾는다. 예를 들어 63개 중 3개가 빠졌다면 문장 커버리지는 60 ÷ 63 ≈ 95.2%다. 실제 줄 번호와 비율은 해당 실행의 보고서를 읽는다.

### 4단계. Jenkins Job과 첫 빌드

새 Pipeline Job을 만들고 다음 값을 사용한다. `ci/kvd-job.xml`은 이 설정에 대응하는 예시다.

| 항목 | 값 |
|---|---|
| 이름 | kvd |
| Definition | Pipeline script from SCM |
| SCM | Git |
| Repository URL | `git://gitrepo/kvd.git` |
| Branch Specifier | `*/main` |
| Script Path | `Jenkinsfile` |

Build Now를 누른다. 처음에는 Jenkinsfile을 불러와 폴링을 설정한다. Test 단계에서는 `.venv/bin/pytest`를 직접 실행한다. 패키지 경로가 잡히지 않는 환경에서는 `ModuleNotFoundError: No module named 'kvd'`가 발생한다. 이때 분석, 품질 판정과 부하 측정은 실행되지 않는다. 패키지를 이미 찾는 환경이라면 아직 설정하지 않은 분석 도구 단계에서 멈출 수 있다. Console Output에서 처음 실패한 단계와 오류를 확인한다.

### 5단계. 품질 판정 연동

| 위치 | 설정 |
|---|---|
| SonarQube 프로젝트 | kvd의 분석 권한이 있는 계정으로 만료일을 정해 Project Analysis Token을 발급한다. |
| Jenkins Credentials | 분석 토큰은 `sonar-token`, 별도로 생성한 웹훅 서명용 비밀 값은 `sonar-webhook`이라는 두 Secret text 항목에 보관한다. |
| Jenkins 관리의 Tools | SonarScanner CLI 설치 항목을 `KvdScanner`로 등록한다. 현재 서버 및 실행 환경과 호환되는 CLI 버전을 선택한다. |
| Jenkins 관리의 System | SonarQube 서버 이름은 `LocalSonar`, 주소는 `http://sonarqube:9000`, 자격 증명은 `sonar-token`으로 설정한다. |
| SonarQube 프로젝트 Webhooks | `http://jenkins:8080/sonarqube-webhook/`에 마지막 슬래시까지 포함한다. 서명용 비밀 값은 `sonar-webhook`에 보관한 값과 일치시킨다. |
| Quality Gates | 실습용 `kvd-gate`에 전체 코드 Coverage 80% 미만을 실패 조건으로 지정하고 kvd 프로젝트에만 연결한다. 추가로 적용되는 조건이 있다면 각각의 결과도 확인한다. |

사설 주소 검사를 유지한다. 웹훅 주소가 차단되면 해당 버전에서 실습 Jenkins 목적지만 허용할 수 있는지 확인한다. 네트워크 대역 전체를 허용하지 않는다. 도구나 서버 이름이 다르면 Jenkinsfile이 설정을 찾지 못한다. 분석 요청을 전송한 뒤 품질 판정은 최대 5분간 기다린다.

### 6단계. 변경을 한 번에 하나씩 확인

작업 폴더는 `~/ch13/kvd`다. 첫 변경은 pytest 설정이다. 같은 이름의 파일이 없는지 확인하고 다음을 실행한다.

```bash
cp ../step6/pytest.ini .
cat pytest.ini
.venv/bin/pytest -q
git add pytest.ini
git commit -m "pytest 모듈 경로 설정"
git push
```

`pythonpath = .`은 테스트 수집 시 프로젝트 폴더를 검색 경로에 넣는다. Jenkins는 1분마다 변경을 조회하지만 실제 시작 시각은 달라질 수 있다. Build, Test, SonarQube Analysis, Quality Gate, Load Test의 순서로 결과를 확인한다. Test는 report.xml과 coverage.xml을 생성한다. `sonar-project.properties`가 분석 대상과 커버리지 파일 위치를 지정한다. Build 로그의 Python 버전을 확인한다. Jenkinsfile은 실제 venv의 major.minor 버전을 SonarScanner에 전달하므로 VM의 Python 버전과 혼동하지 않는다.

게이트가 OK이면 `load_check.py`가 루프백의 임시 포트에서 서버를 시작하고 PUT과 GET을 번갈아 순차 요청 1,000건을 보낸다. 상태 코드와 본문이 예상과 다르거나 p99가 20 ms를 초과하면 실패한다. 동시 접속 처리량을 측정하는 테스트와는 구분한다.

#### 테스트가 없는 기능 추가

앞선 빌드가 끝나면 `git status --short`로 작업 폴더가 깨끗하고 기본 앱이 이미 커밋돼 있는지 확인한다. 편집 중인 파일이 있으면 복사하지 않는다.

```bash
cp ../step6/app.py kvd/app.py
git diff -- kvd/app.py
.venv/bin/pytest -q --cov=kvd --cov-report=term-missing
```

내보내기와 가져오기 기능만 추가됐는지 검토하고 기존 테스트가 통과하면 변경을 전송한다.

```bash
git add kvd/app.py
git commit -m "키 내보내기와 가져오기 추가"
git push
```

예를 들어 83개 중 64개를 실행했다면 약 77.1%다. 실제 게이트에서는 SonarQube가 표시하는 전체 코드 Coverage와 실패 조건을 확인한다. 80% 미만으로 ERROR가 되면 부하 측정은 건너뛴다. 로컬 측정과 SonarQube가 집계하는 범위가 다를 수 있다.

#### 전송 전 검사

```bash
cat ../hooks/pre-push
sh ../hooks/pre-push
```

위 명령은 현재 작업 폴더에서 훅을 직접 시험한다. 새로 만든 실습 저장소에서만 기본 훅 경로를 사용하는지 확인한다. `git config --get core.hooksPath`가 별도 경로를 반환하거나 기존 훅이 있으면 그대로 둔다. 기본 경로에 기존 훅이 없을 때만 다음과 같이 설치할 수 있다.

```bash
test ! -e .git/hooks/pre-push && test ! -L .git/hooks/pre-push &&
  install -m 755 ../hooks/pre-push .git/hooks/pre-push
```

예를 들어 신규 PUT이 201 대신 200을 반환하면 test_put_then_get이 실패하고 훅이 전송을 중단한다. 로컬 작업 폴더와 전송할 커밋이 다를 수 있으므로 Jenkins에서도 같은 테스트를 실행한다.

### 7단계. 새 API의 테스트 작성

`tests/test_export_import.py`에 네 가지 테스트를 작성한다. 이 파일에서도 `from kvd.app import app, store`로 가져온 뒤 각 테스트 전에 `store.clear()`와 `app.test_client()`로 독립된 상태를 준비한다.

1. 빈 상태와 값이 있는 상태에서 GET /export의 count와 items를 확인한다.
2. POST /import에 잘못된 items나 유효하지 않은 키를 보내 400과 기존 값 유지를 확인한다.
3. 정상 입력으로 201과 imported를 확인하고 같은 키를 다시 보내 409와 기존 값 유지를 확인한다.
4. `/import?overwrite=true`로 기존 값을 바꾸고 GET으로 확인한다.

```bash
.venv/bin/pytest -q --cov=kvd --cov-report=term-missing
git add tests/test_export_import.py
git diff --cached
```

테스트 12개가 통과하고 의도한 파일만 포함됐다면 `git commit -m "내보내기와 가져오기 검증"`과 `git push`를 차례로 실행한다. 전체 커버리지, 게이트 결과, p99, 최종 빌드 상태를 확인한다. 실습 후에는 처음 사용한 ci 폴더에서 본인의 프로젝트를 `docker compose stop`으로 중지할 수 있다.
