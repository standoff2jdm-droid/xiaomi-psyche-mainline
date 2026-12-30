# Main Status

- Device: Xiaomi 12X (`psyche` / `L3A`)
- Kernel: Linux 7.3.0 (mainline / `postmarketos-qcom-sm8250`)
- Bootloader: Mu-Silicium UEFI + `systemd-boot`

> [!IMPORTANT]
> **This description is for reference only. It does not represent any commitment to develop Mainline Linux on Xiaomi 12X in any way, nor does it mean that all functions will be available or development will be completed forever. You should not buy this device for the purpose of using Mainline Linux on it, and hope that it will have complete functions in the end. The functions available today should be considered as the most you can get. Take this into consideration when purchasing.**

| Feature                | Notes                                                                 | Status |
|------------------------|-----------------------------------------------------------------------|--------|
| ⌨️ Side buttons        | Power, Vol+, Vol-                                                     | ✅     |
| 📞 Cellular Calls      | `SDX55M` outgoing/incoming call signaling verified (`ringing-out -> active`); `Q6Voice` audio routing WIP | ⚠️     |
| 📶 Cellular Data       | `SDX55M` 4G LTE live TCP/HTTP/ICMP via `mhi_hwip0`, 5G NR bands unlocked, SIM 1/2 switch | ✅     |
| 💬 SMS                 | `SDX55M` via `ModemManager` (`mmcli`)                                 | ✅     |
| 🛜 Wi-Fi               | Qualcomm `QCA6390` (`ath11k_pci`)                                     | ✅     |
| 📦 UFS                 | 128 GB UFS 3.1 (read/write works; rootfs currently runs from USB-OTG) | ✅     |
| 🔵 Bluetooth           | Qualcomm `QCA6390` (BlueZ 5.88)                                       | ✅     |
| 🎆 GPU                 | Adreno 650 (`freedreno` / Turnip OpenGL ES 3.2 & Vulkan 1.4)          | ✅     |
| 🎬 Hardware Video      | Qualcomm `qcom-venus` (`/dev/video0` dec & `/dev/video1` enc)         | ✅     |
| 🔋 Battery             | TI `bq27z561` fuel gauge (%, mV, mA, temp, cycles)                    | ✅     |
| 🛰️ GPS / GNSS          | Not tested yet                                                        | ❌     |
| 🪵 USB                 | USB-Host (OTG) active for booting Linux from flash drive              | ✅     |
| 🔊 Audio               | Dual `CS35L41` Harman Kardon Stereo + `WCD9380` internal mic          | ✅     |
| 🧭 Sensors             | `lsm6dso`, `tmd3719`, `ak991x` via SLPI + patched `hexagonrpcd`       | ✅     |
| 👆 Touch               | ST FTS521 (`SPI4` native kernel driver `st-fts521`)                   | ✅     |
| 🔌 Charge              | `PM8150B` SMB5 (`4.45V` / `6.0A` limits) + UEFI `PsycheChargerApp`    | ⚠️     |
| 📳 Vibration motor     | Awinic `AW8697` (`aw8695-haptics` + `feedbackd`)                      | ✅     |
| 🔦 Flashlight          | Dual-LED `PM8150L` (`white:flash` + `amber:flash`, up to 500 mA torch) | ✅     |
| 📸 Camera Flash        | Dual-LED `PM8150L` (`flash_strobe`, up to 1500 mA / 1280 ms)          | ✅     |
| 🏷️ NFC                 | NXP `SN100T/SN110T` (`nxp,nxp-nci-i2c @ 0x28`, `VEN=GPIO 83`, NCI 2.0)| ✅     |
| 📸 Camera              | All 4/4 sensors working (`IMX766` 12.6MP/4K26 + 1080p60 + OIS + AF, `OV13B10` 13MP/4K30 + 1080p60, `OV32B40` 1080p50, `S5K5E9` 5MP30 + AF) | ✅     |
| 🧬 Fingerprint scanner | Not started                                                           | ❌     |

# Detailed status

## 🔊 Audio

| Feature                | Notes                                                      | Status |
|------------------------|------------------------------------------------------------|--------|
| 🔉 Bottom Speaker      | `CS35L41 @ 0x40` (`TERTIARY_MI2S_RX`, `sd-lines=1`)        | ✅     |
| 🔉 Top Speaker         | `CS35L41 @ 0x42` (`TERTIARY_MI2S_RX`, `sd-lines=1`)        | ✅     |
| 🎙️ Internal Bottom Mic | `WCD9380 AMIC1` (`TX_CODEC_DMA_TX_3`, active in UCM2)      | ✅     |
| 🎙️ Internal Top Mic    | `WCD9380 AMIC5` (verified in loopback scan)                | ✅     |

## 🧭 Sensors

| Feature                | Notes                                                      | Status |
|------------------------|------------------------------------------------------------|--------|
| 🧭 Accelerometer       | `lsm6dso` + Phosh auto-rotation (`81-psyche-ssc-accel.rules`) | ✅  |
| 🧭 Gyroscope           | `lsm6dso` live XYZ rad/s via `libssc` (`SLPI`; no `iio-sensor-proxy` D-Bus API) | ✅  |
| 🧭 Light sensor        | `tmd3719` (ALS) + live GNOME 51 auto-brightness            | ✅     |
| 🧭 Magnetometer        | `ak991x` (compass & magnetometer)                          | ✅     |
| 🧭 Proximity           | No hardware IR prox on `psyche` (uses ultrasonic Elliptic Labs on ADSP) | ⚠️ |

