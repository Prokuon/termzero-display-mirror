#!/bin/sh
set -eu

APP_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
BIN_DIR="${HOME}/.local/lib/termzero-display-mirror"
UNIT_DIR="${HOME}/.config/systemd/user"
SERVICE="termzero-display-mirror.service"

systemctl --user disable --now "$SERVICE" >/dev/null 2>&1 || true
rm -f "$UNIT_DIR/$SERVICE"
rm -f "$BIN_DIR/termzero-display-mirror"
rmdir "$BIN_DIR" 2>/dev/null || true
systemctl --user daemon-reload

printf 'Removed %s\n' "$SERVICE"
