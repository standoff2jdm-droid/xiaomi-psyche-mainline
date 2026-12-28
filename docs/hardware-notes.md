# Hardware Bringup Notes — Xiaomi 12X (`psyche` / board `L3A`)

## Display: CSOT 6.28" 1080x2400 120 Hz AMOLED (`dsi_l3a_mp_42_02_0a_dsc_cmd`)

- **DDIC:** Novatek NT37701 family (`mi,panel-id = <0x4c3341 0x420200>`).
- **Power rails:** `pm8150_l14` (1.8 V VDDIO), `pm8150a_l2` (1.2 V DVDD), `pm8150a_l11` (3.0–3.312 V VCI). No LAB/IBB required.
- **GPIOs:** Reset = TLMM GPIO 12 (active-low), TE = TLMM GPIO 66 (`mdp_vsync`).
- **DSC-only:** Sending `0x90 0x00` (uncompressed RGB888) keeps the panel awake (`PWR=0x9C`) but solid black.
- **1-slice only:** Sending 2-slice (`0x93` + `0x03 0x11` as used by `J1S`/`J2S`) times out (`-110`) on L3A. L3A requires **1-slice `1080x12`** (`0x90 0x01`, `0x91 ...`, `0x03 0x01`).
- **Do NOT send VESA 128-byte PPS (`0x0A`):** L3A hangs DSI (`-110`) when receiving `mipi_dsi_picture_parameter_set()`.
- **Working mainline config:** `slice_count = 1`, `slice_width = 1080`, `slice_height = 12`, `bits_per_component = 8` (Novatek `0x91` byte 0 = `0x89`), `bits_per_pixel = 8 << 4`, paired with the 1-line `dpu_encoder_update_topology()` patch (`num_dsc = 1`).
- **Backlight:** 12-bit big-endian DCS `0x51 <hi> <lo>` (`0..4095`). Remember `mipi_dsi_dcs_write()` returns byte count (`+3`) on success, whereas `backlight_ops.update_status()` must return `0`.
- **Avoid post-init `mipi_dsi_dcs_read()`:** Reading ID/PWR after `0x29 Display On` intermittently times out (`-110`) and stalls DSI.

## Touchscreen: ST FTS521 (FTM5) over SPI4

- Bus: `/dev/spidev4.0` (`spi@990000`, PIO mode — GPI-DMA removed).
- Chip ID: `36 40`.
- SPI FIFO read opcode: `0x87` (NOT I2C `0x86`).
- Reset GPIO: TLMM GPIO 33 (`/dev/gpiochip3`, 181 lines).
- Event format: ID = `ev[0] >> 4`, slot = `(ev[1] & 0xF0) >> 4`, super-resolution coordinates `10800 x 24000`.

## Wi-Fi 6 & Bluetooth 5.2: Qualcomm QCA6390

- **Wi-Fi (`ath11k_pci` on `PCIe0`):** Works out of the box. Disable powersave (`wifi.powersave = 2`) and pin permanent MAC in NetworkManager.
- **Bluetooth (`qcom,qca6390-bt` on `uart6` / `serial@998000`):**
  - Requires `bluez`, `bluez-openrc`, `bluez-btmgmt`, `linux-firmware-qca` (`htbtfw20.tlv`, `htnv20.bin`).
  - Needs `local-bd-address` in DT (otherwise `hci0` stays unindexed until `btmgmt public-addr` is run).
  - Needs `KERNEL=="rfkill", MODE="0666"` udev rule for non-root toggle in Phosh.

## Side Buttons

- **Power:** `pm8941_pwrkey` (`pon@800/pwrkey`). Set `HandlePowerKey=ignore` + `HandlePowerKeyLongPress=poweroff` in `elogind` so short presses let Phosh sleep/wake the screen instead of shutting down.
- **Volume Down:** `pm8941_resin` (`pon@800/resin`, `KEY_VOLUMEDOWN = 114`).
- **Volume Up:** `gpio-keys` on `pm8150_gpios` pin 6 (`KEY_VOLUMEUP = 115`, active-low).

## Battery Fuel Gauge: TI BQ27Z561

- I2C15 (`i2c@884000`), address `0x55`.
- Reports capacity %, voltage (µV), current (µA), temperature (0.1 °C), cycle count via `/sys/class/power_supply/bq27z561-0`.

## Audio: Qualcomm Q6 ADSP + Dual Cirrus Logic CS35L41

- Requires Xiaomi SM8250 reserved-memory layout (`adsp_mem = 0x8bb00000`, size `0x2500000` / 37 MB).
- `remoteproc2` (`adsp`) boots cleanly with `qcom/sm8250/adsp.mbn`.
- Dual speaker amps on I2C3 (`i2c@98c000`, PIO mode): `cs35l41@40` (Right, IRQ GPIO 113) and `cs35l41@42` (Left, IRQ GPIO 15), shared reset GPIO 114. Both probe as `Cirrus Logic CS35L41 (35a40), Revision: B2`.
- `q6asm-dais` requires explicit `dai@0/1/2` child nodes; `/sound/wsa-dai-link` must drop stale `WSA_SPK1/2` routes.
