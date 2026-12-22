#!/usr/bin/python3
# Copyright 2026, Dyalog Ltd.
# SPDX-License-Identifier: BSD-3-Clause

"""Set the APL IME layout and APL shift keys from a test, without the dialog.

Changes the given settings in ~/.config/aplime/settings.json and keeps the
others. The engine reads the file again at its next focus change.

  aplime_config.py --layout en-US
  aplime_config.py --altgr on --left-ctrl off --right-ctrl on --meta off
  aplime_config.py --show
"""
import argparse
import json
import os

PROFILE = os.path.join(
    os.environ.get("XDG_CONFIG_HOME") or os.path.expanduser("~/.config"), "aplime")
SETTINGS = os.path.join(PROFILE, "settings.json")
# This script's name of each setting, and its key in the file.
KEYS = {"layout": "layout", "altgr": "shift_right_alt",
        "left_ctrl": "shift_left_ctrl", "right_ctrl": "shift_right_ctrl",
        "meta": "shift_meta"}
# The APL core's defaults (apl/settings.h) for keys the file does not have.
DEFAULTS = {"layout": "en-GB", "altgr": False, "left_ctrl": False,
            "right_ctrl": True, "meta": False}


def main():
    p = argparse.ArgumentParser(description=__doc__,
                                formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--layout", choices=["en-GB", "en-US", ""],
                   help='"" turns APL input off')
    for name in ("altgr", "left-ctrl", "right-ctrl", "meta"):
        p.add_argument("--" + name, choices=["on", "off"])
    p.add_argument("--show", action="store_true")
    args = p.parse_args()

    settings = {}
    if os.path.exists(SETTINGS):
        with open(SETTINGS, encoding="utf-8") as f:
            settings = json.load(f)

    changes = {}
    if args.layout is not None:
        changes[KEYS["layout"]] = args.layout
    for name in ("altgr", "left_ctrl", "right_ctrl", "meta"):
        v = getattr(args, name)
        if v:
            changes[KEYS[name]] = v == "on"

    if changes:
        settings.update(changes)
        os.makedirs(PROFILE, exist_ok=True)
        with open(SETTINGS + ".tmp", "w", encoding="utf-8") as f:
            json.dump(settings, f, ensure_ascii=False, indent=2)
        os.replace(SETTINGS + ".tmp", SETTINGS)
    elif not args.show:
        p.print_help()
        return
    for name, default in DEFAULTS.items():
        v = settings.get(KEYS[name], default)
        print("%-10s %s" % (name, v if name == "layout" else ("on" if v else "off")))


if __name__ == "__main__":
    main()
