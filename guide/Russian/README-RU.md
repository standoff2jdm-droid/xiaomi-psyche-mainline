<img align="right" src="https://raw.githubusercontent.com/standoff2jdm-droid/xiaomi-psyche-mainline/main/psyche.jpg" width="380" alt="Mainline Linux на Xiaomi 12X">

# Запуск Mainline Linux на Xiaomi 12X

[![Device](https://img.shields.io/badge/Device-Xiaomi%2012X%20(psyche)-orange.svg?style=flat-square)](https://github.com/standoff2jdm-droid/xiaomi-psyche-mainline)
[![Kernel](https://img.shields.io/badge/Kernel-Linux%207.3.0-blue.svg?logo=linux&style=flat-square)](https://kernel.org)
[![Status](https://img.shields.io/badge/Display-120Hz%20AMOLED%20Working-brightgreen.svg?style=flat-square)](status-ru.md)

## Язык
**```Русский```** | [```English```](/README.md)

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

## Начало работы

- [**```📖 ВАЖНО: ПРОЧИТАЙ СНАЧАЛА!```**](important-ru.md)
- [**`📊 Статус проекта`**](status-ru.md)
- [**`📥 Установка (USB-OTG)`**](installation-ru.md)
- [**`🔧 Сборка из исходников`**](building-ru.md)

## Дополнительно

- [**`🔧 Решение проблем`**](troubleshooting-ru.md)
- [**`🔬 Заметки по железу и реверс-инжинирингу`**](../../docs/hardware-notes.md)
- [**`🌳 Device Tree (sm8250-psyche-mtp-dsi-120hz.dts)`**](../../dts/sm8250-psyche-mtp-dsi-120hz.dts)
- [**`🖥️ Драйвер дисплея 120Hz AMOLED`**](../../drivers/panel-xiaomi-psyche-l3a/panel-xiaomi-psyche-l3a.c)
- [**`🧩 Патч ядра 1-DSC DPU`**](../../patches/0001-drm-msm-dpu-allow-single-dsc.patch)
- [**`👆 Демон тачскрина ST FTS521`**](../../touch/psyche-fts-touch.c)

## Мейнтейнер
[<img alt="standoff2jdm-droid" src="https://images.weserv.nl/?url=https://avatars.githubusercontent.com/u/standoff2jdm-droid?v=4&w=45&fit=cover&mask=circle&maxage=7d" />](https://github.com/standoff2jdm-droid) **[@standoff2jdm-droid](https://github.com/standoff2jdm-droid)**

## Благодарности
- **Mu-Silicium** / **Project Silicium** (UEFI для SM8250)
- **postmarketOS** (ядро `postmarketos-qcom-sm8250`)
- Разработчики **Alpine Linux** и **Phosh**
- Мейнтейнеры подсистем `msm` / `dpu1` / `ath11k` / `btqca` в ядре Linux

## Лицензия
GPL-2.0-only (см. [`LICENSE`](../../LICENSE)).
