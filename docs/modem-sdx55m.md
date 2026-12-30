# Snapdragon X55 5G Modem (`SDX55M`) Bringup on Xiaomi 12X (`psyche`)

The Xiaomi 12X (`psyche` / `SM8250-AC`) uses an external **flashless Qualcomm SDX55M** 5G modem attached over **PCIe2 (`pcie@1c10000`)**.

## Hardware Wiring (Verified Against Stock `psyche` DTB)
- **PCIe controller:** `pcie2` (`0x1c10000`, 2 lanes) + `pcie2_phy` (`vdda-phy = L5A 0.875V`, `vdda-pll = L9A 1.2V`), `pcie2-default-state` (`gpio85` PERST#, `gpio86` CLKREQ#, `gpio87` WAKE#).
- **MSI routing:** GICv3 Message-Based Interrupts (`mbi-ranges = <864 32>`, `mbi-alias = <0x0 0x17a10000>`) on `&intc`, with `msi-map = <0x0 &intc 0x0 0x1000>` on `&pcie2` so modem MSI writes do not fault in the SMMU.
- **Endpoint DT node:** `wwan@0 { compatible = "pci17cb,0306"; reg = <0x10000 0 0 0 0>; qcom,flashless; };`.
- **Control GPIOs:** `AP2MDM_STATUS` (`gpio56`, output-high), `AP2MDM_ERRFATAL` (`gpio57`, output-low), `MDM2AP_ERRFATAL` (`gpio1`, input), `MDM2AP_STATUS` (`gpio3`, input).

## Kernel & Userspace Requirements
1. **Kernel patch:** Apply [`patches/0007-mhi-sahara-sdx55m-flashless.patch`](../patches/0007-mhi-sahara-sdx55m-flashless.patch) (MHI Sahara v9 + Flashless SDX55M RFC v1) and build modules:
   - `mhi`, `mhi_pci_generic`, `mhi_sahara`, `wwan`, `mhi_wwan_ctrl`, `mhi_wwan_mbim`, `mhi_net`, `qrtr-mhi` (also rebuild `ath11k` / `ath11k_pci` due to `struct mhi_controller` change).
2. **Firmware extraction (strictly read-only from your own device):**
   - Run [`scripts/modem/extract-sdx55m-fw.sh`](../scripts/modem/extract-sdx55m-fw.sh) to copy the 17 Sahara boot images + `modem_pr/` from `modem_a`/`modem_b` and `efs1..3.bin` / `mdmddr.mbn` from `mdm1m9kefs1..3` / `mdmddr` into `/lib/firmware/qcom/sdx55m/`.
   - **Important symlink:** stock `modem_a` stores `xbl_cfg.elf`, while `mhi_pci_generic` requests `xbl_config.elf` (`ln -sf xbl_cfg.elf /lib/firmware/qcom/sdx55m/xbl_config.elf`).
3. **RF Driver Over QRTR TFTP (`tqftpserv` `sid=4096, iid=3`):**
   - During MPSS boot (`rfm_init()`), SDX55M requests `/readonly/firmware/image/modem_pr/so/592_0_0.mbn` (plus `mbn_hw.dig` / `mbn_sw.dig`) over QRTR TFTP **`sid=4096, iid=3`** (`version=3, instance=0` in `libqrtr` encoding), whereas stock `tqftpserv` only advertises `iid=0`.
   - Serving `/lib/firmware/modem_pr` on QRTR `sid=4096, iid=3` allows `rfm_init()` to succeed, unlocking all GSM / 3G / 4G LTE (`1..42, 48, 66`) and **5G NR (`n1, n3, n5, n7, n8, n20, n28, n38, n40, n41, n66, n77, n78`)** bands and bringing the modem online.
4. **QRTR MHI Race & Dual-SIM (`ModemManager`):**
   - If `qcom_mhi_qrtr` misses early `NEW_SERVER` announcements when transitioning to Mission Mode, unbinding and rebinding `mhi*_IPCR` immediately exposes all 41 Node 3 QMI services.
   - `ModemManager 1.24` requires single-active-SIM (DSSS) mode: power down the inactive SIM slot in RAM and bind the active USIM AID to `primary-gw-provisioning` to switch cleanly between SIM 1 and SIM 2.

## Verified Working Features
- **4G LTE mobile data:** live ICMP (`8.8.8.8`) and TCP/HTTP over `mhi_hwip0` (`raw-ip`).
- **5G NR bands unlocked:** `n1, n3, n5, n7, n8, n20, n28, n38, n40, n41, n66, n77, n78`.
- **SMS:** verified via `ModemManager` (`mmcli --messaging-list-sms`).
- **Dual SIM switching:** both SIM Slot 1 and SIM Slot 2 verified on live 4G LTE.
- **Voice calls (signaling):** live outgoing voice call verified (`mmcli --voice-create-call` → `ringing-out` → `active`). Voice audio routing (`Q6Voice` / `VoiceMMode1` + ALSA UCM2 `Voice Call`) is the next WIP step.
