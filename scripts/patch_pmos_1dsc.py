#!/usr/bin/env python3
"""
Binary-patch the stock postmarketos-qcom-sm8250 Linux 7.3.0 EFI zboot image
into an uncompressed ARM64 PE32+ EFI image with 1-DSC (num_dsc = 1) enabled.

Exact instruction patched inside dpu_encoder_update_topology():
    0xaeb084: 1a889508  cinc w8, w8, hi   ->   d503201f  nop

This preserves 100% of postmarketOS kernel ABI/modules/patches while letting
SM8250 DPU drive the Xiaomi 12X (L3A) 1-slice 1080x12 AMOLED panel at 120 Hz.
"""
import gzip
import struct
import sys


PATCH_OFFSET = 0xAEB084
EXPECTED_INSN = 0x1A889508  # cinc w8, w8, hi
PATCH_INSN = 0xD503201F     # nop


def main() -> int:
    if len(sys.argv) != 3:
        print(f"Usage: {sys.argv[0]} <input-linux.efi> <output-Image-1dsc.efi>")
        return 1

    src, dst = sys.argv[1], sys.argv[2]
    data = open(src, "rb").read()
    off, sz = struct.unpack_from("<II", data, 8)
    img = bytearray(gzip.decompress(data[off : off + sz]))

    if img[:2] != b"MZ":
        raise RuntimeError("Decompressed payload is not a valid ARM64 PE/EFI Image")

    insn = struct.unpack_from("<I", img, PATCH_OFFSET)[0]
    if insn != EXPECTED_INSN:
        raise RuntimeError(
            f"Unexpected instruction at 0x{PATCH_OFFSET:x}: "
            f"got 0x{insn:08x}, expected 0x{EXPECTED_INSN:08x}"
        )

    struct.pack_into("<I", img, PATCH_OFFSET, PATCH_INSN)

    with open(dst, "wb") as f:
        f.write(img)

    print(f"Wrote patched uncompressed ARM64 EFI Image: {dst} ({len(img)} bytes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
