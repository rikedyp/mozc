#!/usr/bin/python3
# Copyright 2026, Dyalog Ltd.
# SPDX-License-Identifier: BSD-3-Clause

"""APL IME end-to-end key test: sends key events through a real ibus-daemon
to the engine and checks what it commits. Run by in_container.sh."""
import subprocess, sys, time
import gi
gi.require_version("IBus", "1.0")
from gi.repository import GLib, IBus

MOD5, SHIFT, CTRL, MOD4, SUPER, REL = 0x80, 1, 4, 0x40, 1 << 26, 1 << 30
META = MOD4 | SUPER
K = dict(ralt=(0xfe03, 100), lctrl=(0xffe3, 29), rctrl=(0xffe4, 97),
         lsuper=(0xffeb, 125), e=(0x65, 18), E=(0x45, 18), a=(0x61, 30),
         b=(0x62, 48), r=(0x72, 19), c=(0x63, 46), tab=(0xff09, 15),
         bksl=(0x5c, 43), space=(0x20, 57), l102=(0x5c, 86))

IBus.init()
bus = IBus.Bus()
ic = bus.create_input_context("e2e")
ic.set_capabilities(IBus.Capabilite.PREEDIT_TEXT | IBus.Capabilite.FOCUS |
                   IBus.Capabilite.PROPERTY)
commits = []
ic.connect("commit-text", lambda _ic, text: commits.append(text.get_text()))
# The engine's properties (the input source menu's items), as registered.
properties = []
def on_properties(_ic, props):
    del properties[:]
    i = 0
    while props.get(i) is not None:
        prop = props.get(i)
        properties.append((prop.get_key(), prop.get_label().get_text()))
        i += 1
ic.connect("register-properties", on_properties)
ctx = GLib.MainContext.default()

def pump(sec=0.25):
    end = time.time() + sec
    while time.time() < end:
        while ctx.pending():
            ctx.iteration(False)
        time.sleep(0.01)

def key(name, state=0):
    kv, kc = K[name]
    del commits[:]
    handled = ic.process_key_event(kv, kc, state)
    pump()
    return handled, "".join(commits)

fails = 0
cases = 0
def check(desc, name, state, want_handled, want_text):
    global fails, cases
    cases += 1
    handled, text = key(name, state)
    ok = handled == want_handled and text == want_text
    fails += not ok
    print("%s %-44s handled=%-5s commit=%r%s" % (
        "ok  " if ok else "FAIL", desc, handled, text,
        "" if ok else "   (wanted handled=%s commit=%r)" % (want_handled, want_text)))

def check_value(desc, got, want):
    global fails, cases
    cases += 1
    ok = got == want
    fails += not ok
    print("%s %-44s %r%s" % ("ok  " if ok else "FAIL", desc, got,
                             "" if ok else "   (wanted %r)" % (want,)))

def check_engine(name, **want):
    descs = bus.get_engines_by_names([name])
    if not descs:
        check_value("engine %s registered" % name, None, name)
        return
    for field, value in want.items():
        check_value("%s %s" % (name, field),
                    getattr(descs[0], "get_" + field)(), value)

def use_engine(name):
    bus.set_global_engine(name)
    pump(1); focus(); pump(0.5)
    check_value("global engine", bus.get_global_engine().get_name(), name)

def hold(name, state=0):
    key(name, state)
def release(name, state):
    key(name, state | REL)

def focus():
    ic.focus_out(); pump(0.3); ic.focus_in(); pump(0.3)


def configure(*args):
    out = subprocess.run([sys.executable, "/e2e/aplime_config.py", *args],
                         capture_output=True, text=True, check=True).stdout
    print("--- aplime_config.py %s: %s" % (" ".join(args),
                                           out.strip().replace("\n", " | ")))
    pump(0.5); focus(); pump(0.5)

ic.focus_in()
bus.set_global_engine("apl-ime")
pump(3)
print("engine:", bus.get_global_engine().get_name())
focus(); pump(1)

