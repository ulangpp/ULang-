#!/usr/bin/env python3
"""Build a bootable ISO 9660 + El Torito CD-ROM image (os/ulangos.iso)."""

import math
import os
import struct
import sys

SECTOR = 2048


def both16(v: int) -> bytes:
    return struct.pack("<H", v) + struct.pack(">H", v)


def both32(v: int) -> bytes:
    return struct.pack("<I", v) + struct.pack(">I", v)


def pad_sector(data: bytes) -> bytes:
    rem = len(data) % SECTOR
    return data if rem == 0 else data + b"\x00" * (SECTOR - rem)


def iso_dir_record(name: bytes, lba: int, size: int, is_dir: bool) -> bytes:
    flags = 0x02 if is_dir else 0x00
    name_len = len(name)
    rec_len = 33 + name_len
    if rec_len % 2 == 1:
        rec_len += 1
    rec = bytearray(rec_len)
    rec[0] = rec_len
    rec[1] = 0
    rec[2:10] = both32(lba)
    rec[10:18] = both32(size)
    rec[18:25] = bytes([126, 12, 6, 1, 30, 0, 0])
    rec[25] = flags
    rec[26] = 0
    rec[27] = 0
    rec[28:32] = both16(1)
    rec[32] = name_len
    rec[33 : 33 + name_len] = name
    return bytes(rec)


