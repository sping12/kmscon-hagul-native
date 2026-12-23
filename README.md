# kmscon-hangul-native 0.5

## 읽기에 앞서
chat-gpt를 이용하여 작성된 프로그램입니다. 개인의 역량으로 작성된 것이 아닙니다. 또한 아직 라이선스가 확인되지 않은 버전입니다. 그리고 아래의 gpt가 말하는 0.4버전은 신경쓰지 마시길 바랍니다. 그거 올리지 않았습니다.

## 이하 gpt가 작성한 readme


Arch Linux x86_64용 kmscon 한글 입력 패치입니다. 패키지 버전은 10.1.3-5입니다. 기본 kmscon을 보존하고 /opt/kmscon-hangul 아래에 별도 빌드를 설치합니다. 공식 배포판과 구분되는 실기기 시험용 버전입니다.

한/영을 누르고 gksrmf를 입력하면 파란 배경에 **ㅎ → 하 → 한**이 보입니다. r을 누르는 순간 앞의 한이 앱으로 전달되고, 이어지는 **ㄱ → 그 → 글**은 다음 글자가 시작되거나 사용자가 확정할 때까지 커서에 보입니다. 화면 표시를 위해 앱에 가짜 삭제 키를 보내지 않습니다.

## v0.5 서비스 이름 분리

한글판은 `kmscon-hangul@tty4.service`, 공식판은 `kmsconvt@tty4.service`입니다. 입력 코드와 환경 설정은 v0.4와 같습니다. 한글판은 공식판의 서비스 파일이나 실행 경로를 수정하지 않습니다. 같은 tty에서 한글판을 시작하면 Conflicts 설정에 의해 실행 중인 공식판이나 getty가 종료됩니다. 모든 전환은 tty4 작업을 저장한 뒤 tty3 또는 GNOME에서 하세요.

**v0.4 등의 trial 또는 tty4 설정을 적용했다면** 먼저 이전 버전 폴더에서 `bash install.sh restore`를 실행하세요. 이전 스크립트가 관리하던 설정만 복원합니다. 공식판을 다시 실행하려면 `sudo systemctl restart kmsconvt@tty4.service`를 사용하세요. 새 버전의 trial과 tty4는 이전 설정이 남아 있으면 중단합니다. 예전 설정을 사용하지 않았다면 이 단계는 생략합니다.

## 처음 설치할 때

이미 tty4에서 기본 kmsconvt@tty4.service를 사용하고 한글이 표시되는 환경을 기준으로 작성했습니다. tty3 또는 GNOME 터미널에서 작업하고, tty4의 작업을 먼저 저장하세요. 한글 출력에 문제가 있다면 먼저 기본 kmscon의 글꼴과 UTF-8 로캘을 확인하세요.

GitHub에 올릴 때는 압축을 풀고 **폴더 안의 파일 전체를 저장소 루트에** 올리세요. 패치 파일은 공백, 탭, 줄바꿈이 중요하니 파일 그대로 올리는 편이 좋습니다. 아래 YOUR_ID는 자신의 GitHub 계정으로 바꾸세요. 압축을 풀어 직접 설치한다면 처음 두 줄을 생략합니다.

```bash
git clone https://github.com/YOUR_ID/kmscon-hangul-native.git
cd kmscon-hangul-native
bash install.sh
bash install.sh trial
```

일반 사용자로 실행합니다. 의존 패키지와 설정 적용 시에만 sudo를 사용합니다. 첫 명령은 base-devel 확인 후 makepkg -si --check로 빌드·검사·설치를 수행합니다. 원본 소스 다운로드에 인터넷 연결이 필요합니다. 빌드만 하려면 bash install.sh build를 사용하세요. 의존 패키지는 설치될 수 있습니다.

trial은 실행 경로와 설정을 검사하고 시작 명령을 안내합니다. 설치와 검사만으로는 실행 중인 서비스나 자동 시작 설정이 바뀌지 않습니다. 검사가 성공하면 다음 명령을 실행하세요.

```bash
sudo systemctl start kmscon-hangul@tty4.service
bash install.sh status
```

