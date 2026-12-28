# 🔧 Troubleshooting

### Screen stays black after boot (but SSH works)
- Press the **Power** button once briefly — `card1-DSI-1` may be suspended by Phosh.
- Test backlight directly:
  ```sh
  echo 2000 > /sys/class/backlight/ae94000.dsi.0/brightness
  ```

### Phosh brightness slider / Wi-Fi password dialog does not work
- Check `loginctl list-sessions`. If it prints `No sessions`, ensure `greetd` + `pam_elogind.so` are enabled (see [`configs/greetd/`](../../configs/greetd/)).

### Colored stripes at the very top during early boot (`t = 0.3s`)
- Harmless: `dispcc-sm8250` reconfigures `disp_cc_pll0` while probing, briefly disturbing UEFI's old framebuffer until `panel-xiaomi-psyche-l3a` takes over.

### Bluetooth controller shows `No default controller available`
- Make sure `linux-firmware-qca` is installed and `local-bd-address` is set in the DTB (`serial@998000/bluetooth`).
- Make sure `/dev/rfkill` has mode `0666` (`configs/udev/90-psyche.rules`).

### Audio shows `Dummy Output`
- ADSP (`remoteproc2`) requires the Xiaomi `adsp_mem @ 0x8bb00000` (37 MB) mapping in DTB and `qcom/sm8250/adsp.mbn`.
- Dual `cs35l41` amps probe at `0x40` and `0x42` on `i2c-3`; full ALSA routing is still WIP.
