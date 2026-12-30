# Запуск Mainline Linux на Xiaomi 12X (`psyche`)

<p align="center">
  <img src="../../assets/desktop-phosh.png" width="760" alt="Mainline Linux 7.3.0 + Phosh на Xiaomi 12X (psyche)">
</p>

<p align="center">
  <a href="https://github.com/standoff2jdm-droid/xiaomi-psyche-mainline"><img src="https://img.shields.io/badge/Device-Xiaomi%2012X%20(psyche%20%2F%20L3A)-orange.svg?style=flat-square" alt="Device"></a>
  <a href="https://kernel.org"><img src="https://img.shields.io/badge/Kernel-Linux%207.3.0-blue.svg?logo=linux&style=flat-square" alt="Kernel"></a>
  <a href="status-ru.md"><img src="https://img.shields.io/badge/Display-120Hz%20AMOLED%20DSC-brightgreen.svg?style=flat-square" alt="Display"></a>
  <a href="status-ru.md"><img src="https://img.shields.io/badge/Audio-Harman%20Kardon%20Stereo%20%2B%20Mic-brightgreen.svg?style=flat-square" alt="Audio"></a>
  <a href="status-ru.md"><img src="https://img.shields.io/badge/Sensors%20%26%20Haptics-SLPI%20%2B%20AW8697-brightgreen.svg?style=flat-square" alt="Sensors"></a>
  <a href="status-ru.md"><img src="https://img.shields.io/badge/Cameras-4%2F4%20(4K%20%2B%20OIS%20%2B%20AF)-brightgreen.svg?style=flat-square" alt="Cameras"></a>
  <a href="status-ru.md"><img src="https://img.shields.io/badge/Modem-X55%204G%2F5G%20%2B%20SMS%20%2B%20Calls-brightgreen.svg?style=flat-square" alt="Modem"></a>
  <a href="https://github.com/standoff2jdm-droid/xiaomi-psyche-mainline/releases"><img src="https://img.shields.io/badge/Release-v0.2--alpha-blueviolet.svg?style=flat-square" alt="Release"></a>
</p>

## Язык
**```Русский```** | [```English```](../../README.md)

## ⚠️ Предупреждение
> [!NOTE]
> - Мы не несём ответственности за кирпичи, потерянные разделы, мёртвые контроллеры питания, дисплеи, процессоры или если вы проспите работу, забыв перезагрузиться обратно в Android.
> - Проект находится в стадии активной разработки (bringup). Все действия выполняются на ваш страх и риск.

> [!CAUTION]
> **❗ НЕ прошивайте `boot_a` / `boot_b` и НЕ трогайте внутреннюю память UFS!**
>
> Этот порт запускается **на 100% безопасно с внешней USB-OTG флешки** через `fastboot boot` образа **Mu-Silicium UEFI** в оперативную память. Ваш Android остаётся полностью нетронутым.

> [!WARNING]
> **Не удаляйте запасные пункты загрузки!** Всегда оставляйте `01-psyche-mtp.conf` и `03-ram-shell.conf` на разделе `PSYCHE_ESP` на случай тестов новых ядер или DTB.
>
> **Проприетарные прошивки в репозитории не распространяются.** Извлекайте `adsp.mbn`, `slpi.mbn`, `venus.mbn` и реестр датчиков `persist` самостоятельно со своего устройства.

## Начало работы

- [**```📖 ВАЖНО: ПРОЧИТАЙ СНАЧАЛА!```**](important-ru.md)
- [**`📊 Статус проекта`**](status-ru.md)
- [**`📥 Установка (USB-OTG)`**](installation-ru.md)
- [**`🔧 Сборка из исходников`**](building-ru.md)

## Что в репозитории

- [**`🔧 Решение проблем`**](troubleshooting-ru.md)
- [**`🔬 Заметки по железу и реверс-инжинирингу`**](../../docs/hardware-notes.md)
- [**`🌳 Device Tree (sm8250-psyche-mtp-dsi-120hz.dts)`**](../../dts/sm8250-psyche-mtp-dsi-120hz.dts)
- [**`🖥️ Драйвер дисплея 120Hz AMOLED`**](../../drivers/panel-xiaomi-psyche-l3a/panel-xiaomi-psyche-l3a.c)
- [**`🔊 Аудиодрайвер Harman Kardon (sm8250.c)`**](../../drivers/snd-soc-sm8250/sm8250.c) и [**`ALSA UCM2`**](../../configs/alsa/ucm2/Qualcomm/sm8250/HiFi-psyche.conf)
- [**`🧭 Патч hexagonrpcd для SLPI-датчиков`**](../../patches/0003-hexagonrpcd-psyche-sns-reg.patch) и [**`udev-правило автоповорота`**](../../configs/udev/81-psyche-ssc-accel.rules)
- [**`🔋 UEFI-приложение оффлайн-зарядки (PsycheChargerApp)`**](../../uefi/PsycheChargerApp/PsycheChargerApp.c)
- [**`🧩 Патч ядра 1-DSC DPU`**](../../patches/0001-drm-msm-dpu-allow-single-dsc.patch)
- [**`📸 Все 4/4 драйвера камер (IMX766 OIS+C-PHY, OV13B10, OV32B40, S5K5E9)`**](../../drivers/camera/) и [**`патч qcom-camss VFE0 680 МГц`**](../../patches/0006-media-qcom-camss-sm8250-vfe0-clock-clamp.patch)
- [**`📶 5G-модем Snapdragon X55 (SDX55M)`**](../../docs/modem-sdx55m.md), [**`DTS с модемом`**](../../dts/sm8250-psyche-mtp-dsi-120hz-modem.dts), [**`патч MHI Sahara + SDX55M`**](../../patches/0007-mhi-sahara-sdx55m-flashless.patch) и [**`RO-экстрактор прошивки`**](../../scripts/modem/extract-sdx55m-fw.sh)
- [**`👆 Демон тачскрина ST FTS521`**](../../touch/psyche-fts-touch.c)

## Мейнтейнер
[<img alt="standoff2jdm-droid" src="https://images.weserv.nl/?url=https://avatars.githubusercontent.com/u/standoff2jdm-droid?v=4&w=45&fit=cover&mask=circle&maxage=7d" />](https://github.com/standoff2jdm-droid) **[@standoff2jdm-droid](https://github.com/standoff2jdm-droid)**

## Благодарности
- **Mu-Silicium** / **Project Silicium** (UEFI для SM8250)
- **postmarketOS** (ядро `postmarketos-qcom-sm8250`)
- Разработчики **Alpine Linux**, **Phosh**, **feedbackd**, **iio-sensor-proxy** и **hexagonrpc**
- Мейнтейнеры подсистем `msm` / `dpu1` / `qcom-venus` / `ath11k` / `btqca` / `asoc-qcom` в ядре Linux

## Лицензия
GPL-2.0-only (см. [`LICENSE`](../../LICENSE)).
