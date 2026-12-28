<img align="right" src="https://raw.githubusercontent.com/standoff2jdm-droid/xiaomi-psyche-mainline/main/psyche.jpg" width="380" alt="Mainline Linux Running On A Xiaomi 12X">

# Running Mainline Linux on the Xiaomi 12X

[![Device](https://img.shields.io/badge/Device-Xiaomi%2012X%20(psyche)-orange.svg?style=flat-square)](https://github.com/standoff2jdm-droid/xiaomi-psyche-mainline)
[![Kernel](https://img.shields.io/badge/Kernel-Linux%207.3.0-blue.svg?logo=linux&style=flat-square)](https://kernel.org)
[![Status](https://img.shields.io/badge/Display-120Hz%20AMOLED%20Working-brightgreen.svg?style=flat-square)](guide/English/status.md)

## Language
[```Русский```](/guide/Russian/README-RU.md) | **```English```**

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

## Get Started

- [**```📖 IMPORTANT: READ FIRST!```**](guide/English/important.md)
- [**`📊 Project status`**](guide/English/status.md)
- [**`📥 Installation (USB-OTG)`**](guide/English/installation-en.md)
- [**`🔧 Building from source`**](guide/English/building-en.md)

## Miscellaneous

- [**`🔧 Troubleshooting`**](guide/English/troubleshooting-en.md)
- [**`🔬 Hardware & Reverse-Engineering Notes`**](docs/hardware-notes.md)
- [**`🌳 Device Tree (sm8250-psyche-mtp-dsi-120hz.dts)`**](dts/sm8250-psyche-mtp-dsi-120hz.dts)
- [**`🖥️ 120Hz AMOLED Panel Driver`**](drivers/panel-xiaomi-psyche-l3a/panel-xiaomi-psyche-l3a.c)
- [**`🧩 1-DSC DPU Kernel Patch`**](patches/0001-drm-msm-dpu-allow-single-dsc.patch)
- [**`👆 ST FTS521 Touch Daemon`**](touch/psyche-fts-touch.c)

## Maintainers
[<img alt="standoff2jdm-droid" src="https://images.weserv.nl/?url=https://avatars.githubusercontent.com/u/standoff2jdm-droid?v=4&w=45&fit=cover&mask=circle&maxage=7d" />](https://github.com/standoff2jdm-droid) **[@standoff2jdm-droid](https://github.com/standoff2jdm-droid)**

## Thanks & Upstream Projects
- **Mu-Silicium** / **Project Silicium** (UEFI for SM8250)
- **postmarketOS** (`postmarketos-qcom-sm8250` kernel & packaging)
- **Alpine Linux** & **Phosh** developers
- **Linux kernel** `msm` / `dpu1` / `ath11k` / `btqca` maintainers

## License
GPL-2.0-only (see [`LICENSE`](LICENSE)).
