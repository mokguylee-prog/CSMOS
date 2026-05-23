#!/usr/bin/env bash
# Safety checks before writing the ISO to a USB device.
#
# Usage:
#   scripts/check-device.sh /dev/disk2 csmos.iso

set -euo pipefail

DEVICE="${1:-}"
ISO="${2:-csmos.iso}"

if [[ -z "$DEVICE" ]]; then
    echo "Usage: $0 <device> [iso]"
    echo ""
    echo "  macOS: diskutil list"
    echo "  Linux: lsblk -d -o NAME,SIZE,MODEL"
    exit 1
fi

if [[ "$DEVICE" == "/dev/sda" ]] || [[ "$DEVICE" == "/dev/nvme0n1" ]]; then
    echo ""
    echo "ERROR: refusing to write to what looks like the main system disk: $DEVICE"
    echo "Identify the USB device first, then pass that device path explicitly."
    exit 1
fi

if [[ ! -b "$DEVICE" ]]; then
    echo ""
    echo "ERROR: $DEVICE is not a block device."
    echo "Identify the USB with diskutil list (macOS) or lsblk (Linux)."
    exit 1
fi

echo ""
echo "Device : $DEVICE"
if [[ "$(uname -s)" == "Darwin" ]]; then
    diskutil info "$DEVICE" 2>/dev/null | grep -E "Device Node|Media Name|Total Size" | sed 's/^/  /'
else
    lsblk -o NAME,SIZE,MODEL "$DEVICE" 2>/dev/null | sed 's/^/  /'
fi

ISO_SIZE="$(du -sh "$ISO" 2>/dev/null | cut -f1)"
echo "Image  : $ISO ($ISO_SIZE)"
echo ""
echo "WARNING: ALL DATA on $DEVICE will be permanently erased."
echo ""
printf "Type 'yes' to continue, anything else to abort: "
read -r CONFIRM

if [[ "$CONFIRM" != "yes" ]]; then
    echo "Aborted."
    exit 1
fi

echo ""
