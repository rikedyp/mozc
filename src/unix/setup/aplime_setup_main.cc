// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

// The APL IME settings dialog for Linux (GTK 3). IBus opens it from the
// input method's Preferences entry (the <setup> of the engine).
//
// It reads and writes the settings only through the APL core's loader and
// saver. The IBus engine notices the change at its next focus change.
//
// The engine runs it with --report-error when it finds something wrong in the
// settings file. It then exits at once if the file is fine by now, e.g. because
// an editor was still writing it.

#include <gtk/gtk.h>

#include <cstddef>
#include <filesystem>
#include <iterator>
#include <string>
#include <string_view>

#include "apl/layout.h"
#include "apl/settings.h"
#include "apl/settings_path.h"

namespace mozc {
namespace apl {
namespace {

struct ShiftKey {
  const char* label;
  bool Settings::*field;
};
constexpr ShiftKey kShiftKeys[] = {
    // Mnemonics must not clash with each other or with the buttons
    // (_Cancel, _Apply, _OK), the key positions (_key) or the prefix (_Prefix).
    {"_Right Ctrl", &Settings::shift_right_ctrl},
    {"Right Al_t (AltGr)", &Settings::shift_right_alt},
    {"_Left Ctrl", &Settings::shift_left_ctrl},
    {"_Super (Windows key)", &Settings::shift_meta},
    {"Left Alt (Alt+letter _menu shortcuts then type glyphs instead)",
     &Settings::shift_left_alt},
};
constexpr size_t kNumShiftKeys = std::size(kShiftKeys);

struct Dialog {
  GtkWidget* window = nullptr;
  GtkWidget* layout = nullptr;
  GtkWidget* shift[kNumShiftKeys] = {};
  GtkWidget* prefix = nullptr;
  GtkWidget* warning = nullptr;
  Settings loaded;  // What the file held, so that Save keeps the rest.
};

void ShowSettings(const Settings& settings, Dialog* dialog) {
  GtkComboBoxText* combo = GTK_COMBO_BOX_TEXT(dialog->layout);
  for (const std::string_view locale : Layout::Locales()) {
    const std::string id(locale);
    const std::string name(Layout::DisplayName(locale));
    gtk_combo_box_text_append(combo, id.c_str(), name.c_str());
  }
  // A layout the file names but the core does not have, e.g. "" (off).
  if (Layout::Get(settings.layout) == nullptr) {
    const std::string label =
        settings.layout.empty() ? std::string("Off")
                                : settings.layout + " (unknown)";
    gtk_combo_box_text_append(combo, settings.layout.c_str(), label.c_str());
  }
  gtk_combo_box_set_active_id(GTK_COMBO_BOX(combo), settings.layout.c_str());

  for (size_t i = 0; i < kNumShiftKeys; ++i) {
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(dialog->shift[i]),
                                 settings.*kShiftKeys[i].field);
  }
  gtk_entry_set_text(GTK_ENTRY(dialog->prefix), settings.prefix_key.c_str());
}

Settings ReadDialog(const Dialog& dialog) {
  Settings settings = dialog.loaded;
  const char* layout =
      gtk_combo_box_get_active_id(GTK_COMBO_BOX(dialog.layout));
  settings.layout = layout != nullptr ? layout : "";
  for (size_t i = 0; i < kNumShiftKeys; ++i) {
    settings.*kShiftKeys[i].field =
        gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(dialog.shift[i]));
  }
  settings.prefix_key = gtk_entry_get_text(GTK_ENTRY(dialog.prefix));
  return settings;
}

void UpdateWarning(GtkWidget*, gpointer data) {
  Dialog* dialog = static_cast<Dialog*>(data);
  const Settings settings = ReadDialog(*dialog);
  // The keys in kShiftKeys, which leaves out Windows-only ones.
  const bool any = settings.shift_right_alt || settings.shift_left_alt ||
                   settings.shift_left_ctrl || settings.shift_right_ctrl ||
                   settings.shift_meta;
  gtk_label_set_text(GTK_LABEL(dialog->warning),
                     any ? "" : "No APL shift key is chosen: glyphs cannot be "
                                "typed by chord.");
}

GtkWidget* LeftLabel(const char* mnemonic, GtkWidget* target) {
  GtkWidget* label = gtk_label_new_with_mnemonic(mnemonic);
  gtk_widget_set_halign(label, GTK_ALIGN_START);
  if (target != nullptr) {
    gtk_label_set_mnemonic_widget(GTK_LABEL(label), target);
  }
  return label;
}

void ShowError(GtkWidget* parent, const std::string& message) {
  GtkWidget* error = gtk_message_dialog_new(
      GTK_WINDOW(parent), GTK_DIALOG_MODAL, GTK_MESSAGE_ERROR,
      GTK_BUTTONS_CLOSE, "%s", message.c_str());
  gtk_dialog_run(GTK_DIALOG(error));
  gtk_widget_destroy(error);
}

int Run(bool report_error) {
  const std::filesystem::path path = DefaultSettingsPath();
  const LoadedSettings loaded = LoadSettings(path);
  if (report_error && loaded.error.empty()) {
    return 0;
  }
  Dialog dialog;
  dialog.loaded = loaded.settings;

  dialog.window = gtk_dialog_new_with_buttons(
      "APL Keyboard Preferences", nullptr, GTK_DIALOG_MODAL, "_Cancel",
      GTK_RESPONSE_CANCEL, "_Apply", GTK_RESPONSE_APPLY, "_OK", GTK_RESPONSE_OK,
      nullptr);
  gtk_dialog_set_default_response(GTK_DIALOG(dialog.window), GTK_RESPONSE_OK);
  gtk_window_set_resizable(GTK_WINDOW(dialog.window), FALSE);

  GtkWidget* grid = gtk_grid_new();
  gtk_grid_set_row_spacing(GTK_GRID(grid), 6);
  gtk_grid_set_column_spacing(GTK_GRID(grid), 12);
  gtk_container_set_border_width(GTK_CONTAINER(grid), 12);
  gtk_container_add(
      GTK_CONTAINER(gtk_dialog_get_content_area(GTK_DIALOG(dialog.window))),
      grid);

  int row = 0;
  dialog.layout = gtk_combo_box_text_new();
  {
    // kLayoutLabel with a mnemonic, and the core's help text as both
    // widgets' tooltip.
    const std::string help(kLayoutHelp);
    GtkWidget* label = LeftLabel("APL _key positions:", dialog.layout);
    gtk_widget_set_tooltip_text(label, help.c_str());
    gtk_widget_set_tooltip_text(dialog.layout, help.c_str());
    gtk_grid_attach(GTK_GRID(grid), label, 0, row, 1, 1);
  }
  gtk_grid_attach(GTK_GRID(grid), dialog.layout, 1, row++, 1, 1);

  gtk_grid_attach(GTK_GRID(grid), LeftLabel("APL shift keys:", nullptr), 0,
                  row, 1, 1);
  for (size_t i = 0; i < kNumShiftKeys; ++i) {
    dialog.shift[i] = gtk_check_button_new_with_mnemonic(kShiftKeys[i].label);
    g_signal_connect(dialog.shift[i], "toggled", G_CALLBACK(UpdateWarning),
                     &dialog);
    gtk_grid_attach(GTK_GRID(grid), dialog.shift[i], 1, row++, 1, 1);
  }

  dialog.prefix = gtk_entry_new();
  gtk_entry_set_max_length(GTK_ENTRY(dialog.prefix), 1);
  gtk_entry_set_width_chars(GTK_ENTRY(dialog.prefix), 3);
  gtk_entry_set_activates_default(GTK_ENTRY(dialog.prefix), TRUE);
  gtk_widget_set_halign(dialog.prefix, GTK_ALIGN_START);
  gtk_grid_attach(GTK_GRID(grid), LeftLabel("_Prefix key:", dialog.prefix), 0,
                  row, 1, 1);
  gtk_grid_attach(GTK_GRID(grid), dialog.prefix, 1, row++, 1, 1);

  dialog.warning = gtk_label_new("");
  gtk_label_set_line_wrap(GTK_LABEL(dialog.warning), TRUE);
  gtk_widget_set_halign(dialog.warning, GTK_ALIGN_START);
  gtk_grid_attach(GTK_GRID(grid), dialog.warning, 0, row++, 2, 1);

  ShowSettings(dialog.loaded, &dialog);
  UpdateWarning(nullptr, &dialog);
  gtk_widget_show_all(dialog.window);
  if (!loaded.error.empty()) {
    ShowError(dialog.window,
              "Some APL IME settings could not be read, so their defaults are "
              "used. Saving replaces them.\n\n" +
                  loaded.error);
  }

  for (;;) {
    const int response = gtk_dialog_run(GTK_DIALOG(dialog.window));
    if (response == GTK_RESPONSE_OK || response == GTK_RESPONSE_APPLY) {
      const Settings settings = ReadDialog(dialog);
      if (const auto saved = SaveSettings(path, settings); !saved.has_value()) {
        ShowError(dialog.window,
                  "The settings were not saved.\n\n" + saved.error());
        continue;
      }
      dialog.loaded = settings;
    }
    if (response != GTK_RESPONSE_APPLY) {
      break;
    }
  }
  gtk_widget_destroy(dialog.window);
  return 0;
}

}  // namespace
}  // namespace apl
}  // namespace mozc

int main(int argc, char** argv) {
  gtk_init(&argc, &argv);
  bool report_error = false;
  for (int i = 1; i < argc; ++i) {
    if (std::string_view(argv[i]) == "--report-error") {
      report_error = true;
    }
  }
  return mozc::apl::Run(report_error);
}
