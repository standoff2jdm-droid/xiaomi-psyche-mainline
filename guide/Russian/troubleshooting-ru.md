# 🔧 Решение проблем

### Экран чёрный после загрузки (но SSH работает)
- Нажмите коротко кнопку **питания** — `card1-DSI-1` мог уснуть.
- Проверьте подсветку вручную:
  ```sh
  echo 2000 > /sys/class/backlight/ae94000.dsi.0/brightness
  ```

### Не работает ползунок яркости / окно пароля Wi-Fi в Phosh
- Проверьте `loginctl list-sessions`. Если там `No sessions`, включите `greetd` + `pam_elogind.so` (см. [`configs/greetd/`](../../configs/greetd/)).

### Цветные полосы сверху на старте (`t = 0.3s`)
- Это безопасно: `dispcc-sm8250` перенастраивает `disp_cc_pll0` до загрузки `panel-xiaomi-psyche-l3a`.

### Bluetooth пишет `No default controller available`
- Проверьте наличие пакета `linux-firmware-qca` и свойства `local-bd-address` в DTB (`serial@998000/bluetooth`).
- Проверьте права на `/dev/rfkill` (`0666`, см. `configs/udev/90-psyche.rules`).

### В системе звук `Dummy Output`
- Для старта ADSP (`remoteproc2`) нужны `adsp_mem @ 0x8bb00000` (37 МБ) в DTB и файл `qcom/sm8250/adsp.mbn`.
- Оба усилителя `cs35l41` определяются на `i2c-3` (`0x40`, `0x42`), полная ALSA-маршрутизация ещё дорабатывается.
