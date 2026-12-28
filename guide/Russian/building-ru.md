# 🔧 Сборка из исходников

## 1. Драйвер панели (`panel-xiaomi-psyche-l3a.ko`)
```sh
make -C /path/to/linux-7.3 M=$PWD/drivers/panel-xiaomi-psyche-l3a \
     ARCH=arm64 LLVM=1 KBUILD_MODPOST_WARN=1 -j$(nproc) modules
```

## 2. Патч ядра 1-DSC
Либо примените [`patches/0001-drm-msm-dpu-allow-single-dsc.patch`](../../patches/0001-drm-msm-dpu-allow-single-dsc.patch) к исходникам Linux 7.3, либо пропатчите стоковое ядро `postmarketos-qcom-sm8250` 7.3.0:
```sh
python3 scripts/patch_pmos_1dsc.py linux.efi linux-1dsc.efi
```

## 3. Device Tree
```sh
dtc -I dts -O dtb -o sm8250-psyche-mtp-dsi-120hz.dtb dts/sm8250-psyche-mtp-dsi-120hz.dts
```

## 4. Демон тачскрина (`psyche-fts-touch`)
```sh
make -C touch CC=aarch64-linux-gnu-gcc
```