print("--- defaults: en-GB, Right Ctrl only")
check("plain a", "a", 0, False, "")
hold("rctrl")
check("Right Ctrl+r", "r", CTRL, True, "⍴")
check("Right Ctrl+Shift+e", "E", CTRL | SHIFT, True, "⍷")
release("rctrl", CTRL)
hold("ralt")
check("AltGr+e (Right Alt off by default)", "e", MOD5, False, "")
release("ralt", MOD5)
hold("lctrl")
check("Left Ctrl+c", "c", CTRL, False, "")
release("lctrl", CTRL)
hold("lsuper")
check("Super+r (not enabled)", "r", META, False, "")
release("lsuper", META)

print("--- engines: apl-ime follows the current layout; one per layout")
check_engine("apl-ime", longname="APL IME", language="en", layout="default",
             layout_variant="", symbol="⍺")
check_engine("apl-ime:ca", longname="Canada, APL", language="fr",
             layout="ca", layout_variant="", symbol="frᴬᴾᴸ")
check_engine("apl-ime:ca:multix", longname="Canadian, CSA, APL",
             language="fr", layout="ca", layout_variant="multix",
             symbol="frᴬᴾᴸ")
check_engine("apl-ime:us", longname="US, APL", language="en", layout="us",
             symbol="enᴬᴾᴸ")
# Registered, not activated: activating it would start the settings dialog.
check_value("input source menu", properties,
            [("AplPreferences", "Preferences…")])
use_engine("apl-ime:ca")
check_value("input source menu on apl-ime:ca", properties,
            [("AplPreferences", "Preferences…")])
hold("rctrl")
check("Right Ctrl+r on apl-ime:ca", "r", CTRL, True, "⍴")
release("rctrl", CTRL)
check("plain a on apl-ime:ca", "a", 0, False, "")
use_engine("apl-ime")

configure("--altgr", "on")
hold("ralt")
check("AltGr+e", "e", MOD5, True, "∊")
check("AltGr+Shift+e", "E", MOD5 | SHIFT, True, "⍷")
check("AltGr+b", "b", MOD5, True, "⊥")
check("AltGr+r, layout gives non-ASCII keysym", "r", MOD5, True, "⍴")
check("AltGr+Tab", "tab", MOD5, False, "")
check("AltGr+key left of Z (en-GB)", "l102", MOD5, True, "⊢")
check("AltGr+Backslash (en-GB: none)", "bksl", MOD5, False, "")
release("ralt", MOD5)
check("plain a after release", "a", 0, False, "")
check("a with stale Mod5 but no Right Alt", "a", MOD5, False, "")

configure("--layout", "en-US", "--meta", "on")
hold("ralt")
check("AltGr+Backslash (en-US)", "bksl", MOD5, True, "⊢")
check("AltGr+key left of Z (en-US: none)", "l102", MOD5, False, "")
release("ralt", MOD5)
hold("rctrl")
check("Right Ctrl+r", "r", CTRL, True, "⍴")
check("Right Ctrl+Tab", "tab", CTRL, False, "")
release("rctrl", CTRL)
hold("lsuper")
check("Super+r", "r", META, True, "⍴")
check("Super+Space", "space", META, False, "")
release("lsuper", META)
hold("lctrl")
check("Left Ctrl+c (still a shortcut)", "c", CTRL, False, "")
release("lctrl", CTRL)

configure("--right-ctrl", "off")
hold("rctrl")
check("Right Ctrl+r (now off)", "r", CTRL, False, "")
release("rctrl", CTRL)
hold("ralt")
check("AltGr+e (still on)", "e", MOD5, True, "∊")
release("ralt", MOD5)

configure("--layout", "")
hold("ralt")
check("AltGr+e with no layout", "e", MOD5, False, "")
release("ralt", MOD5)

print("CASES: %d FAILURES: %d" % (cases, fails))
sys.exit(1 if fails else 0)
