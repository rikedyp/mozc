#!/usr/bin/python3
# Copyright 2026, Dyalog Ltd.
# SPDX-License-Identifier: BSD-3-Clause

"""Set the APL IME layout and APL shift keys from a test, without the dialog.

Appends an apl_config record to ~/.config/aplime/config1.db (a serialized
mozc.config.Config). Protobuf merges repeated records field by field, so the
last value of each field wins. The engine reads the file again at its next
focus change.

  aplime_config.py --layout en-US
  aplime_config.py --altgr on --left-ctrl off --right-ctrl on --meta off
  aplime_config.py --show
"""
import argparse
import os
import sys

PROFILE = os.path.join(
    os.environ.get("XDG_CONFIG_HOME") or os.path.expanduser("~/.config"), "aplime")
DB = os.path.join(PROFILE, "config1.db")
APL_CONFIG_FIELD = 2000
FIELDS = {"layout": 1, "altgr": 2, "left_ctrl": 3, "right_ctrl": 4, "meta": 5}
# The APL core's defaults (apl/settings.h) for fields the file does not set.
DEFAULTS = {"layout": "en-GB", "altgr": False, "left_ctrl": False,
            "right_ctrl": True, "meta": False}


def varint(n):
    out = bytearray()
    while True:
        b = n & 0x7F
        n >>= 7
        out.append(b | (0x80 if n else 0))
        if not n:
            return bytes(out)


def read_varint(buf, i):
    n = shift = 0
    while True:
        b = buf[i]
        i += 1
        n |= (b & 0x7F) << shift
        shift += 7
        if not b & 0x80:
            return n, i


def fields(buf):
    i = 0
    while i < len(buf):
        key, i = read_varint(buf, i)
        num, wire = key >> 3, key & 7
        if wire == 0:
            val, i = read_varint(buf, i)
        elif wire == 2:
            n, i = read_varint(buf, i)
            val, i = buf[i:i + n], i + n
        elif wire == 1:
            val, i = buf[i:i + 8], i + 8
        elif wire == 5:
            val, i = buf[i:i + 4], i + 4
        else:
            raise ValueError("unsupported wire type %d" % wire)
        yield num, wire, val


def current(buf):
    cfg = dict(DEFAULTS)
    names = {v: k for k, v in FIELDS.items()}
    for num, wire, val in fields(buf):
        if num != APL_CONFIG_FIELD or wire != 2:
            continue
        for n2, w2, v2 in fields(val):
            name = names.get(n2)
            if name == "layout":
                cfg[name] = v2.decode()
            elif name:
                cfg[name] = bool(v2)
    return cfg


def main():
    p = argparse.ArgumentParser(description=__doc__,
                                formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--layout", choices=["en-GB", "en-US", ""],
                   help='"" turns APL input off')
    for name in ("altgr", "left-ctrl", "right-ctrl", "meta"):
        p.add_argument("--" + name, choices=["on", "off"])
    p.add_argument("--show", action="store_true")
    args = p.parse_args()

    buf = open(DB, "rb").read() if os.path.exists(DB) else b""
    os.makedirs(PROFILE, exist_ok=True)

    record = b""
    if args.layout is not None:
        v = args.layout.encode()
        record += varint(FIELDS["layout"] << 3 | 2) + varint(len(v)) + v
    for name in ("altgr", "left_ctrl", "right_ctrl", "meta"):
        v = getattr(args, name)
        if v:
            record += varint(FIELDS[name] << 3) + varint(1 if v == "on" else 0)

    if record:
        with open(DB, "ab") as f:
            f.write(varint(APL_CONFIG_FIELD << 3 | 2) + varint(len(record)) + record)
        buf = open(DB, "rb").read()
    elif not args.show:
        p.print_help()
        return
    for k, v in current(buf).items():
        print("%-10s %s" % (k, v if k == "layout" else ("on" if v else "off")))


if __name__ == "__main__":
    main()
