# 📖 IMPORTANT: Read First!

- **Device:** Xiaomi 12X (`psyche`, board `L3A`)
- **SoC:** Qualcomm Snapdragon 870 (`SM8250-AC`), 8 GB RAM
- **Panel:** CSOT 6.28" 1080×2400 120 Hz AMOLED (`dsi_l3a_mp_42_02_0a_dsc_cmd`, Novatek NT37701)
- **Bootloader:** Unlocked bootloader required
- **Storage safety:** This port boots exclusively from an external USB-OTG flash drive (minimum 8 GB, FAT32 `PSYCHE_ESP` + ext4 `PSYCHE_LINUX`). Internal UFS is never modified.
- **No proprietary blobs:** Firmware files (`adsp.mbn`, `a650_zap.mbn`, `cs35l41-*`, `htbtfw20.tlv`) are **not** redistributed in this repository.
- **Credentials (default test rootfs):** user `psyche`, password/PIN `1234`.
