#!/usr/bin/env bash
# Assemble the Linux / Steam Deck release of the EU launcher variant.
#
#   sudo apt install debootstrap xz-utils wget file
#   bash eu/launcher/make_release.sh <version>
#
# Output in eu/dist/release/: a .tar.gz and an AppImage of the same folder. Both
# hold the program, the sources (without RecompFrontend) and the build tools as
# an Ubuntu 24.04 root file system (glibc 2.39). No ROM, no game code.
#
# Asks for sudo once, to create that root file system. It is kept and reused;
# REBUILD_ROOTFS=1 creates it again.
#
# Environment: UBUNTU_MIRROR, APPIMAGETOOL, ALLOW_DIRTY=1, NO_APPIMAGE=1
set -euo pipefail

EU_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
REPO="$(cd "$EU_DIR/.." && pwd)"
VERSION="${1:-}"
OUT="$EU_DIR/dist/release"
WORK="$OUT/work"
ROOTFS="$WORK/rootfs"
ARCHIVE="$WORK/rootfs.tar.xz"
MIRROR="${UBUNTU_MIRROR:-http://archive.ubuntu.com/ubuntu}"
TOOL="${APPIMAGETOOL:-$HOME/tools/appimagetool-x86_64.AppImage}"
TOOL_URL="https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage"
NAME="thermic64-recomp-$VERSION-linux-x86_64"
PACKAGES=(build-essential clang lld cmake ninja-build pkg-config git ca-certificates
          python3 python3-venv rsync file binutils-mips-linux-gnu
          libsdl2-dev libfreetype-dev libgtk-3-dev libvulkan-dev)

die() { echo "Error: $*" >&2; exit 1; }
[[ "$VERSION" =~ ^[0-9A-Za-z._-]+$ ]] || die "usage: bash eu/launcher/make_release.sh <version>"
cd "$REPO"
if [ -z "${ALLOW_DIRTY:-}" ] && [ -n "$(git status --porcelain --ignore-submodules=dirty)" ]; then
    die "Uncommitted changes. Commit them first (or ALLOW_DIRTY=1 for a test)."
fi
mkdir -p "$WORK"

in_root() {
    sudo chroot "$ROOTFS" /usr/bin/env -i PATH=/usr/sbin:/usr/bin:/sbin:/bin HOME=/root \
        LANG=C.UTF-8 DEBIAN_FRONTEND=noninteractive "$@"
}
unmount_proc() {
    if mountpoint -q "$ROOTFS/proc"; then sudo umount "$ROOTFS/proc"; fi
}

if [ ! -f "$ARCHIVE" ] || [ -n "${REBUILD_ROOTFS:-}" ]; then
    command -v debootstrap > /dev/null || die "debootstrap missing (sudo apt install debootstrap)"
    trap unmount_proc EXIT
    unmount_proc
    mountpoint -q "$ROOTFS/proc" && die "$ROOTFS/proc is still mounted"
    sudo rm -rf --one-file-system "${ROOTFS:?}"
    echo "=== creating the Ubuntu 24.04 root file system ==="
    sudo debootstrap --variant=minbase noble "$ROOTFS" "$MIRROR"
    printf 'deb %s %s main universe\n' "$MIRROR" noble "$MIRROR" noble-updates "$MIRROR" noble-security \
        | sudo tee "$ROOTFS/etc/apt/sources.list" > /dev/null
    sudo cp --remove-destination /etc/resolv.conf "$ROOTFS/etc/resolv.conf"
    sudo mount -t proc proc "$ROOTFS/proc"
    in_root apt-get update
    in_root apt-get install -y --no-install-recommends "${PACKAGES[@]}"
    echo "=== splat ==="
    sudo cp "$REPO/lib/Pilotwings64Decomp/requirements.txt" "$ROOTFS/tmp/requirements.txt"
    in_root python3 -m venv /opt/splat
    in_root /opt/splat/bin/pip install -q -r /tmp/requirements.txt
    in_root dpkg-query -W | sudo tee "$ROOTFS/opt/packages.txt" > /dev/null
    in_root apt-get clean
    unmount_proc
    sudo rm -rf --one-file-system "${ROOTFS:?}/var/lib/apt/lists" "${ROOTFS:?}/tmp/requirements.txt"
    sudo mkdir -p "$ROOTFS/var/lib/apt/lists"
    # Nothing of the build machine in the archive.
    sudo truncate -s 0 "$ROOTFS/etc/resolv.conf" "$ROOTFS/etc/hostname"
    sudo rm -rf --one-file-system "${ROOTFS:?}/root/.cache"
    # The player unpacks this without root, and must be able to remove it again.
    sudo chmod -R u+rwX,go+rX "$ROOTFS"
    cp "$ROOTFS/opt/packages.txt" "$WORK/packages.txt"
    echo "=== compressing (takes a while) ==="
    sudo tar --numeric-owner -C "$ROOTFS" --exclude='./proc/*' --exclude='./dev/*' -cf - . \
        | xz -T0 > "$ARCHIVE.part"
    mv "$ARCHIVE.part" "$ARCHIVE"
fi

echo "=== release folder ==="
FOLDER="$OUT/$NAME"
rm -rf "${FOLDER:?}"
python3 eu/launcher/Thermic64 --make-folder "$FOLDER"
cp "$ARCHIVE" "$FOLDER/rootfs.tar.xz"
sha256sum "$ARCHIVE" | cut -c1-12 > "$FOLDER/rootfs.id"
[ -f "$WORK/packages.txt" ] && cp "$WORK/packages.txt" "$FOLDER/rootfs-packages.txt"
cp "$REPO/LICENSE" "$REPO/THIRD_PARTY_NOTICES.md" "$FOLDER/"

found="$(find "$FOLDER" -type f \( -iname '*.z64' -o -iname '*.n64' -o -iname '*.v64' -o -iname 'pilotwings*.elf' \))"
[ -z "$found" ] || die "ROM or ELF files in the release folder: $found"
[ -z "$(ls -A "$FOLDER/source/lib/RecompFrontend" 2> /dev/null)" ] || die "RecompFrontend must not be shipped."

echo "=== tar.gz ==="
tar -C "$FOLDER" -czf "$OUT/$NAME.tar.gz" .

if [ -z "${NO_APPIMAGE:-}" ]; then
    echo "=== AppImage ==="
    if [ ! -f "$TOOL" ]; then
        mkdir -p "$(dirname "$TOOL")"
        wget -q -O "$TOOL.part" "$TOOL_URL"
        mv "$TOOL.part" "$TOOL"
    fi
    chmod +x "$TOOL"
    APPDIR="$WORK/AppDir"
    rm -rf "${APPDIR:?}"
    cp -a "$FOLDER" "$APPDIR"
    cat > "$APPDIR/AppRun" << 'RUN'
#!/bin/sh
HERE="$(dirname "$(readlink -f "$0")")"
exec python3 "$HERE/Thermic64" "$@"
RUN
    chmod +x "$APPDIR/AppRun"
    cat > "$APPDIR/Thermic64.desktop" << 'DESKTOP'
[Desktop Entry]
Type=Application
Name=Thermic64: Recompiled
Exec=Thermic64
Icon=Thermic64
Categories=Game;
Terminal=false
DESKTOP
    cp "$EU_DIR/launcher/Thermic64.png" "$APPDIR/Thermic64.png"
    ARCH=x86_64 "$TOOL" --appimage-extract-and-run "$APPDIR" "$OUT/$NAME.AppImage"
    rm -rf "${APPDIR:?}"
fi

echo
(cd "$OUT" && ls -lh "$NAME".* && sha256sum "$NAME".*)
