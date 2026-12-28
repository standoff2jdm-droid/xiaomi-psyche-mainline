# Device Tree Notes (`sm8250-psyche-mtp-dsi-120hz.dts`)

Built cleanly on top of upstream `sm8250-mtp.dtb` (no `gpi-dma` nodes that trigger SM8250 HYP panics).

## Key changes relative to `sm8250-mtp.dts`

- **Display (`ae00000.display-subsystem`, `ae94000.dsi`, `ae94400.phy`)**
  - Adds `panel@0` (`xiaomi,psyche-l3a-panel`)
  - Uses 3 RPMH LDOs: `pm8150_l14` (`vddio`, 1.8 V), `pm8150a_l2` (`dvdd`, 1.2 V), `pm8150a_l11` (`vci`, 3.0–3.312 V)
  - `reset-gpios`: TLMM GPIO 12 (`active-low`)
  - TE pin: TLMM GPIO 66 (`mdp_vsync`)
  - Disables unused `phy@88e8000` so `dispcc` probes cleanly
- **Touchscreen (`spi@990000` / `SPI4`)**
  - Removes `dmas`/`dma-names` (uses PIO mode to avoid SM8250 GPI-DMA HYP panic)
  - Exposed as `/dev/spidev4.0` for `psyche-fts-touch`
- **Buttons**
  - Enables `pon@800/pwrkey` (`KEY_POWER`, 116)
  - Enables `pon@800/resin` (`KEY_VOLUMEDOWN`, 114)
  - Adds `gpio-keys/vol-up` on `pm8150_gpios` pin 6 (`KEY_VOLUMEUP`, 115, active-low, wakeup)
- **Battery Fuel Gauge (`i2c@884000` / `i2c-15`)**
  - Adds `bq27z561@55` (`ti,bq27z561`) -> `/sys/class/power_supply/bq27z561-0`
- **Bluetooth (`serial@998000` / `uart6`)**
  - Adds `qcom,qca6390-bt` with `vddrfacmn`, `vddaon`, `vddbtcmx`, `vddrfa0p8/1p2/1p7` from `qca6390-pmu`
  - Sets `local-bd-address` so `hci0` comes up immediately without waiting for `btmgmt`
- **Audio (ADSP + Dual Cirrus Logic CS35L41)**
  - Updates reserved-memory map to match Xiaomi SM8250 XBL/TZ (`slpi_mem` `0x88c00000/0x2f00000`, `adsp_mem` `0x8bb00000/0x2500000`, `spss_mem` `0x8e000000/0x100000`, `cdsp_secure_heap` `0x8e100000/0x2400000`)
  - Enables `i2c@98c000` (`i2c-3`, PIO mode) with `cs35l41@40` (`Right`, IRQ GPIO 113) and `cs35l41@42` (`Left`, IRQ GPIO 15), shared reset GPIO 114
  - Adds `dai@0/1/2` under `q6asm-dais` and `dai@22` (`QUATERNARY_MI2S_RX`) under `q6afe-dais`
  - Points `/sound/wsa-dai-link` to `QUATERNARY_MI2S_RX` + dual `cs35l41` and removes stale `WSA_SPK1/2` routes

## Compile

```sh
dtc -I dts -O dtb -o sm8250-psyche-mtp-dsi-120hz.dtb dts/sm8250-psyche-mtp-dsi-120hz.dts
```
