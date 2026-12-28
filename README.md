# Xiaomi 12X (`psyche` / `L3A`) — Mainline Linux Bringup

Mainline Linux **7.3.0** + **Alpine 3.25 / Phosh** port for **Xiaomi 12X** (`psyche`, board `L3A`, Snapdragon 870 / `SM8250-AC`, 8 GB RAM), booting via **Mu-Silicium UEFI** + `systemd-boot` from an external USB-OTG flash drive without modifying internal Android UFS storage.

## Hardware Status

| Subsystem | Component | Status | Notes |
|---|---|---|---|
| Bootloader | Mu-Silicium UEFI + `systemd-boot` | Working | RAM-only via `fastboot boot`, internal UFS untouched |
| USB Host | `dwc3` USB 2.0 Host (OTG) | Working | Boots rootfs from external USB flash drive |
| Display | CSOT 6.28" 1080×2400 120 Hz AMOLED (`NT37701`) | Working | Native 120 Hz DSC 1.1 (`1-DSC` patch + `panel-xiaomi-psyche-l3a`) |
| Backlight | 12-bit DCS `0x51` | Working | Hardware verified `100..4095` via sysfs; UI slider via `greetd`/`elogind` |
| GPU | Adreno 650 (`freedreno` / `Turnip`) | Working | OpenGL ES 3.2 + Vulkan 1.4 |
| Touchscreen | ST FTS521 (`SPI4` `/dev/spidev4.0`) | Working | Custom userspace daemon (`psyche-fts-touch`) -> `/dev/uinput` |
| Wi-Fi 6 | Qualcomm `QCA6390` (`ath11k_pci`) | Working | Permanent MAC + `wifi.powersave = 2` |
| Bluetooth 5.2 | Qualcomm `QCA6390` (`uart6` / `qca6390-bt`) | Working | BlueZ 5.88, scans/sees devices; `local-bd-address` in DT |
| Buttons | Power (`pm8941_pwrkey`), Vol- (`resin`), Vol+ (`gpio-keys`) | Working | Short Power press sleeps/wakes screen via `elogind` |
| Battery Gauge | TI `bq27z561` (`i2c-15 @ 0x55`) | Working | Reports %, mV, mA, temp, cycles |
| Audio DSP | Qualcomm Q6 `ADSP` (`remoteproc2`) | Working | `adsp.mbn` boots (`running`) with Xiaomi `adsp_mem @ 0x8bb00000` |
| Speaker Amps | Dual Cirrus Logic `CS35L41` (`i2c-3 @ 0x40/0x42`) | WIP | Both probe as Rev B2; ALSA `Xiaomi-12X-Harman-Kardon` routing WIP |
| Early Boot Display | `initramfs` panel load | WIP | `panel-l3a` loads at `t=0.64s`, panel wakes on first Power press |
| Cameras / Sensors / Modem | — | Not started | — |

## Repository Structure

```text
.
├── drivers/panel-xiaomi-psyche-l3a/   # Out-of-tree DRM MIPI-DSI 120 Hz AMOLED driver
├── patches/                           # Mainline kernel patch (dpu_encoder.c 1-DSC support)
├── dts/                               # Device Tree source (sm8250-psyche-mtp-dsi-120hz.dts)
├── touch/                             # ST FTS521 SPI4 -> uinput userspace daemon
├── scripts/                           # Binary 1-DSC patcher for pmos kernel & USB setup script
├── configs/                           # systemd-boot, udev, elogind, greetd, NetworkManager, local.d
└── docs/hardware-notes.md             # Reverse-engineering & bringup notes
```

## Safety Warning

This port runs **exclusively from an external USB-OTG flash drive** using `fastboot boot`:
- **Never** flash `boot_a` / `boot_b` or write to internal UFS while testing.
- Always keep fallback boot entries (`01-psyche-mtp.conf`, `03-ram-shell.conf`) on `PSYCHE_ESP`.

## Quick Build

### 1. Panel driver (`panel-xiaomi-psyche-l3a.ko`)

```sh
make -C /path/to/linux-7.3 M=$PWD/drivers/panel-xiaomi-psyche-l3a \
     ARCH=arm64 LLVM=1 KBUILD_MODPOST_WARN=1 -j$(nproc) modules
```

### 2. Kernel 1-DSC patch

- **From source:** apply [`patches/0001-drm-msm-dpu-allow-single-dsc.patch`](patches/0001-drm-msm-dpu-allow-single-dsc.patch) to Linux 7.3.
- **Or binary-patch `postmarketos-qcom-sm8250` 7.3.0:**
  ```sh
  python3 scripts/patch_pmos_1dsc.py linux.efi linux-1dsc.efi
  ```

### 3. Device Tree

```sh
dtc -I dts -O dtb -o sm8250-psyche-mtp-dsi-120hz.dtb dts/sm8250-psyche-mtp-dsi-120hz.dts
```

### 4. Touchscreen daemon (`psyche-fts-touch`)

```sh
make -C touch CC=aarch64-linux-gnu-gcc
```

## Firmware

Proprietary firmware blobs are **not** included in this repository. Required files on the rootfs (`/lib/firmware/`):

- **GPU:** `qcom/a650_gmu.bin`, `qcom/a650_sqe.fw`, `qcom/sm8250/a650_zap.mbn`
- **Bluetooth:** `linux-firmware-qca` (`qca/htbtfw20.tlv`, `qca/htnv20.bin`)
- **Audio (optional/WIP):** `qcom/sm8250/adsp.mbn`, `cirrus/cs35l41-dsp1-spk-prot.*`

## License

GPL-2.0-only (see [`LICENSE`](LICENSE)).
