#!/usr/bin/python3
# SPIKE: APL IME settings dialog, GTK 3 via PyGObject.
# Settings live in $XDG_CONFIG_HOME/aplime/settings.conf (GKeyFile, group [apl]).
import os

import gi
gi.require_version("Gtk", "3.0")
from gi.repository import GLib, Gtk

PATH = os.path.join(GLib.get_user_config_dir(), "aplime", "settings.conf")
LAYOUTS = ["en-GB", "en-US"]
SHIFTS = [("shift_altgr", "Right _Alt (AltGr)", True),
          ("shift_left_ctrl", "_Left Ctrl", False),
          ("shift_right_ctrl", "_Right Ctrl", False),
          ("shift_meta", "_Super (Windows key)", False)]


def read_keyfile():
    kf = GLib.KeyFile()
    try:
        kf.load_from_file(PATH, GLib.KeyFileFlags.KEEP_COMMENTS)
    except GLib.Error:
        pass
    return kf


def get(kf, getter, key, default):
    try:
        return getter("apl", key)
    except GLib.Error:
        return default


class Dialog(Gtk.Dialog):
    def __init__(self):
        super().__init__(title="APL Keyboard Preferences")
        self.add_button("_Cancel", Gtk.ResponseType.CANCEL)
        self.add_button("_Apply", Gtk.ResponseType.APPLY)
        self.add_button("_OK", Gtk.ResponseType.OK)
        self.set_default_response(Gtk.ResponseType.OK)
        grid = Gtk.Grid(row_spacing=6, column_spacing=12, border_width=12)
        self.get_content_area().add(grid)

        kf = read_keyfile()
        self.layout = Gtk.ComboBoxText()
        for name in LAYOUTS:
            self.layout.append(name, name)
        if not self.layout.set_active_id(get(kf, kf.get_string, "layout", LAYOUTS[0])):
            self.layout.set_active(0)
        label = Gtk.Label.new_with_mnemonic("Keyboard la_yout:")
        label.set_halign(Gtk.Align.START)
        label.set_mnemonic_widget(self.layout)
        grid.attach(label, 0, 0, 1, 1)
        grid.attach(self.layout, 1, 0, 1, 1)

        label = Gtk.Label(label="APL shift keys:", halign=Gtk.Align.START)
        grid.attach(label, 0, 1, 1, 1)
        self.shifts = {}
        for row, (key, text, default) in enumerate(SHIFTS, start=1):
            check = Gtk.CheckButton.new_with_mnemonic(text)
            check.set_active(get(kf, kf.get_boolean, key, default))
            grid.attach(check, 1, row, 1, 1)
            self.shifts[key] = check

        self.prefix = Gtk.Entry(max_length=1, width_chars=3, activates_default=True)
        self.prefix.set_text(get(kf, kf.get_string, "prefix_key", ""))
        label = Gtk.Label.new_with_mnemonic("_Prefix key:")
        label.set_halign(Gtk.Align.START)
        label.set_mnemonic_widget(self.prefix)
        grid.attach(label, 0, 5, 1, 1)
        grid.attach(self.prefix, 1, 5, 1, 1)
        self.show_all()

    def save(self):
        kf = read_keyfile()
        kf.set_string("apl", "layout", self.layout.get_active_id())
        for key, check in self.shifts.items():
            kf.set_boolean("apl", key, check.get_active())
        kf.set_string("apl", "prefix_key", self.prefix.get_text())
        os.makedirs(os.path.dirname(PATH), mode=0o700, exist_ok=True)
        kf.save_to_file(PATH)


def main():
    dialog = Dialog()
    while True:
        response = dialog.run()
        if response in (Gtk.ResponseType.OK, Gtk.ResponseType.APPLY):
            dialog.save()
        if response != Gtk.ResponseType.APPLY:
            break


if __name__ == "__main__":
    main()