한글판의 현재 실행 파일은 /opt/kmscon-hangul/bin/kmscon입니다. Ctrl+Alt+F4로 확인하세요. 시험만 했다면 재부팅 시 원래 자동 시작 설정이 적용됩니다.

### 선택 사항인 자동 시작

시험에 성공한 뒤에만 변경하세요. `systemctl is-enabled kmsconvt@tty4.service`로 기존 상태를 기록하세요. 기존 공식판이 enabled였다면 `sudo systemctl disable kmsconvt@tty4.service`로 자동 시작을 해제한 후 `bash install.sh tty4`를 실행합니다. 현재 세션은 유지됩니다. 다른 getty 설정이나 autovt 별칭과 충돌하면 강제 덮어쓰지 마세요. 일부 환경에서는 disable 후에도 /etc/systemd/system/autovt@tty4.service 링크가 남습니다. 이때는 기존 자동 시작을 복구하고 우선 시험 방식만 사용하세요. 한글판 자동 시작에 실패하면 `bash install.sh restore` 후 원래 enabled였던 공식판을 `sudo systemctl enable kmsconvt@tty4.service`로 복구하세요.

## 키보드 진단과 프로그램 검사

설치를 마친 뒤 서비스 변경 전에도 실행할 수 있습니다. 아래 event5는 예시이므로 첫 명령의 목록에서 키보드에 해당하는 실제 장치 번호를 선택하세요. tty3 등에서 본인 소유의 장치를 검사하세요.

```bash
bash install.sh keys
bash install.sh keys event5
bash install.sh apps
```

키 진단은 선택한 장치에 읽기 권한이 없을 때만 sudo를 사용합니다. 8초 동안 한/영 키 한 개를 한 번 눌렀다가 떼세요. 진단하는 동안 다른 입력은 하지 마세요. 키보드 입력을 가로막지 않으므로 다른 프로그램도 키를 받습니다. 커널의 EVIOCSMASK를 사용해 키 이벤트 중 122와 100만 골라 누름·뗌·반복 횟수를 셉니다. 파일에 기록하지 않습니다. 필터 적용이 실패하면 읽기를 중단합니다.

- 122만 눌리면 전용 한/영 키입니다. 오른쪽 Alt를 원래대로 쓰려면 KMSCON_KEEP_RALT=1을 고려하세요.
- 100만 눌리면 오른쪽 Alt입니다. 처음에는 기본값으로 시험하세요. 오른쪽 Alt 단축키도 필요하면 KMSCON_RALT_TAP=1을 선택합니다.
- 한 번만 눌렀는데 둘 다 나오면 기본값에서 두 번 전환될 수 있습니다. 일반 US 배열에서는 KMSCON_KEEP_RALT=1을 먼저 시험하세요. XKB 자체가 오른쪽 Alt를 Hangul로 매핑한 경우에는 키맵도 확인하세요. 빠른 연속 입력을 무시하는 시간 필터는 적용하지 않았습니다.
- 아무것도 나오지 않으면 다른 키보드 장치나 키맵, 장치 접근 상태를 확인하세요. 여러 장치가 한 키보드 이름을 공유할 수 있습니다.

apps는 일반 사용자로 실행하세요. 별도 PTY와 임시 디렉터리에서 프로그램을 실행합니다. 한글가를 조합하면서 받침을 지우고, 확정된 가를 지운 뒤 공백과 대문자 A를 붙입니다. 저장 결과가 ‘한글 A’와 줄바꿈 한 개로 정확히 일치하는지 확인합니다. Vim과 nano는 편집기에서 직접 저장하며 Bash는 Readline 결과를 파일에 씁니다. 설치되지 않은 프로그램은 SKIP으로 표시합니다. 현재 서비스의 환경 설정과 사용자별 설정은 불러오지 않습니다. xterm-256color와 C.UTF-8을 쓰는 격리된 시험이므로 실제 tty4 화면과 사용자별 단축키도 별도로 확인하세요.

### 선택 기능의 적용 범위

