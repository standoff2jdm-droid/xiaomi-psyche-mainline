# 📊 Статус проекта — Xiaomi 12X (`psyche`)

| Подсистема | Компонент | Статус | Примечания |
|---|---|---|---|
| Загрузчик | Mu-Silicium UEFI + `systemd-boot` | ✅ Работает | Запуск в RAM через `fastboot boot`, UFS не тронута |
| USB Host | `dwc3` USB 2.0 Host (OTG) | ✅ Работает | Загрузка системы с внешней USB-флешки |
| Дисплей | CSOT 6.28" 1080×2400 120 Гц AMOLED (`NT37701`) | ✅ Работает | Нативные 120 Гц DSC 1.1 (патч `1-DSC` + `panel-xiaomi-psyche-l3a`) |
| Подсветка | 12-bit DCS `0x51` | ⚠️ Частично | Работает через sysfs (`100..4095`); ползунок Phosh требует сессии `greetd`/`elogind` |
| GPU | Adreno 650 (`freedreno` / `Turnip`) | ✅ Работает | OpenGL ES 3.2 + Vulkan 1.4 |
| Тачскрин | ST FTS521 (`SPI4` `/dev/spidev4.0`) | ✅ Работает | Демон `psyche-fts-touch` → `/dev/uinput` |
| Wi-Fi 6 | Qualcomm `QCA6390` (`ath11k_pci`) | ✅ Работает | Постоянный MAC + `wifi.powersave = 2` |
| Bluetooth 5.2 | Qualcomm `QCA6390` (`uart6` / `qca6390-bt`) | ✅ Работает | BlueZ 5.88, видит устройства; `local-bd-address` в DTB |
| Боковые кнопки | Power (`pm8941_pwrkey`), Vol- (`resin`), Vol+ (`gpio-keys`) | ✅ Работает | Короткое нажатие Power гасит/будит экран через `elogind` |
| Датчик батареи | TI `bq27z561` (`i2c-15 @ 0x55`) | ✅ Работает | %, напряжение, ток, температура, циклы |
| Аудио DSP | Qualcomm Q6 `ADSP` (`remoteproc2`) | ✅ Работает | `adsp.mbn` запускается (`running`) с `adsp_mem @ 0x8bb00000` |
| Динамики | Двойной Cirrus Logic `CS35L41` (`i2c-3 @ 0x40/0x42`) | 🚧 В работе | Оба определяются как Rev B2; ALSA-маршрутизация в процессе |
| Ранний дисплей | Загрузка панели в `initramfs` | 🚧 В работе | Загружается на `t=0.64s`, экран просыпается по нажатию Power |
| Камеры / Датчики / Модем | — | ❌ Не начато | — |
