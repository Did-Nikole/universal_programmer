#!/usr/bin/env python3
"""
@file pack_firmware.py
@brief Package an STM32F407 application binary into a firmware.upd image
       with the 12-byte UpdateTrailer_t (chip_id, packed version, STM32 CRC32).
"""

import struct
import sys

EXPECTED_CHIP_ID = 0x00000413


def stm32_crc32(data: bytes) -> int:
    """Compute exact STM32F4 hardware CRC32 (poly 0x04C11DB7, 32-bit LE words, 0xFF pad)."""
    crc = 0xFFFFFFFF
    pad_len = (4 - (len(data) % 4)) % 4
    padded = data + (b"\xFF" * pad_len)
    for i in range(0, len(padded), 4):
        word = struct.unpack("<I", padded[i:i + 4])[0]
        crc ^= word
        for _ in range(32):
            if crc & 0x80000000:
                crc = ((crc << 1) ^ 0x04C11DB7) & 0xFFFFFFFF
            else:
                crc = (crc << 1) & 0xFFFFFFFF
    return crc


def pack_firmware(bin_path: str, out_path: str, version_str: str, chip_id: int = EXPECTED_CHIP_ID) -> None:
    """Append UpdateTrailer_t to bin_path and write out_path."""
    parts = version_str.split(".")
    if len(parts) != 3:
        raise ValueError("Version must be Major.Minor.Patch (e.g. 3.3.0)")
    major, minor, patch = int(parts[0]), int(parts[1]), int(parts[2])
    version_encoded = (major << 16) | (minor << 8) | patch

    with open(bin_path, "rb") as f:
        payload = f.read()

    crc_val = stm32_crc32(payload)
    trailer = struct.pack("<III", chip_id, version_encoded, crc_val)

    with open(out_path, "wb") as f:
        f.write(payload)
        f.write(trailer)

    print(f"[PACK] Chip ID:        0x{chip_id:08X}")
    print(f"[PACK] Ingested:       {len(payload)} bytes")
    print(f"[PACK] Target Version: {major}.{minor}.{patch} (0x{version_encoded:08X})")
    print(f"[PACK] STM32 CRC32:    0x{crc_val:08X}")
    print(f"[PACK] Output:         {out_path} ({len(payload) + 12} bytes)")


if __name__ == "__main__":
    if len(sys.argv) < 4:
        print("Usage: pack_firmware.py <input.bin> <output.upd> <Major.Minor.Patch> [chip_id_hex]")
        sys.exit(1)
    cid = int(sys.argv[4], 0) if len(sys.argv) >= 5 else EXPECTED_CHIP_ID
    pack_firmware(sys.argv[1], sys.argv[2], sys.argv[3], chip_id=cid)
