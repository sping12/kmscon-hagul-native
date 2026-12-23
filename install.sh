#!/usr/bin/env bash
# Arch Linux. 일반 사용자 권한으로 실행한다.
set -euo pipefail
cd -- "$(dirname -- "$0")"
die() { printf '%s\n' "$*" >&2; exit 1; }
unit=kmscon-hangul@tty4.service
stock=kmsconvt@tty4.service
bin=/opt/kmscon-hangul/bin/kmscon
pkg=kmscon-hangul-native
settings=/etc/kmscon/hangul-native.env
alias_path=/etc/systemd/system/autovt@tty4.service
template=/usr/lib/systemd/system/kmscon-hangul@.service
check_legacy() {
    local f
    for f in /{etc,run}/systemd/system/"$stock".d/90-hangul-native.conf; do
        [[ ! -e $f && ! -L $f ]] || die "이전 설정 발견. 이전 버전 폴더에서 bash install.sh restore 후 다시 실행하세요. $f"
    done
    local cmd
    cmd=$(systemctl show "$stock" --value -p ExecStart)
    [[ $cmd != *"$bin"* ]] || die '기존 서비스의 실행 경로를 먼저 복원하세요.'
}
status() {
    pacman -Q kmscon libhangul "$pkg" || true
    systemctl show "$stock" "$unit" -p Id -p ActiveState -p UnitFileState -p ExecStart
    local pid
    pid=$(systemctl show "$unit" --value -p MainPID)
    if [[ $pid =~ ^[1-9][0-9]*$ ]]; then
        printf '현재 실행 파일  '
        readlink "/proc/$pid/exe" || sudo readlink "/proc/$pid/exe" || true
    fi
    if [[ -t 0 ]]; then
        printf '현재 터미널 UTF-8 삭제 설정  '
        stty -a | grep -Eo -- '-?iutf8' || echo '확인 불가'
    fi
}
apply() {
    local effective state
    check_legacy
    [[ -x $bin ]] || die '먼저 bash install.sh 를 실행하세요.'
    "$bin" --version
    effective=$(systemctl show "$unit" --value -p ExecStart)
    [[ $effective == *"path=$bin "* ]] || die '한글 서비스 실행 경로가 예상과 다릅니다.'
    if [[ -e $settings || -L $settings ]]; then
        [[ -f $settings && ! -L $settings && $(stat -c %u "$settings") == 0 ]] ||
            die '설정 파일은 root 소유 일반 파일이어야 합니다.'
        [[ -z $(find "$settings" -perm /022 -print) ]] || die '설정 파일의 쓰기 권한을 확인하세요.'
    fi
    if [[ $1 == trial ]]; then
        state=$(systemctl show "$unit" --value -p UnitFileState)
        [[ $state == disabled ]] || die "시험 모드에 필요한 상태는 disabled입니다. 현재 $state"
        echo "시험 준비 완료. tty4 작업을 저장한 뒤 tty3 또는 GNOME에서 sudo systemctl start $unit 명령을 실행하세요."
    else
        local other
        for other in "$stock" getty@tty4.service; do
            state=$(systemctl show "$other" --value -p UnitFileState)
            case "$state" in
                disabled|masked|static|not-found) ;;
                *) die "$other 자동 시작 상태를 먼저 확인하세요. 현재 $state" ;;
            esac
        done
        if [[ -L $alias_path || -e $alias_path ]]; then
            [[ $(readlink "$alias_path") == "$template" ]] ||
                die "$alias_path 경로를 다른 서비스가 사용합니다. README를 확인하세요."
        fi
        sudo systemctl enable "$unit"
    fi
}
restore() {
    local state
    state=$(systemctl show "$unit" --value -p UnitFileState)
    case "$state" in
        enabled) sudo systemctl disable "$unit" ;;
        enabled-runtime) sudo systemctl disable --runtime "$unit" ;;
        disabled) ;;
        *) die "한글 서비스 상태를 확인하세요. $state" ;;
    esac
    # 일부 systemd 버전에서는 disable 후에도 인스턴스 별칭이 남는다.
    if [[ -L $alias_path && $(readlink "$alias_path") == "$template" ]]; then
        sudo rm -- "$alias_path"
        sudo systemctl daemon-reload
    fi
    echo "실행 중인 세션은 유지합니다. 기존 서비스로 전환하려면 작업 저장 후 다른 콘솔에서 sudo systemctl start $stock 명령을 실행하세요."
    echo '기존 서비스의 자동 시작을 직접 해제했다면 다시 enable 하세요.'
}
if (( $# > 1 )) && [[ $# != 2 || $1 != keys || -z ${2:-} ]]; then
    die '추가 인자는 keys event번호 명령에만 사용할 수 있습니다.'
fi
if (( $# )) && [[ -z $1 ]]; then die '빈 명령을 사용할 수 없습니다.'; fi
arg=${2:-}
set -- "${1:-install}"
case "$1" in
    install|build)
        (( EUID != 0 )) || die 'sudo 없이 일반 계정으로 실행하세요.'
        command -v pacman >/dev/null || die 'Arch Linux용 설치 스크립트입니다.'
        sudo pacman -S --needed base-devel
        work=$(mktemp -d "$PWD/.makepkg-XXXXXXXX")
        trap 'rm -rf -- "$work"' EXIT
        cp PKGBUILD native.patch korean.c korean.h ko-test.c ko-options.h tsm.patch ko-keys.c kmscon-hangul@.service "$work/"
        if [[ $1 == build ]]; then
            (cd "$work"; PKGDEST="$OLDPWD" makepkg -s --check)
        else
            (cd "$work"; makepkg -si --check)
            sudo systemctl daemon-reload
            "$bin" --version
            echo '설치 완료. 첫 시험은 bash install.sh trial, 영구 적용은 bash install.sh tty4'
        fi
        ;;
    trial|tty4) apply "$1" ;;
    keys)
        if [[ -z $arg ]]; then
            for path in /sys/class/input/event*/device/name; do
                [[ -r $path ]] || continue
                event=${path%/device/name}
                printf '%s  %s\n' "${event##*/}" "$(cat "$path")"
            done
            echo '키보드 장치 하나를 선택하고 bash install.sh keys event번호 를 실행하세요.'
        else
            [[ $arg =~ ^event[0-9]{1,7}$ ]] || die 'event번호만 입력하세요.'
            testbin=/opt/kmscon-hangul/libexec/ko-keys
            [[ -x $testbin ]] || die '먼저 설치하세요.'
            if [[ -r /dev/input/$arg ]]; then "$testbin" "$arg"; else sudo "$testbin" "$arg"; fi
        fi
        ;;
    apps)
        (( EUID != 0 )) || die '일반 사용자로 실행하세요.'
        testbin=/opt/kmscon-hangul/libexec/ko-test
        [[ -x $testbin ]] || die '먼저 설치하세요.'
        failed=0
        for app in bash vim nano; do
            timeout 15 "$testbin" "$app" || { rc=$?; if ((rc != 77)); then failed=1; fi; }
        done
        exit "$failed"
        ;;
    status) status ;;
    restore) restore ;;
    remove)
        check_legacy
        for svc in "$stock" "$unit"; do
            pid=$(systemctl show "$svc" --value -p MainPID)
            if [[ $pid =~ ^[1-9][0-9]*$ ]]; then
                running=$(sudo readlink "/proc/$pid/exe")
                [[ $running != "$bin"* ]] || die '한글 버전이 실행 중입니다. 기존 서비스로 전환하고 다시 실행하세요.'
            fi
        done
        restore
        sudo pacman -R "$pkg"
        ;;
    *) die 'bash install.sh [install|build|trial|tty4|keys|apps|status|restore|remove]' ;;
esac
