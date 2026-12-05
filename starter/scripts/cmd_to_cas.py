#!/usr/bin/env python3
"""Convert TRS-80 CMD load records to a Model I Level II SYSTEM cassette.

Formats checked against nickandrew/nick-src-trs80/bin/cmdfile.py and
lkesteloot/trs80/packages/trs80-base/src/SystemProgram.ts.
"""
import argparse
from pathlib import Path


def parse_cmd(data):
    blocks = []
    pos = 0
    while pos + 2 <= len(data):
        kind, length = data[pos:pos + 2]
        pos += 2
        if kind == 2:
            if pos + 2 > len(data):
                raise ValueError("Truncated CMD execution address")
            if not blocks:
                raise ValueError("CMD has no load records")
            return blocks, int.from_bytes(data[pos:pos + 2], "little")
        if kind == 1:
            length = (length - 2) % 256 or 256
            if pos + 2 + length > len(data):
                raise ValueError("Truncated CMD load record")
            address = int.from_bytes(data[pos:pos + 2], "little")
            pos += 2
            payload = data[pos:pos + length]
            pos += length
            if address + length > 65536:
                raise ValueError("CMD load record wraps address space")
            blocks.append((address, payload))
        elif 3 <= kind <= 31:
            if pos + length > len(data):
                raise ValueError("Truncated CMD metadata")
            pos += length
        else:
            raise ValueError(f"Unsupported CMD record 0x{kind:02x}")
    raise ValueError("CMD has no execution address")


def encode_system(blocks, entry, name):
    name = name.upper()
    if not 1 <= len(name) <= 6 or any(c not in "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 " for c in name):
        raise ValueError("Cassette name must be 1..6 uppercase ASCII letters/digits/spaces")
    out = bytearray(256)
    out.extend(b"\xa5\x55" + name.ljust(6).encode("ascii"))
    for address, payload in blocks:
        for offset in range(0, len(payload), 256):
            chunk = payload[offset:offset + 256]
            dest = address + offset
            out.extend((0x3c, len(chunk) % 256, dest & 255, dest >> 8))
            out.extend(chunk)
            out.append(((dest & 255) + (dest >> 8) + sum(chunk)) & 255)
    out.extend((0x78, entry & 255, entry >> 8))
    return bytes(out)


def parse_system(data):
    pos = 0
    while pos < len(data) and data[pos] == 0:
        pos += 1
    if data[pos:pos + 2] != b"\xa5\x55" or pos + 8 > len(data):
        raise ValueError("Not a byte-aligned Model I SYSTEM cassette")
    name = data[pos + 2:pos + 8].decode("ascii")
    pos += 8
    blocks = []
    while pos < len(data):
        kind = data[pos]
        pos += 1
        if kind == 0x78:
            if pos + 2 > len(data):
                raise ValueError("Truncated cassette execution address")
            return name, blocks, int.from_bytes(data[pos:pos + 2], "little"), data[pos + 2:]
        if kind != 0x3c or pos + 3 > len(data):
            raise ValueError(f"Invalid cassette record at offset {pos - 1}")
        length = data[pos] or 256
        address = int.from_bytes(data[pos + 1:pos + 3], "little")
        pos += 3
        if pos + length + 1 > len(data):
            raise ValueError("Truncated cassette load record")
        payload = data[pos:pos + length]
        pos += length
        checksum = ((address & 255) + (address >> 8) + sum(payload)) & 255
        if checksum != data[pos]:
            raise ValueError(f"Bad cassette checksum for block at 0x{address:04x}")
        if address + length > 65536:
            raise ValueError("Cassette record wraps address space")
        pos += 1
        blocks.append((address, payload))
    raise ValueError("Cassette has no execution address")


def check_memory(blocks, entry, ram_kib=32):
    limit = 0x4000 + ram_kib * 1024
    for address, payload in blocks:
        if address < 0x3c00 or address + len(payload) > limit:
            raise ValueError(f"Load at 0x{address:04x}..0x{address + len(payload)-1:04x} exceeds video/RAM map")
    if not 0x4000 <= entry < limit:
        raise ValueError(f"Execution address 0x{entry:04x} exceeds RAM map")


def convert(data, name, ram_kib=32):
    blocks, entry = parse_cmd(data)
    check_memory(blocks, entry, ram_kib)
    output = encode_system(blocks, entry, name)
    _, decoded, decoded_entry, tail = parse_system(output)
    assert decoded == blocks and decoded_entry == entry and not tail
    return output


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--name", required=True, help="Cassette name, up to 6 characters")
    parser.add_argument("--ram-kib", type=int, choices=[16, 32, 48], default=32)
    args = parser.parse_args()
    try:
        output = convert(args.input.read_bytes(), args.name, args.ram_kib)
    except (ValueError, UnicodeError) as error:
        parser.error(str(error))
    args.output.write_bytes(output)
    print(f"{args.output}: {len(output)} bytes; SYSTEM name {args.name.upper()}")


if __name__ == "__main__":
    main()
