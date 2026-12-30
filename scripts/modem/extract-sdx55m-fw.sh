#!/bin/bash
# Strictly READ-ONLY extraction of SDX55M flashless firmware from internal UFS
# Run on the Xiaomi 12X (psyche) booted into Mainline Linux.
set -euo pipefail

FW_DIR="/lib/firmware/qcom/sdx55m"
MNT="/tmp/ro_modem_mnt"
mkdir -p "$FW_DIR" "$MNT" /var/lib/tqftpserv

echo "=== UFS modem/efs/ddr partitions ==="
ls -la /dev/disk/by-partlabel/ | grep -iE 'modem|efs|fsg|ddr|m9k' || true

MODEM_PART=""
for p in modem_a modem_b modem; do
    if [ -e "/dev/disk/by-partlabel/$p" ]; then
        MODEM_PART="/dev/disk/by-partlabel/$p"
        break
    fi
done

if [ -n "$MODEM_PART" ]; then
    echo "Mounting $MODEM_PART read-only at $MNT ..."
    mount -o ro "$MODEM_PART" "$MNT"
    trap 'umount "$MNT" 2>/dev/null || true' EXIT

    echo "Copying SDX55M Sahara images ..."
    for img in sbl1.mbn apps.mbn qdsp6sw.mbn aop.mbn tz.mbn acdb.mbn hyp.mbn \
               multi_image_qti.mbn multi_image.mbn xbl_cfg.elf xbl_config.elf \
               apdp.mbn devcfg.mbn sec.elf modemr.jsn; do
        found=$(find "$MNT" -iname "$img" 2>/dev/null | head -n 1 || true)
        if [ -n "$found" ]; then
            cp -v "$found" "$FW_DIR/$img"
        fi
    done

    # mhi_pci_generic expects xbl_config.elf, while stock modem_a provides xbl_cfg.elf
    if [ -f "$FW_DIR/xbl_cfg.elf" ] && [ ! -e "$FW_DIR/xbl_config.elf" ]; then
        ln -sf xbl_cfg.elf "$FW_DIR/xbl_config.elf"
    fi

    # Copy dynamic RF/MBN tree (needed by QRTR TFTP sid=4096 iid=3 for rfm_init)
    MODEM_PR=$(find "$MNT" -maxdepth 3 -type d -name modem_pr 2>/dev/null | head -n 1 || true)
    if [ -n "$MODEM_PR" ]; then
        echo "Copying modem_pr/ from $MODEM_PR ..."
        cp -a "$MODEM_PR" /lib/firmware/modem_pr
        mkdir -p /lib/firmware/qcom/sm8250 /lib/firmware/image /firmware/image
        ln -sfn /lib/firmware/modem_pr /lib/firmware/qcom/sm8250/modem_pr
        ln -sfn /lib/firmware/modem_pr /lib/firmware/image/modem_pr
        ln -sfn /lib/firmware/modem_pr /firmware/image/modem_pr
    fi

    umount "$MNT"
    trap - EXIT
else
    echo "WARNING: No modem_a/modem_b partition found!"
fi

copy_part() {
    local dst="$1"; shift
    for label in "$@"; do
        if [ -e "/dev/disk/by-partlabel/$label" ]; then
            echo "Copying /dev/disk/by-partlabel/$label -> $FW_DIR/$dst (read-only)"
            dd if="/dev/disk/by-partlabel/$label" of="$FW_DIR/$dst" bs=1M status=none
            return 0
        fi
    done
    echo "MISSING partition for $dst (tried: $*)"
}

copy_part efs1.bin mdm1m9kefs1 modemst1
copy_part efs2.bin mdm1m9kefs2 modemst2
copy_part efs3.bin mdm1m9kefs3 fsg
copy_part mdmddr.mbn mdmddr mdm1ddr

echo "=== Result in $FW_DIR ==="
ls -lh "$FW_DIR"
