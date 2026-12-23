# Arch Linux native Hangul build for kmscon. Keep the distribution package.
pkgname=kmscon-hangul-native
pkgver=10.1.3
pkgrel=5
pkgdesc='Parallel kmscon build with native libhangul input and preedit'
arch=(x86_64)
url='https://github.com/kmscon/kmscon'
license=(MIT)
depends=(kmscon 'libhangul>=0.2.0' libxkbcommon xkeyboard-config systemd-libs
         libdrm mesa libglvnd fontconfig freetype2 pango dbus zlib glibc)
makedepends=(meson ninja python git systemd)
options=(!lto !debug)
source=("kmscon-$pkgver.tar.gz::https://codeload.github.com/kmscon/kmscon/tar.gz/refs/tags/v$pkgver"
        'libtsm-4.8.0.tar.gz::https://codeload.github.com/kmscon/libtsm/tar.gz/refs/tags/v4.8.0'
        native.patch korean.c korean.h ko-test.c ko-options.h tsm.patch ko-keys.c kmscon-hangul@.service)
sha256sums=('e4695251af0ea8584bcd9eb5e426ecdee4b2ef76fb826a9e39c56fc482021e9e'
            '50811e9e94fc798eb5dcbaff20f81067c942ec47f329f91bbe4caeb35a61ff05'
            '615d3df18aa8474cd735f71d45ea06bb49c6f524fc9c39fee7e864bd55086f21'
            'c3f38ca783d24148178d579e2eacc78c5d4c2f46243f2b3efcd45d454ca555e6'
            '7cbfb493350be5896f71ff67c81ca291678a3ddca1d6b48c866bfba9a061dc82'
            '77d8fc104a200e58689eebf37607ad8811082d33963dee783491091fcb82012e'
            'ded84fa40015d44b9a21df6450e3bf463fb6bdf8c94905623eaedee9fe7a3a44'
            'd877d3754fbd58e7e658dc08a3baa8f9700edbc0a6616ea4ce593be0bba54564'
            'a92cccc7115ea2f256592af34850c36d8e5d018ea0b272a4c25b42e82d687a25'
            '260a8a6cb4f869e14f2766c43f1e2240d4b8a49920e64663b0757ea8ac3fc777')

prepare() {
    cd "$srcdir/kmscon-$pkgver"
    patch -Np1 --fuzz=0 < "$srcdir/native.patch"
    cp "$srcdir"/{korean.c,korean.h,ko-test.c,ko-options.h,ko-keys.c} src/
    cp -r "$srcdir/libtsm-4.8.0" subprojects/libtsm
    patch -d subprojects/libtsm -Np1 --fuzz=0 < "$srcdir/tsm.patch"
}

build() {
    meson setup build "kmscon-$pkgver" --prefix=/opt/kmscon-hangul \
        --libdir=lib --sysconfdir=/etc --buildtype=release \
        --wrap-mode=nodownload --force-fallback-for=libtsm \
        -Dlibtsm:tests=false -Dtests=false -Ddocs=disabled -Dwerror=false \
        -Dfont_pango=enabled -Dvideo_drm2d=enabled -Dvideo_drm3d=enabled \
        -Drenderer_gltex=enabled -Ddbus=enabled
    meson compile -C build
}

check() {
    meson test -C build --print-errorlogs korean-native korean-key-filter
    build/src/ko-test syllables
    build/src/kmscon --version
}

package() {
    local stage="$srcdir/stage" prefix=/opt/kmscon-hangul
    DESTDIR="$stage" meson install -C build --no-rebuild
    install -Dm644 "$srcdir/kmscon-hangul@.service" "$pkgdir/usr/lib/systemd/system/kmscon-hangul@.service"
    install -Dm755 "$stage$prefix/bin/kmscon" "$pkgdir$prefix/bin/kmscon"
    install -dm755 "$pkgdir$prefix/lib/kmscon"
    install -m755 "$stage$prefix/lib/kmscon/"*.so "$pkgdir$prefix/lib/kmscon/"
    install -Dm755 "$stage$prefix/libexec/ko-test" "$pkgdir$prefix/libexec/ko-test"
    install -Dm755 "$stage$prefix/libexec/ko-keys" "$pkgdir$prefix/libexec/ko-keys"
    local licences="$pkgdir/usr/share/licenses/$pkgname"
    install -Dm644 "kmscon-$pkgver/COPYING" "$licences/kmscon"
    install -Dm644 libtsm-4.8.0/COPYING "$licences/libtsm"
    install -Dm644 libtsm-4.8.0/LICENSE_htable "$licences/htable"
    install -Dm644 libtsm-4.8.0/external/wcwidth/LICENSE.txt "$licences/wcwidth"
}