## 🪵 USB

> [!NOTE]
> - `usb@a600000` is kept in **`dr_mode = "host"`** while Linux boots from an external USB-OTG flash drive so `typec@1500` does not reset power to the drive during boot.
> - Dynamic `dr_mode = "otg"` + `qcom,pm8150b-typec` (USB-C PD/PPS/MiPPS) can be re-enabled once rootfs moves to internal UFS.

| Feature                       | Notes                                         | Status |
|-------------------------------|-----------------------------------------------|--------|
| 🪵 USB-Host (OTG)             | **[Default]** Boots rootfs from USB flash     | ✅     |
| 🪵 USB-Fn (Charging & MTP)    | Blocked by OTG flash boot mode                | ⚠️     |

## 🎆 GPU & Display

| Feature                | Notes                                                      | Status |
|------------------------|------------------------------------------------------------|--------|
| 🖥️ 120 Hz AMOLED       | CSOT `NT37701` 1080×2400 (`1-DSC` patch + `panel-l3a`)     | ✅     |
| 🔆 Brightness control  | 12-bit DCS `0x51` + manual slider & live auto-brightness (GNOME 51) | ✅ |
| 🎆 OpenGL ES / Vulkan  | Adreno 650 Turnip (OpenGL ES 3.2, Vulkan 1.4)              | ✅     |
| 🎬 HW Video Dec / Enc  | `qcom-venus` (`/dev/video0`, `/dev/video1`)                | ✅     |

## 🔌 Charging & Power

| Feature                      | Notes                                                      | Status |
|------------------------------|------------------------------------------------------------|--------|
| 🔋 Battery Fuel Gauge        | TI `bq27z561` (`i2c-15 @ 0x55`)                            | ✅     |
| 🔌 Linux Charger (`PM8150B`) | `qcom_smbx` SMB5 (`4.45V` / `6.0A` configured)             | ✅     |
| ⚡ USB-C PD / Xiaomi MiPPS   | `typec@1500` ready in DT; disabled while booting from OTG  | ⚠️     |
| 🔋 UEFI Offline Charging UI  | Custom AMOLED `PsycheChargerApp` in Mu-Silicium UEFI       | ✅     |

## 📸 Cameras (`qcom-camss` 680 MHz VFE0 + `libcamera 0.7.2` + Adreno 650 GPU SoftISP)

| Sensor                        | Interface & Bus                                      | Notes                                                          | Status |
|-------------------------------|------------------------------------------------------|----------------------------------------------------------------|--------|
| 📷 50 MP Main (`IMX766`)      | `cci0/bus0 @ 0x10`, `csiphy1` (**3-trio MIPI C-PHY**)| `4092×3068` (12.6 MP) & `3840×2160` (4K) @ ~26 FPS, `1920×1080` @ 60 FPS; live **CDAF AF (`AK7314`)** & **Hardware OIS (`BU24618` + `LSM6DSO` SPI + factory EEPROM cal)** | ✅     |
| 📷 13 MP Ultra-Wide (`OV13B10`)| `cci1/bus1 @ 0x36`, `csiphy0` (4-lane D-PHY)        | `4200×3120` (13 MP) & `3840×2160` (4K) @ 30 FPS, `1920×1080` @ 60 FPS | ✅     |
| 📷 5 MP Tele-Macro (`S5K5E9`) | `cci0/bus1 @ 0x2d`, `csiphy2` (2-lane D-PHY)         | `2592×1944` (5 MP) @ 30 FPS; VCM autofocus (`DW9800`)          | ✅     |
| 🤳 32 MP Front (`OV32B40`)    | `cci1/bus1 @ 0x10`, `csiphy5` (4-lane D-PHY)         | `1920×1080` (1080p) & `1280×720` @ 50.5 FPS (`3264×1836` readout) | ✅     |

## 📶 5G Modem (Snapdragon X55 / `SDX55M` on `pcie2`)

| Feature                        | Notes                                                                                                    | Status |
|--------------------------------|----------------------------------------------------------------------------------------------------------|--------|
| 🔌 PCIe2 + MHI + Sahara Boot   | Flashless `SDX55M` (`pci17cb,0306`, `qcom,flashless`) + GICv3 MBI + `tqftpserv` (`sid=4096, iid=3`)      | ✅     |
| 📶 4G LTE / 5G NR Mobile Data  | Live 4G LTE TCP/HTTP/ICMP over `mhi_hwip0` (`raw-ip`); LTE `1..42,48,66` & 5G NR `n1..n78` unlocked      | ✅     |
| 💬 SMS                         | Verified via `ModemManager` (`mmcli --messaging-list-sms`)                                               | ✅     |
| 💳 Dual SIM (SIM 1 ↔ SIM 2)    | Both slots verified on live 4G LTE (DSSS switching for `ModemManager 1.24`)                              | ✅     |
| 📞 Voice Calls                 | Live call signaling verified (`ringing-out -> active`); `Q6Voice` / `VoiceMMode1` audio DAI link WIP     | ⚠️     |
