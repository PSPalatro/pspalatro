#!/usr/bin/env python3
"""sfo_set_inplace.py — change PARAM.SFO values without changing its shape (#2673).

WHY THIS EXISTS

    The console refuses a PBP whose `PARAM.SFO` key order differs from what `mksfoex` writes
    with no `-s` overrides (#2670: accepted order is `MEMSIZE, BOOTABLE, CATEGORY, DISC_ID,
    DISC_VERSION, PARENTAL_LEVEL, PSP_SYSTEM_VER, REGION, TITLE`). `-s DISC_ID=...` is the
    convenient way to set the field and it is exactly what reorders the key table, so the
    build cannot use it.

    So the build generates the default file and patches the values here. Every byte of the
    index table, the key table, the offsets and the padding stays where `mksfoex` put it; only
    the value bytes change.

    A field that is absent or too small is a hard failure, not a silent skip: inventing a key
    would reintroduce the reordering, and truncating a value would ship a wrong disc id.

USAGE

    sfo_set_inplace.py PARAM.SFO KEY=VALUE [KEY=VALUE ...]
"""

import struct
import sys

MAGIC = b"\x00PSF"
HEADER = struct.Struct("<4sIIII")  # magic, version, key_offset, data_offset, count


def load(path):
    try:
        data = bytearray(open(path, "rb").read())
    except OSError as exc:
        sys.exit(f"{path}: cannot read ({exc})")
    if len(data) < 20 or bytes(data[:4]) != MAGIC:
        sys.exit(f"{path}: not a PARAM.SFO (magic {bytes(data[:4])!r})")
    _, _, key_off, data_off, count = HEADER.unpack(bytes(data[:20]))
    fields = {}
    for i in range(count):
        key_ref, fmt, dlen, dmax, doff = struct.unpack("<HHIII", bytes(data[20 + i * 16:36 + i * 16]))
        name = bytes(data[key_off + key_ref:]).split(b"\0", 1)[0].decode("ascii", "replace")
        fields[name] = (fmt, dlen, data_off + doff)
    return data, fields


def set_value(path, key, value):
    data, fields = load(path)
    if key not in fields:
        sys.exit(f"{path}: no {key} field — refusing to add one, because adding one reorders the "
                 f"key table and the console refuses the result (#2670)")
    _, dlen, abs_off = fields[key]
    raw = value.encode("utf-8")
    if len(raw) > dlen:
        sys.exit(f"{path}: {key}={value} needs {len(raw)} bytes, the field's slot is {dlen}")
    data[abs_off:abs_off + dlen] = raw + b"\0" * (dlen - len(raw))
    with open(path, "wb") as fh:
        fh.write(bytes(data))
    print(f"  [sfo] {key} = {value} ({dlen}-byte slot, layout unchanged)")


def main(argv):
    if len(argv) < 3:
        print(__doc__.strip().splitlines()[-1], file=sys.stderr)
        return 2
    path = argv[1]
    for pair in argv[2:]:
        key, sep, value = pair.partition("=")
        if not sep or not key:
            print(f"expected KEY=VALUE, got {pair!r}", file=sys.stderr)
            return 2
        set_value(path, key, value)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
