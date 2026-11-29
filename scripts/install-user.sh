#!/bin/sh
set -eu

APP_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
BIN_DIR="${HOME}/.local/lib/cardputer-display-mirror"
UNIT_DIR="${HOME}/.config/systemd/user"

"$APP_DIR/scripts/build-aarch64.sh"
install -d "$BIN_DIR" "$UNIT_DIR"
install -m 0755 \
  "$APP_DIR/build/aarch64/cardputer-display-mirror" \
  "$BIN_DIR/cardputer-display-mirror"
install -m 0644 \
  "$APP_DIR/systemd/cardputer-display-mirror.service" \
  "$UNIT_DIR/cardputer-display-mirror.service"

systemctl --user daemon-reload
systemctl --user enable --now cardputer-display-mirror.service
systemctl --user --no-pager status cardputer-display-mirror.service
