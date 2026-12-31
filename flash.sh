#!/usr/bin/env bash
# Flash the merged factory image to the Waveshare ESP32-S3-ePaper-1.54 over USB-C.
#
# The factory image is the full one (bootloader + partition table + app) and goes
# at 0x0. `esphome compile` writes it to
# .esphome/build/paper-voice/build/firmware.factory.bin, which is the default
# here. Run this on whichever host the board's USB-C cable is plugged into.
#
# Usage:  ./flash.sh [port]
# Env:    BIN=<factory.bin>  ESPTOOL=<esptool binary>  PORT default is auto-detected
set -euo pipefail

CONFIG_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BIN="${BIN:-$CONFIG_DIR/.esphome/build/paper-voice/build/firmware.factory.bin}"

# esptool: explicit override, then $PATH, then a venv next to the usual places.
if [ -n "${ESPTOOL:-}" ]; then
  :
elif command -v esptool.py >/dev/null 2>&1; then
  ESPTOOL="esptool.py"
elif command -v esptool >/dev/null 2>&1; then
  ESPTOOL="esptool"
elif [ -x "$CONFIG_DIR/esptool-venv/bin/esptool" ]; then
  ESPTOOL="$CONFIG_DIR/esptool-venv/bin/esptool"
else
  echo "esptool not found: pip install esptool, or set ESPTOOL=/path/to/esptool" >&2
  exit 1
fi

if [ ! -f "$BIN" ]; then
  echo "firmware not found at $BIN" >&2
  echo "run 'esphome compile ha-voice-paper.yaml' first, or set BIN=" >&2
  exit 1
fi

PORT="${1:-${PORT:-}}"
if [ -z "$PORT" ]; then
  # The S3's native USB-Serial-JTAG enumerates as 303a:1001 on any ttyACM.
  for p in /dev/ttyACM*; do
    [ -e "$p" ] || continue
    if command -v lsusb >/dev/null 2>&1 && lsusb | grep -qi '303a:1001'; then PORT="$p"; break; fi
    PORT="$p"
  done
fi
if [ -z "$PORT" ]; then
  echo "no /dev/ttyACM* device: the board is not enumerating." >&2
  echo "check the cable (data, not charge-only), the port, and the supply:" >&2
  dmesg | tail -8 >&2 || true
  exit 2
fi

echo "flashing $BIN to $PORT"
"$ESPTOOL" --chip esp32s3 -p "$PORT" -b 460800 \
  --before default_reset --after hard_reset \
  write_flash --flash_mode dio --flash_size 8MB 0x0 "$BIN"
echo "done; the board reboots into the new image"