**삭제 잔상** — cat에서 한글을 확정하고 지웠을 때 화면에만 글자가 남는 경우 KMSCON_WIDE_ERASE=1을 시험하세요. PTY가 ICANON·ECHO·ECHOE·IUTF8을 사용하고 삭제 키가 일치하며 기본 화면에서 실제 Backspace 직후 200ms 이내에 BS → 공백 → BS가 도착하는 경우에만 보정합니다. 커서 바로 앞의 두 칸짜리 현대 한글 또는 호환 자모를 검사합니다. 앱에 추가 삭제 키를 보내지 않습니다. 줄 경계, 빠른 연속 삭제, 동시 출력, 다른 에코 형식은 일부 보정이 생략될 수 있습니다. 커널 에코와 우연히 같은 프로그램 출력은 완전히 구분할 수 없어서 기본값을 꺼 두었습니다. 이미 정상적인 환경에서는 켜지 마세요.

**오른쪽 Alt** — 단독 전환 옵션은 XKB가 Alt_R로 인식하는 키에만 적용합니다. 누르는 순간이 아닌 떼는 순간에 전환하므로 빠르게 다음 키와 겹쳐 누르면 단축키로 처리될 수 있습니다. 키보드 조합만을 대상으로 하며 마우스 제스처는 판별하지 않습니다. AltGr이나 사용자 지정 배열에는 KMSCON_KEEP_RALT=1로 원래 동작을 유지하는 쪽이 안전합니다.

**암호창** — SSH 안의 원격 프롬프트와 자체 비표준 입력 창은 완전히 판별할 수 없습니다. 이런 환경에서는 한글 전환 단축키 자체를 보존하려면 KMSCON_KEEP_SHIFT_SPACE=1을 사용하세요. 암호를 입력하기 전 Ctrl+Shift+Space로 취소하고 커서 숨김 상태의 미리보기는 꺼 두세요. 커서 숨김 미리보기보다 한글 차단과 미리보기 숨김 설정이 우선합니다.

## tty4에서 확인할 것

빈 셸에서 cat을 실행하고 한/영 키를 누른 뒤 테스트합니다. cat의 경우 한 줄을 확정하면 입력 에코와 프로그램 출력으로 같은 줄이 두 번 보일 수 있습니다. 종료는 빈 줄에서 Ctrl+D입니다.

| 조작 | 예상 결과 |
|---|---|
| 한/영, 오른쪽 Alt, Shift+Space 중 하나 | 조합을 확정하고 한영 전환 |
| g → k → s → r → m → f | ㅎ → 하 → 한 → 한ㄱ → 한그 → 한글 |
| 위 상태에서 Backspace 3번 | 한그 → 한ㄱ → 한 |
| 한글을 입력한 뒤 한/영으로 확정하고 Backspace, Enter | 한 글자 ‘한’만 앱에 전달 |
| 한글 모드에서 rkqt, 공백 | 값 |
| 한글 모드에서 Shift+r, k, s, Backspace | 까 |
| Ctrl+Shift+Space | 미완성 음절 폐기, 영문 복귀. 앱에 취소 키를 보내지 않음 |
| Esc | 조합 확정 후 영문 복귀. 앱에 Esc 전달 |
| Ctrl+C, Ctrl+U | 조합 폐기 후 제어 키 전달 |
| 일반 화면에서 Enter | 조합 확정 후 영문 복귀 |
| 대체 화면에서 Enter | 조합 확정 후 한글 모드 유지 |

이후 nano와 Vim 삽입 모드에서 줄 끝, 맨 아래 행, 중간 삽입, 긴 문장, 스크롤, 다른 VT로의 전환도 확인하세요. 일반 셸과 편집기는 **기본·대체 화면 사용 여부**로 구분합니다. 앱 이름으로 판단하지 않습니다.

### 입력 상태와 개인정보

