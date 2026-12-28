# 📊 Статус проекта — Xiaomi 12X (`psyche`)

| Подсистема | Компонент | Статус | Примечания |
|---|---|---|---|
| Загрузчик | Mu-Silicium UEFI + `systemd-boot` | ✅ Работает | Запуск в RAM через `fastboot boot`, внутренний UFS не трогается |
| Оффлайн-зарядка UEFI | `PsycheChargerApp` (`EFI_CHARGER_EX_PROTOCOL` + GOP) | ✅ Работает | Чёрный AMOLED-экран зарядки с вольтажом, %, анимацией и управлением кнопками |
| Дисплей | CSOT 6.28" 1080×2400 120 Гц AMOLED (`NT37701`) | ✅ Работает | Нативные 120 Гц DSC 1.1 (патч `1-DSC` + `panel-xiaomi-psyche-l3a`) |
| Подсветка | 12-bit DCS `0x51` | ✅ Работает | Ползунок яркости в Phosh работает через `greetd` + `pam_elogind` |
| GPU | Adreno 650 (`freedreno` / `Turnip`) | ✅ Работает | OpenGL ES 3.2 + Vulkan 1.4 |
| Аппаратное видео | Qualcomm `qcom-venus` V4L2 M2M | ✅ Работает | `/dev/video0` (декодер) и `/dev/video1` (энкодер) с родной `venus.mbn` |
| Тачскрин | ST FTS521 (`SPI4` `/dev/spidev4.0`) | ✅ Работает | Демон `psyche-fts-touch` → `/dev/uinput` |
| Стереодинамики | Двойной Cirrus Logic `CS35L41` (`i2c-3 @ 0x40/0x42`) | ✅ Работает | Настоящее стерео Harman Kardon (`TERTIARY_MI2S_RX`, `sd-lines=1`, `sm8250.c` + UCM2) |
| Микрофоны | `WCD9380` `AMIC1` (нижний) / `AMIC5` (верхний) | ✅ Работает | Запись звука проверена через `TX_CODEC_DMA_TX_3` и PulseAudio UCM2 |
| Линейный вибромотор | Awinic `AW8697` (`i2c-11 @ 0x5a`) | ✅ Работает | Встроенный `aw8695-haptics` (`EV_FF` / `FF_RUMBLE`), интеграция с `feedbackd` |
| Датчики SLPI | `lsm6dso` (акселерометр), `tmd3719` (свет), `ak991x` (компас) | ✅ Работает | Родная `slpi.mbn` + патченый `hexagonrpcd` + `iio-sensor-proxy`; автоповорот экрана работает |
| Wi-Fi 6 | Qualcomm `QCA6390` (`ath11k_pci`) | ✅ Работает | Постоянный MAC + `wifi.powersave = 2` |
| Bluetooth 5.2 | Qualcomm `QCA6390` (`uart6` / `qca6390-bt`) | ✅ Работает | BlueZ 5.88, поиск и сопряжение; `local-bd-address` в DTB |
| Накопители | 128 ГБ UFS 3.1 (`ufshcd`) + USB-OTG Host | ✅ Работает | Внутренний UFS читается; система безопасно грузится с внешней USB-флешки |
| Батарея и зарядка | TI `bq27z561` (`i2c-15 @ 0x55`) + `PM8150B` (`qcom_smbx`) | ✅ Работает | %, мВ, мА, температура, циклы + контроллер SMB5 (`4.45В` / `6.0А`) |
| USB-C PD / MiPPS | `PM8150B` `typec@1500` (`CONFIG_TYPEC_TCPM_XIAOMI_MIPPS`) | ⚠️ Частично | Готово в DTB; `usb@a600000` пока в `dr_mode="host"` ради загрузки с USB-OTG флешки |
| Боковые кнопки | Power (`pm8941_pwrkey`), Vol- (`resin`), Vol+ (`gpio-keys`) | ✅ Работает | Короткое нажатие Power гасит/будит экран через `elogind` |
| Камеры / Сканер / 5G Модем | `CAMSS` / Goodix / Внешний `SDX55M` (PCIe2) | ❌ Пока нет | Для внешнего модема `SDX55M` на SM8250 нет апстримного драйвера `esoc` в Linux 7.3 |
