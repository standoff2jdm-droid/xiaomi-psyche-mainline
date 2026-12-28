#!/usr/bin/env bash
set -euo pipefail

DEV="${1:-/dev/sdc}"
BASE="${BASE:-$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)}"

if [[ $EUID -ne 0 ]]; then
  echo "Run with sudo: sudo bash $0 ${DEV}"
  exit 1
fi

echo "Target device:"
lsblk -o NAME,SIZE,MODEL,TRAN,FSTYPE,LABEL,MOUNTPOINT "${DEV}"
echo ""
read -r -p "ALL DATA on ${DEV} will be ERASED and formatted for Xiaomi 12X Linux! Type YES to continue: " ans
if [[ "${ans}" != "YES" ]]; then
  echo "Aborted."
  exit 1
fi

# Unmount any mounted partitions on DEV
for p in "${DEV}"*; do
  umount "$p" 2>/dev/null || true
done

echo "[1/5] Partitioning ${DEV} (GPT: 512M FAT32 ESP + rest ext4 PSYCHE_LINUX)..."
parted -s "${DEV}" mklabel gpt
parted -s "${DEV}" mkpart ESP fat32 1MiB 513MiB
parted -s "${DEV}" set 1 esp on
parted -s "${DEV}" mkpart PSYCHE_LINUX ext4 513MiB 100%
partprobe "${DEV}" 2>/dev/null || true
sleep 2

P1="${DEV}1"
P2="${DEV}2"
if [[ "${DEV}" == *nvme* ]] || [[ "${DEV}" == *mmcblk* ]]; then
  P1="${DEV}p1"
  P2="${DEV}p2"
fi

echo "[2/5] Formatting ${P1} (FAT32) and ${P2} (ext4, label PSYCHE_LINUX)..."
mkfs.vfat -F 32 -n PSYCHE_ESP "${P1}"
mkfs.ext4 -F -L PSYCHE_LINUX "${P2}"

MNT_ESP=$(mktemp -d)
MNT_ROOT=$(mktemp -d)
trap 'umount "$MNT_ESP" 2>/dev/null || true; umount "$MNT_ROOT" 2>/dev/null || true; rmdir "$MNT_ESP" "$MNT_ROOT" 2>/dev/null || true' EXIT

echo "[3/5] Installing GRUB ARM64 + Linux 7.3.0 SM8250 + DTBs + initramfs to ${P1}..."
mount "${P1}" "${MNT_ESP}"
cp -rv "${BASE}/stage_esp/"* "${MNT_ESP}/"
sync

echo "[4/5] Extracting Alpine Linux 3.25.1 ARM64 rootfs + kernel modules to ${P2}..."
mount "${P2}" "${MNT_ROOT}"
tar -xzf "${BASE}/alpine-minirootfs.tar.gz" -C "${MNT_ROOT}"
mkdir -p "${MNT_ROOT}/lib/modules"
cp -a "${BASE}/pkg/kernel/usr/lib/modules/7.3.0" "${MNT_ROOT}/lib/modules/"

# Basic system config + auto-login root console on tty1
echo "xiaomi-12x" > "${MNT_ROOT}/etc/hostname"
cat <<'FSEOF' > "${MNT_ROOT}/etc/fstab"
LABEL=PSYCHE_LINUX  /     ext4  rw,relatime  0 1
LABEL=PSYCHE_ESP    /boot vfat  defaults     0 2
FSEOF

cat <<'INITTAB' > "${MNT_ROOT}/etc/inittab"
::sysinit:/bin/mount -t proc proc /proc
::sysinit:/bin/mount -t sysfs sysfs /sys
::sysinit:/bin/mount -t devtmpfs devtmpfs /dev
::sysinit:/bin/hostname -F /etc/hostname
tty1::respawn:/bin/login -f root
::ctrlaltdel:/sbin/reboot
::shutdown:/bin/umount -a -r
INITTAB

# Clear root password for local console auto-login
sed -i 's/^root:[^:]*:/root::/' "${MNT_ROOT}/etc/shadow"

echo "[5/5] Syncing and unmounting..."
sync
umount "${MNT_ESP}"
umount "${MNT_ROOT}"
echo ""
echo "DONE! USB flash drive ${DEV} is ready to boot Linux 7.3.0 on Xiaomi 12X!"