- **암호를 입력하기 전 Ctrl+Shift+Space를 누르세요.** 이 키는 미확정 음절만 버립니다. 이미 전달된 문자는 되돌릴 수 없습니다. Esc나 한/영은 마지막 음절을 확정하므로 취소 용도로 쓰지 마세요.
- 로컬 PTY의 표준 줄 입력(ICANON)에서 ECHO가 꺼져 있거나 상태 확인에 실패하면 입력기를 비활성화합니다. 일반 편집기와 Bash Readline도 사용하는 비표준 입력 상태에서는 기본적으로 미리보기를 허용합니다. SSH의 원격 암호창이나 자체 입력창은 자동 구별할 수 없습니다. 민감한 환경에서는 아래 설정을 검토하세요.
- 활성 프로세스 그룹 변경 감지, 대체 화면 진입·복귀, 터미널 비활성화, 세션 종료 시 미확정 음절을 폐기하고 영문으로 전환합니다. VT 전환이나 화면 절전 시 마지막 글자가 사라질 수 있으니 필요하면 한/영으로 확정한 후 이동하세요. 같은 프로세스 그룹과 같은 화면을 사용하는 앱 내부 전환은 감지하지 못할 수 있습니다.
- 화면 복사나 스크롤백에는 미확정 글자가 들어가지 않습니다. 기본 설정에서는 커서를 숨긴 앱과 스크롤백에서 미리보기를 숨깁니다. 마지막 열에서는 다음 줄 첫 두 칸으로, 마지막 행 끝에서는 마지막 두 칸으로 표시 위치를 옮깁니다. 원격 에코 지연이나 비동기 출력 때문에 표시 위치가 잠시 달라질 수 있습니다.

## 설정 변경

기본 설정으로 먼저 시험하세요. 설정 파일이 없다면 아래 첫 명령으로 예제를 복사합니다. 이미 있다면 복사를 생략하세요. systemd가 읽으므로 root 소유로 유지하고 일반 사용자 쓰기 권한을 허용하지 마세요.

```bash
sudo install -Dm644 hangul-native.env.example /etc/kmscon/hangul-native.env
sudoedit /etc/kmscon/hangul-native.env
```

수정 후에는 작업을 저장하고 다른 콘솔에서 tty4 서비스를 재시작하세요. 모든 옵션의 기본값은 0입니다. 사용하려는 옵션만 1로 바꿉니다.

| 옵션 | 1일 때 |
|---|---|
| KMSCON_KEEP_RALT | 오른쪽 Alt의 기존 XKB 동작 유지. 별도 한/영 키가 있는 키보드에 적합 |
| KMSCON_KEEP_SHIFT_SPACE | Shift+Space를 앱에 전달 |
| KMSCON_KEEP_ENTER | 기본 화면에서도 Enter 이후 한글 유지 |
| KMSCON_HIDE_PREEDIT | 모든 조합 미리보기 숨김 |
| KMSCON_HIDE_RAW_PREEDIT | 비표준 입력에서 로컬 에코가 꺼진 경우에만 미리보기 숨김 |
| KMSCON_STRICT_NOECHO | 로컬 에코가 꺼지면 한글 입력 자체를 차단. Readline, 편집기에서도 차단될 수 있음 |
| KMSCON_WIDE_ERASE | 표준 줄 편집의 한글 삭제 잔상 보정 |
| KMSCON_RALT_TAP | 오른쪽 Alt를 단독으로 눌렀다 뗄 때만 전환. KEEP_RALT가 우선 |
| KMSCON_HIDDEN_CURSOR_PREEDIT | 커서가 숨겨져도 조합 글자만 표시. 민감한 환경에서는 꺼 두세요. |
| KMSCON_CTRL_C_ENGLISH | Ctrl+C 전달과 함께 영문으로 복귀 |
| KMSCON_CTRL_H | 조합 중 Ctrl+H로 자모 삭제. 조합이 없으면 앱에 전달 |

Ctrl+Shift+Space는 전용 취소 단축키로 예약됩니다. 오른쪽 Alt와 Shift+Space를 원래대로 설정해도 이 단축키는 유지됩니다.

## 복구 및 제거

tty4 작업을 저장한 다음 tty3 또는 GNOME에서 실행하세요.

```bash
bash install.sh restore
sudo systemctl start kmsconvt@tty4.service
bash install.sh status
```

