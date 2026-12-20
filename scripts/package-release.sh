#!/bin/sh
set -eu

APP_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
version=${1:-0.1.0}

case "$version" in
    ""|*[!A-Za-z0-9._-]*)
        printf 'usage: %s VERSION\n' "$0" >&2
        exit 2
        ;;
esac

binary="$APP_DIR/build/aarch64/termzero-display-mirror"
if [ "${TERMZERO_DISPLAY_MIRROR_SKIP_BUILD:-0}" != "1" ]; then
    "$APP_DIR/scripts/build-aarch64.sh"
fi
if [ ! -x "$binary" ]; then
    printf 'missing AArch64 binary: %s\n' "$binary" >&2
    exit 1
fi

name="termzero-display-mirror-${version}-linux-aarch64"
release_dir="$APP_DIR/build/release"
stage="$release_dir/$name"
archive="$release_dir/$name.tar.gz"

rm -rf "$stage" "$archive"
install -d \
    "$stage/build/aarch64" \
    "$stage/scripts" \
    "$stage/systemd"
install -m 0755 "$binary" "$stage/build/aarch64/termzero-display-mirror"
install -m 0755 \
    "$APP_DIR/scripts/install-user.sh" \
    "$stage/scripts/install-user.sh"
install -m 0755 \
    "$APP_DIR/scripts/uninstall-user.sh" \
    "$stage/scripts/uninstall-user.sh"
install -m 0644 \
    "$APP_DIR/systemd/termzero-display-mirror.service" \
    "$stage/systemd/termzero-display-mirror.service"
install -m 0644 "$APP_DIR/README.md" "$stage/README.md"
install -m 0644 "$APP_DIR/LICENSE" "$stage/LICENSE"
install -m 0644 \
    "$APP_DIR/THIRD_PARTY_NOTICES.md" \
    "$stage/THIRD_PARTY_NOTICES.md"
cp -R "$APP_DIR/THIRD_PARTY_LICENSES" "$stage/THIRD_PARTY_LICENSES"

tar -czf "$archive" -C "$release_dir" "$name"
(
    cd "$release_dir"
    sha256sum "$name.tar.gz" > SHA256SUMS
)

printf 'Release archive: %s\n' "$archive"
printf 'Checksums: %s\n' "$release_dir/SHA256SUMS"
