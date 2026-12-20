#!/bin/sh
set -eu

APP_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
BIN_DIR="${HOME}/.local/lib/termzero-display-mirror"
UNIT_DIR="${HOME}/.config/systemd/user"
BINARY="$APP_DIR/build/aarch64/termzero-display-mirror"
force_rebuild=0

case "${1:-}" in
    "")
        ;;
    --rebuild)
        force_rebuild=1
        ;;
    *)
        printf 'usage: %s [--rebuild]\n' "$0" >&2
        exit 2
        ;;
esac

if [ "$force_rebuild" -eq 1 ] || [ ! -x "$BINARY" ]; then
    "$APP_DIR/scripts/build-aarch64.sh"
fi
install -d "$BIN_DIR" "$UNIT_DIR"
install -m 0755 \
  "$BINARY" \
  "$BIN_DIR/termzero-display-mirror"
install -m 0644 \
  "$APP_DIR/systemd/termzero-display-mirror.service" \
  "$UNIT_DIR/termzero-display-mirror.service"

systemctl --user daemon-reload
systemctl --user enable termzero-display-mirror.service
systemctl --user restart termzero-display-mirror.service
systemctl --user --no-pager status termzero-display-mirror.service