restore는 한글판의 자동 시작을 해제합니다. 공식판을 시작하면 한글판이 종료됩니다. 공식판의 자동 시작을 직접 해제했었다면 `sudo systemctl enable kmsconvt@tty4.service`로 되돌리세요. 패키지 제거는 공식판으로 돌아간 후 `bash install.sh remove`로 진행합니다. 로그는 `journalctl -b -u kmscon-hangul@tty4.service`로 확인하세요.

두 서비스는 같은 kmscon 10.x 설정을 사용합니다. 11.x TOML 전용 설정과 호환되지 않습니다. 공식 서비스에 직접 추가한 실행 인자와 drop-in은 한글판에 상속되지 않습니다.

## 개발 및 검증

서비스 전환 관련 스크립트 검사는 `bash test-install.sh`로 실행합니다. 임시 폴더에서 모의 실행하며 마지막에 simulation OK가 표시되면 성공입니다. 아래의 입력기 검증 기록은 코드가 동일한 v0.4 기준입니다.

- korean.c 및 korean.h에 두벌식 조합·확정·취소를 분리했습니다. ko-options.h가 환경 설정을 읽습니다. native.patch가 kmscon의 키 이벤트, PTY, 세션, 렌더러와 연결합니다. 입력할 때는 기존 PTY 하나만 사용합니다.
- Linux KEY_HANGEUL과 KEY_RIGHTALT를 XKB 보조키 처리 전에 인식합니다. 표준 영문 QWERTY 자판 및 현대 한글 두벌식 기준입니다. 세벌식과 한자 변환은 지원하지 않습니다.
- 화면 전체를 임시 복사하지 않고 bbulk와 gltex가 같은 함수를 통해 조합 두 칸만 덮어 그립니다. 확정 글자만 UTF-8로 전달합니다. PTY 초기화 시 IUTF8을 켜지만 앱이 이후 변경할 수 있습니다. 표준 터미널 줄 편집에서 전각 문자의 시각적 삭제 폭은 실제 환경에서 확인하세요.
- ko-test.c가 내부 키 이벤트, libhangul, 실제 PTY, 프로세스 그룹 변경, 화면 전환 및 렌더러에 전달되는 셀을 검사합니다. 분할 수신을 가정해 한 바이트씩 읽고 제한 시간을 둡니다. 입력 장치나 GPU 없이 빌드 과정에서 실행됩니다.
- 개발 환경에서는 Arch의 libhangul 0.2.0-1과 Linux PTY를 사용해 최종 통합 검사 1,000회와 현대 한글 11,172자 전체 조합 및 확정 검사가 통과했습니다. Bash Readline·Vim Tiny 9.1·GNU nano 8.4에서 임시 파일 저장 결과가 일치했습니다. 키 진단은 필터의 분류 로직만 시험했습니다. 메모리 접근 및 정의되지 않은 동작 검사도 통과했습니다. 누수 검사는 제외했습니다. 서비스 변경과 복구는 모의 환경에서 검증했습니다. 실제 Arch의 makepkg 및 pacman 설치, 실제 서비스 시작, 물리 키보드, GPU, 로그인·SSH 화면은 별도 검증이 필요합니다.
- PKGBUILD는 kmscon 10.1.3과 libtsm 4.8.0 소스를 내려받아 SHA-256을 확인합니다. 이 빌드는 공식 kmscon의 새 버전을 자동 추적하지 않습니다. 변경한 로컬 파일의 체크섬은 코드를 검토한 뒤 pacman-contrib의 updpkgsums로 갱신하세요. 원본 다운로드의 체크섬 불일치는 원인을 확인해야 합니다.

tsm.patch는 빌드에 사용하는 전용 libtsm 소스에만 적용됩니다. 시스템 libtsm은 바꾸지 않습니다. 원본 변경 시 두 패치를 함께 재검토하세요.

업스트림 소스는 [kmscon](https://github.com/kmscon/kmscon/releases/tag/v10.1.3), [libtsm](https://github.com/kmscon/libtsm/tree/v4.8.0), [libhangul](https://github.com/libhangul/libhangul)에서 확인할 수 있습니다.
