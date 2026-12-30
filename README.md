# Running Mainline Linux on the Xiaomi 12X (`psyche`)

<p align="center">
  <img src="assets/desktop-phosh.png" width="760" alt="Mainline Linux 7.3.0 + Phosh running on Xiaomi 12X (psyche)">
</p>

<p align="center">
  <a href="https://github.com/standoff2jdm-droid/xiaomi-psyche-mainline"><img src="https://img.shields.io/badge/Device-Xiaomi%2012X%20(psyche%20%2F%20L3A)-orange.svg?style=flat-square" alt="Device"></a>
  <a href="https://kernel.org"><img src="https://img.shields.io/badge/Kernel-Linux%207.3.0-blue.svg?logo=linux&style=flat-square" alt="Kernel"></a>
  <a href="guide/English/status.md"><img src="https://img.shields.io/badge/Display-120Hz%20AMOLED%20DSC-brightgreen.svg?style=flat-square" alt="Display"></a>
  <a href="guide/English/status.md"><img src="https://img.shields.io/badge/Audio-Harman%20Kardon%20Stereo%20%2B%20Mic-brightgreen.svg?style=flat-square" alt="Audio"></a>
  <a href="guide/English/status.md"><img src="https://img.shields.io/badge/Sensors%20%26%20Haptics-SLPI%20%2B%20AW8697-brightgreen.svg?style=flat-square" alt="Sensors"></a>
  <a href="guide/English/status.md"><img src="https://img.shields.io/badge/Cameras-4%2F4%20(4K%20%2B%20OIS%20%2B%20AF)-brightgreen.svg?style=flat-square" alt="Cameras"></a>
  <a href="guide/English/status.md"><img src="https://img.shields.io/badge/Modem-X55%204G%2F5G%20%2B%20SMS%20%2B%20Calls-brightgreen.svg?style=flat-square" alt="Modem"></a>
  <a href="https://github.com/standoff2jdm-droid/xiaomi-psyche-mainline/releases"><img src="https://img.shields.io/badge/Release-v0.2--alpha-blueviolet.svg?style=flat-square" alt="Release"></a>
</p>

## Language
[```Русский```](guide/Russian/README-RU.md) | **```English```**

## ⚠️ Warning
> [!NOTE]
> - We're not responsible for bricked devices, missing partitions, dead PMICs, dead RAM, dead display ICs, dead CPUs, or you getting fired because you forgot to boot back into Android for the alarm.
> - This project is in active bringup stage. Follow the steps carefully and at your own risk.

> [!CAUTION]
> **❗ Do NOT flash `boot_a` / `boot_b` or modify internal UFS partitions!**
>
> This port is designed to boot **100% safely from an external USB-OTG flash drive** using RAM-only `fastboot boot` of **Mu-Silicium UEFI**. Your Android installation remains completely untouched.

> [!WARNING]
> **Keep fallback boot entries intact!** Always keep `01-psyche-mtp.conf` and `03-ram-shell.conf` on `PSYCHE_ESP` when testing new kernels, DTBs, or panel drivers.
>
> **No proprietary firmware blobs are distributed in this repository.** Extract `adsp.mbn`, `slpi.mbn`, `venus.mbn`, and the factory `persist` sensor registry from your own device.

## Get Started

- [**```📖 IMPORTANT: READ FIRST!```**](guide/English/important.md)
- [**`📊 Project status`**](guide/English/status.md)
- [**`📥 Installation (USB-OTG)`**](guide/English/installation-en.md)
- [**`🔧 Building from source`**](guide/English/building-en.md)

## What's Inside

- [**`🔧 Troubleshooting`**](guide/English/troubleshooting-en.md)
- [**`🔬 Hardware & Reverse-Engineering Notes`**](docs/hardware-notes.md)
- [**`🌳 Device Tree (sm8250-psyche-mtp-dsi-120hz.dts)`**](dts/sm8250-psyche-mtp-dsi-120hz.dts)
- [**`🖥️ 120Hz AMOLED Panel Driver`**](drivers/panel-xiaomi-psyche-l3a/panel-xiaomi-psyche-l3a.c)
- [**`🔊 Harman Kardon Stereo Machine Driver (sm8250.c)`**](drivers/snd-soc-sm8250/sm8250.c) & [**`ALSA UCM2`**](configs/alsa/ucm2/Qualcomm/sm8250/HiFi-psyche.conf)
- [**`🧭 SLPI Sensors Config & hexagonrpcd Patch`**](patches/0003-hexagonrpcd-psyche-sns-reg.patch) & [**`udev Rotation Rules`**](configs/udev/81-psyche-ssc-accel.rules)
- [**`🔋 UEFI Offline Charging App (PsycheChargerApp)`**](uefi/PsycheChargerApp/PsycheChargerApp.c)
- [**`🧩 1-DSC DPU Kernel Patch`**](patches/0001-drm-msm-dpu-allow-single-dsc.patch)
- [**`📸 All 4/4 Camera Drivers (IMX766 OIS+C-PHY, OV13B10, OV32B40, S5K5E9)`**](drivers/camera/) & [**`qcom-camss VFE0 680 MHz Patch`**](patches/0006-media-qcom-camss-sm8250-vfe0-clock-clamp.patch)
- [**`📶 Snapdragon X55 5G Modem (SDX55M) Notes`**](docs/modem-sdx55m.md), [**`Modem DTS`**](dts/sm8250-psyche-mtp-dsi-120hz-modem.dts), [**`MHI Sahara + SDX55M Patch`**](patches/0007-mhi-sahara-sdx55m-flashless.patch) & [**`RO Firmware Extractor`**](scripts/modem/extract-sdx55m-fw.sh)
- [**`👆 ST FTS521 Touch Daemon`**](touch/psyche-fts-touch.c)

## Maintainers
[<img alt="standoff2jdm-droid" src="https://images.weserv.nl/?url=https://avatars.githubusercontent.com/u/standoff2jdm-droid?v=4&w=45&fit=cover&mask=circle&maxage=7d" />](https://github.com/standoff2jdm-droid) **[@standoff2jdm-droid](https://github.com/standoff2jdm-droid)**

## Thanks & Upstream Projects
- **Mu-Silicium** / **Project Silicium** (UEFI for SM8250)
- **postmarketOS** (`postmarketos-qcom-sm8250` kernel & packaging)
- **Alpine Linux**, **Phosh**, **feedbackd**, **iio-sensor-proxy**, and **hexagonrpc** developers
- **Linux kernel** `msm` / `dpu1` / `qcom-venus` / `ath11k` / `btqca` / `asoc-qcom` maintainers

## License
GPL-2.0-only (see [`LICENSE`](LICENSE)).
