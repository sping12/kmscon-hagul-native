#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
work=$(mktemp -d /tmp/ko-install-XXXXXXXX)
trap 'rm -rf -- "$work"' EXIT
export work PATH="$work:$PATH"
sed -e "s|^alias_path=/etc|alias_path=$work/etc|" -e "s|^bin=.*|bin=$work/dummy|" -e "s|^settings=/etc|settings=$work/etc|" -e "s|/{etc,run}/|$work/{etc,run}/|" install.sh >"$work/install.sh"
cp kmscon-hangul@.service "$work/"
cd "$work"
printf '#!/bin/bash\nexit 0\n' >dummy
cat >sudo <<'END'
#!/bin/bash
if [[ $1 == rm && $2 == -- && $3 == "$work/etc/systemd/system/autovt@tty4.service" ]]; then
    exec rm -- "$3"
fi
[[ $1 == systemctl ]] || exit 1
"$@"
END
cat >systemctl <<'END'
#!/bin/bash
[[ $1 == daemon-reload ]] && exit 0
case "$1 $2 ${5:-}" in
    'show kmscon-hangul@tty4.service ExecStart') echo "{ path=$work/dummy ; }";;
    'show kmsconvt@tty4.service ExecStart') echo '/usr/bin/kmscon';;
    'show kmscon-hangul@tty4.service UnitFileState') cat state;;
    'show kmsconvt@tty4.service UnitFileState') echo "${stockstate:-enabled}";;
    'show getty@tty4.service UnitFileState') echo disabled;;
    'enable kmscon-hangul@tty4.service ') echo enabled >state;;
    'disable kmscon-hangul@tty4.service ') echo disabled >state;;
    *) exit 1;;
esac
END
chmod +x sudo systemctl dummy
echo disabled >state
if bash install.sh trial extra; then exit 1; fi
bash install.sh trial
if bash install.sh tty4; then exit 1; fi
[[ $(cat state) == disabled ]]
stockstate=disabled bash install.sh tty4
[[ $(cat state) == enabled ]]
if bash install.sh trial; then exit 1; fi
mkdir -p etc/systemd/system
link=etc/systemd/system/autovt@tty4.service
ln -s /usr/lib/systemd/system/kmscon-hangul@.service "$link"
bash install.sh restore
[[ ! -L $link ]]
ln -s /usr/lib/systemd/system/kmsconvt@.service "$link"
if stockstate=disabled bash install.sh tty4; then exit 1; fi
bash install.sh restore
[[ -L $link ]]
[[ $(cat state) == disabled ]]
mkdir -p etc/systemd/system/kmsconvt@tty4.service.d
legacy=etc/systemd/system/kmsconvt@tty4.service.d/90-hangul-native.conf
echo keep >"$legacy"
if bash install.sh trial; then exit 1; fi
[[ $(cat "$legacy") == keep ]]
grep -Fx 'Conflicts=getty@%i.service kmsconvt@%i.service' kmscon-hangul@.service
echo 'simulation OK'
