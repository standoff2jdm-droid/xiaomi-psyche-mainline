# 📊 Project Status — Xiaomi 12X (`psyche`)

| Subsystem | Component | Status | Notes |
|---|---|---|---|
| Bootloader | Mu-Silicium UEFI + `systemd-boot` | ✅ Working | RAM-only via `fastboot boot`, internal UFS untouched |
| UEFI Charging UI | `PsycheChargerApp` (`EFI_CHARGER_EX_PROTOCOL` + GOP) | ✅ Working | AMOLED dark-mode offline charging screen with live mV, %, and button controls |
| Display | CSOT 6.28" 1080×2400 120 Hz AMOLED (`NT37701`) | ✅ Working | Native 120 Hz DSC 1.1 (`1-DSC` patch + `panel-xiaomi-psyche-l3a`) |
| Backlight | 12-bit DCS `0x51` | ✅ Working | Full Phosh brightness slider via `greetd` + `pam_elogind` |
| GPU | Adreno 650 (`freedreno` / `Turnip`) | ✅ Working | OpenGL ES 3.2 + Vulkan 1.4 |
| Hardware Video | Qualcomm `qcom-venus` V4L2 M2M | ✅ Working | `/dev/video0` (decoder) & `/dev/video1` (encoder) with native `venus.mbn` |
| Touchscreen | ST FTS521 (`SPI4` `/dev/spidev4.0`) | ✅ Working | Userspace daemon (`psyche-fts-touch`) → `/dev/uinput` |
| Stereo Speakers | Dual Cirrus Logic `CS35L41` (`i2c-3 @ 0x40/0x42`) | ✅ Working | True L/R Harman Kardon Stereo (`TERTIARY_MI2S_RX`, `sd-lines=1`, `sm8250.c` + UCM2) |
| Microphones | `WCD9380` `AMIC1` (bottom) / `AMIC5` (top) | ✅ Working | Verified live capture via `TX_CODEC_DMA_TX_3` & PulseAudio UCM2 |
| Linear Haptics | Awinic `AW8697` (`i2c-11 @ 0x5a`) | ✅ Working | Built-in `aw8695-haptics` (`EV_FF` / `FF_RUMBLE`), integrated with `feedbackd` |
| SLPI Sensors | `lsm6dso` (Accel), `tmd3719` (ALS), `ak991x` (Compass/Mag) | ✅ Working | Native `slpi.mbn` + patched `hexagonrpcd` + `iio-sensor-proxy`; Phosh auto-rotation working |
| Wi-Fi 6 | Qualcomm `QCA6390` (`ath11k_pci`) | ✅ Working | Permanent MAC + `wifi.powersave = 2` |
| Bluetooth 5.2 | Qualcomm `QCA6390` (`uart6` / `qca6390-bt`) | ✅ Working | BlueZ 5.88, scans & pairs; `local-bd-address` in DT |
| Storage | 128 GB UFS 3.1 (`ufshcd`) + USB-OTG Host | ✅ Working | Internal UFS readable; rootfs safely booted from external USB flash drive |
| Battery & Charger | TI `bq27z561` (`i2c-15 @ 0x55`) + `PM8150B` (`qcom_smbx`) | ✅ Working | Live %, mV, mA, temp, cycles + SMB5 charger (`4.45V` / `6.0A` limits) |
| USB-C PD / MiPPS | `PM8150B` `typec@1500` (`CONFIG_TYPEC_TCPM_XIAOMI_MIPPS`) | ⚠️ Partial | Ready in DT; `usb@a600000` kept in `dr_mode="host"` while booting off USB-OTG flash |
| Side Buttons | Power (`pm8941_pwrkey`), Vol- (`resin`), Vol+ (`gpio-keys`) | ✅ Working | Short Power press sleeps/wakes screen via `elogind` |
| Cameras / Fingerprint / 5G Modem | `CAMSS` / Goodix / External `SDX55M` (PCIe2) | ❌ Not yet | External SM8250 `SDX55M` modem lacks upstream `esoc` driver in Linux 7.3 |
