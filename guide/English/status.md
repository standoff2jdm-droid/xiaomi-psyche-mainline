# 📊 Project Status — Xiaomi 12X (`psyche`)

| Subsystem | Component | Status | Notes |
|---|---|---|---|
| Bootloader | Mu-Silicium UEFI + `systemd-boot` | ✅ Working | RAM-only via `fastboot boot`, internal UFS untouched |
| USB Host | `dwc3` USB 2.0 Host (OTG) | ✅ Working | Boots rootfs from external USB flash drive |
| Display | CSOT 6.28" 1080×2400 120 Hz AMOLED (`NT37701`) | ✅ Working | Native 120 Hz DSC 1.1 (`1-DSC` patch + `panel-xiaomi-psyche-l3a`) |
| Backlight | 12-bit DCS `0x51` | ⚠️ Partial | Works via sysfs (`100..4095`); Phosh slider requires `greetd`/`elogind` session |
| GPU | Adreno 650 (`freedreno` / `Turnip`) | ✅ Working | OpenGL ES 3.2 + Vulkan 1.4 |
| Touchscreen | ST FTS521 (`SPI4` `/dev/spidev4.0`) | ✅ Working | Custom userspace daemon (`psyche-fts-touch`) → `/dev/uinput` |
| Wi-Fi 6 | Qualcomm `QCA6390` (`ath11k_pci`) | ✅ Working | Permanent MAC + `wifi.powersave = 2` |
| Bluetooth 5.2 | Qualcomm `QCA6390` (`uart6` / `qca6390-bt`) | ✅ Working | BlueZ 5.88, scans/sees devices; `local-bd-address` in DT |
| Side Buttons | Power (`pm8941_pwrkey`), Vol- (`resin`), Vol+ (`gpio-keys`) | ✅ Working | Short Power press sleeps/wakes screen via `elogind` |
| Battery Gauge | TI `bq27z561` (`i2c-15 @ 0x55`) | ✅ Working | Reports %, mV, mA, temp, cycles |
| Audio DSP | Qualcomm Q6 `ADSP` (`remoteproc2`) | ✅ Working | `adsp.mbn` boots (`running`) with Xiaomi `adsp_mem @ 0x8bb00000` |
| Speaker Amps | Dual Cirrus Logic `CS35L41` (`i2c-3 @ 0x40/0x42`) | 🚧 WIP | Both probe as Rev B2; ALSA routing (`Xiaomi-12X-Harman-Kardon`) WIP |
| Early Boot Display | `initramfs` panel load | 🚧 WIP | `panel-l3a` loads at `t=0.64s`, panel wakes on first Power press |
| Cameras / Sensors / Modem | — | ❌ Not started | — |
