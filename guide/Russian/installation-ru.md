# 📥 Установка (USB-OTG, безопасно для Android)

## Требования
- Xiaomi 12X (`psyche`) с разблокированным загрузчиком
- USB-OTG флешка (от 8 ГБ)
- ПК с `fastboot`, `dtc`, `python3` и компилятором (`clang`/`llvm`)

## 1. Разметка флешки
Создайте два раздела (см. [`scripts/flash_usb_linux.sh`](../../scripts/flash_usb_linux.sh)):
- Раздел 1 (`PSYCHE_ESP`): **512 МБ**, FAT32
- Раздел 2 (`PSYCHE_LINUX`): остальное место, ext4

## 2. Копирование загрузочных файлов
На раздел `PSYCHE_ESP` поместите:
- `systemd-boot` в `EFI/BOOT/BOOTAA64.EFI`
- `linux.efi` (стоковое ядро `postmarketos-qcom-sm8250` 7.3.0) и `linux-1dsc.efi` (собирается скриптом `scripts/patch_pmos_1dsc.py`)
- `initramfs-psyche.cpio.gz` и `initramfs-psyche-dsi.cpio.gz`
- Скомпилированные DTB в `dtbs/`
- Конфиги загрузчика из [`configs/loader/`](../../configs/loader/)

## 3. Установка конфигов в rootfs
На раздел `PSYCHE_LINUX` скопируйте:
- `configs/udev/90-psyche.rules` → `/etc/udev/rules.d/`
- `configs/elogind/99-phosh.conf` → `/etc/elogind/logind.conf.d/`
- `configs/NetworkManager/wifi-powersave-off.conf` → `/etc/NetworkManager/conf.d/`
- `configs/greetd/*` → `/etc/greetd/`, `/etc/pam.d/greetd`, `/usr/local/bin/`
- `configs/local.d/psyche-hw.start` → `/etc/local.d/`
- Модуль `panel-xiaomi-psyche-l3a.ko` → `/lib/modules/7.3.0/extra/` + `depmod -a 7.3.0`
- Демон `psyche-fts-touch` → `/usr/local/bin/`

## 4. Запуск через Mu-Silicium UEFI
1. Переведите Xiaomi 12X в режим **Fastboot**.
2. Выполните:
   ```sh
   fastboot boot Mu-psyche-RELEASE.img
   ```
3. Подключите USB-OTG флешку.
4. `systemd-boot` автоматически загрузит пункт #6 (`06-psyche-dsi-live.conf`) через 3 секунды.