def build_iso(elf_path: str, cdboot_path: str, out_iso: str, hdboot_path: str | None = None) -> None:
    elf_data = open(elf_path, "rb").read()
    if len(elf_data) <= 0x1000:
        raise RuntimeError(f"{elf_path} is too small to be a Multiboot ELF")
    kernel_flat = elf_data[0x1000:]

    cdboot = bytearray(open(cdboot_path, "rb").read())
    if len(cdboot) > 1024:
        raise RuntimeError("cdboot.bin exceeds 1024 bytes (offset 1024..1535 reserved for hdboot.bin)")
    cdboot += b"\x00" * (SECTOR - len(cdboot))

    if hdboot_path is None:
        cand = os.path.join(os.path.dirname(os.path.abspath(cdboot_path)), "hdboot.bin")
        if os.path.exists(cand):
            hdboot_path = cand

    hdboot_data = b"\x00" * 512
    if hdboot_path and os.path.exists(hdboot_path):
        raw_hb = open(hdboot_path, "rb").read()
        if len(raw_hb) != 512:
            raise RuntimeError(f"{hdboot_path} must be exactly 512 bytes (got {len(raw_hb)})")
        hdboot_data = raw_hb
        cdboot[1024 : 1024 + 512] = hdboot_data

    readme_data = (
        b"ULang++ OS v2.0\r\n"
        b"Bootable x86_64 Bare-Metal OS written in ULang++.\r\n"
        b"Features: ULangFS v1, ATA PIO Disk Driver, Disk Installer, Intel e1000 TCP/IP Stack.\r\n"
        b"Run: qemu-system-x86_64w.exe -cdrom os/ulangos.iso -hda os/disk.img -nic user,model=e1000 -display gtk\r\n"
    )

    lba_boot_cat = 19
    lba_cdboot = 20
    lba_lpath = 21
    lba_mpath = 22
    lba_root_dir = 23
    lba_boot_dir = 24

    lba_readme = 25
    readme_secs = max(1, math.ceil(len(readme_data) / SECTOR))

    lba_hdboot = lba_readme + readme_secs
    hdboot_secs = 1

    lba_elf = lba_hdboot + hdboot_secs
    elf_secs = max(1, math.ceil(len(elf_data) / SECTOR))

    lba_kflat = lba_elf + elf_secs
    kflat_secs = max(1, math.ceil(len(kernel_flat) / SECTOR))

    total_sectors = lba_kflat + kflat_secs

    # Patch cdboot.bin metadata header at offset 0x04
    struct.pack_into("<III", cdboot, 4, lba_kflat, kflat_secs, len(kernel_flat))

    lpath = bytearray()
    lpath += struct.pack("<BBIB", 1, 0, lba_root_dir, 1) + b"\x00\x00"
    lpath += struct.pack("<BBIB", 4, 0, lba_boot_dir, 1) + b"BOOT"
    mpath = bytearray()
    mpath += struct.pack(">BBIB", 1, 0, lba_root_dir, 1) + b"\x00\x00"
    mpath += struct.pack(">BBIB", 4, 0, lba_boot_dir, 1) + b"BOOT"

    root_dir = bytearray()
    root_dir += iso_dir_record(b"\x00", lba_root_dir, SECTOR, True)
    root_dir += iso_dir_record(b"\x01", lba_root_dir, SECTOR, True)
    root_dir += iso_dir_record(b"BOOT", lba_boot_dir, SECTOR, True)
    root_dir += iso_dir_record(b"README.TXT;1", lba_readme, len(readme_data), False)

    boot_dir = bytearray()
    boot_dir += iso_dir_record(b"\x00", lba_boot_dir, SECTOR, True)
    boot_dir += iso_dir_record(b"\x01", lba_root_dir, SECTOR, True)
    boot_dir += iso_dir_record(b"HDBOOT.BIN;1", lba_hdboot, len(hdboot_data), False)
    boot_dir += iso_dir_record(b"KERNEL.BIN;1", lba_kflat, len(kernel_flat), False)
    boot_dir += iso_dir_record(b"ULANGOS.ELF;1", lba_elf, len(elf_data), False)

    # Sector 16: Primary Volume Descriptor
    pvd = bytearray(SECTOR)
    pvd[0] = 1
    pvd[1:6] = b"CD001"
    pvd[6] = 1
    pvd[8:40] = b"ULANGPP".ljust(32, b" ")
    pvd[40:72] = b"ULANGOS".ljust(32, b" ")
    pvd[80:88] = both32(total_sectors)
    pvd[120:124] = both16(1)
    pvd[124:128] = both16(1)
    pvd[128:132] = both16(SECTOR)
    pvd[132:140] = both32(len(lpath))
    pvd[140:144] = struct.pack("<I", lba_lpath)
    pvd[148:152] = struct.pack(">I", lba_mpath)
    pvd[156:190] = iso_dir_record(b"\x00", lba_root_dir, SECTOR, True)
    pvd[190:318] = b"ULANGOS".ljust(128, b" ")
    pvd[318:446] = b"ULANGPP".ljust(128, b" ")
    pvd[813:830] = b"2026120601300000\x00"
    pvd[830:847] = b"2026120601300000\x00"
    pvd[881] = 1

    # Sector 17: El Torito Boot Record Volume Descriptor
    et_desc = bytearray(SECTOR)
    et_desc[0] = 0
    et_desc[1:6] = b"CD001"
    et_desc[6] = 1
    et_desc[7:39] = b"EL TORITO SPECIFICATION".ljust(32, b"\x00")
    et_desc[71:75] = struct.pack("<I", lba_boot_cat)

    # Sector 18: Volume Descriptor Set Terminator
    vdt = bytearray(SECTOR)
    vdt[0] = 255
    vdt[1:6] = b"CD001"
    vdt[6] = 1

    # Sector 19: El Torito Boot Catalog
    cat = bytearray(SECTOR)
    val = bytearray(32)
    val[0] = 0x01
    val[1] = 0x00
    val[4:28] = b"ULangOS".ljust(24, b"\x00")
    val[30] = 0x55
    val[31] = 0xAA
    words = struct.unpack("<16H", val)
    csum = (-sum(words)) & 0xFFFF
    struct.pack_into("<H", val, 28, csum)
    cat[0:32] = val

    boot_entry = bytearray(32)
    boot_entry[0] = 0x88
    boot_entry[1] = 0x00
    struct.pack_into("<H", boot_entry, 2, 0x07C0)
    boot_entry[4] = 0x00
    struct.pack_into("<H", boot_entry, 6, 4)
    struct.pack_into("<I", boot_entry, 8, lba_cdboot)
    cat[32:64] = boot_entry

    os.makedirs(os.path.dirname(os.path.abspath(out_iso)), exist_ok=True)
    with open(out_iso, "wb") as f:
        f.write(b"\x00" * (16 * SECTOR))
        f.write(pvd)
        f.write(et_desc)
        f.write(vdt)
        f.write(cat)
        f.write(cdboot)
        f.write(pad_sector(bytes(lpath)))
        f.write(pad_sector(bytes(mpath)))
        f.write(pad_sector(bytes(root_dir)))
        f.write(pad_sector(bytes(boot_dir)))
        f.write(pad_sector(readme_data))
        f.write(pad_sector(hdboot_data))
        f.write(pad_sector(elf_data))
        f.write(pad_sector(kernel_flat))

    print(
        f"[OK] built {out_iso} ({total_sectors} sectors, "
        f"{total_sectors * SECTOR} bytes; kernel payload {len(kernel_flat)} bytes @ LBA {lba_kflat})"
    )


if __name__ == "__main__":
    if len(sys.argv) < 4 or len(sys.argv) > 5:
        print("usage: mkiso.py <ulangos.elf> <cdboot.bin> <out.iso> [hdboot.bin]")
        sys.exit(1)
    hb = sys.argv[4] if len(sys.argv) == 5 else None
    build_iso(sys.argv[1], sys.argv[2], sys.argv[3], hb)
