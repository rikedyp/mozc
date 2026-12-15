// SPIKE: APL IME settings dialog, native GTK 3 (C).
// Settings live in $XDG_CONFIG_HOME/aplime/settings.conf (GKeyFile, group [apl]).
#include <gtk/gtk.h>

static const char *const kLayouts[] = {"en-GB", "en-US"};
static const char *const kShiftKeys[] = {"shift_altgr", "shift_left_ctrl",
                                         "shift_right_ctrl", "shift_meta"};
static const char *const kShiftLabels[] = {
    "Right _Alt (AltGr)", "_Left Ctrl", "_Right Ctrl", "_Super (Windows key)"};
static const gboolean kShiftDefaults[] = {TRUE, FALSE, FALSE, FALSE};

typedef struct {
  char *path;
  GtkWidget *layout;
  GtkWidget *shift[4];
  GtkWidget *prefix;
} Ui;

static void Load(Ui *ui) {
  GKeyFile *kf = g_key_file_new();
  g_key_file_load_from_file(kf, ui->path, G_KEY_FILE_KEEP_COMMENTS, NULL);
  char *layout = g_key_file_get_string(kf, "apl", "layout", NULL);
  gtk_combo_box_set_active_id(GTK_COMBO_BOX(ui->layout),
                              layout ? layout : kLayouts[0]);
  if (gtk_combo_box_get_active(GTK_COMBO_BOX(ui->layout)) < 0)
    gtk_combo_box_set_active(GTK_COMBO_BOX(ui->layout), 0);
  g_free(layout);
  for (int i = 0; i < 4; ++i) {
    GError *err = NULL;
    gboolean v = g_key_file_get_boolean(kf, "apl", kShiftKeys[i], &err);
    if (err) {
      v = kShiftDefaults[i];
      g_error_free(err);
    }
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(ui->shift[i]), v);
  }
  char *prefix = g_key_file_get_string(kf, "apl", "prefix_key", NULL);
  gtk_entry_set_text(GTK_ENTRY(ui->prefix), prefix ? prefix : "");
  g_free(prefix);
  g_key_file_free(kf);
}

static void Save(Ui *ui) {
  GKeyFile *kf = g_key_file_new();
  g_key_file_load_from_file(kf, ui->path, G_KEY_FILE_KEEP_COMMENTS, NULL);
  g_key_file_set_string(kf, "apl", "layout",
                        gtk_combo_box_get_active_id(GTK_COMBO_BOX(ui->layout)));
  for (int i = 0; i < 4; ++i)
    g_key_file_set_boolean(
        kf, "apl", kShiftKeys[i],
        gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(ui->shift[i])));
  g_key_file_set_string(kf, "apl", "prefix_key",
                        gtk_entry_get_text(GTK_ENTRY(ui->prefix)));
  char *dir = g_path_get_dirname(ui->path);
  g_mkdir_with_parents(dir, 0700);
  g_free(dir);
  GError *err = NULL;
  if (!g_key_file_save_to_file(kf, ui->path, &err)) {
    g_printerr("%s\n", err->message);
    g_error_free(err);
  }
  g_key_file_free(kf);
}

int main(int argc, char **argv) {
  gtk_init(&argc, &argv);
  Ui ui;
  ui.path = g_build_filename(g_get_user_config_dir(), "aplime",
                             "settings.conf", NULL);

  GtkWidget *dialog = gtk_dialog_new_with_buttons(
      "APL Keyboard Preferences", NULL, 0, "_Cancel", GTK_RESPONSE_CANCEL,
      "_Apply", GTK_RESPONSE_APPLY, "_OK", GTK_RESPONSE_OK, NULL);
  gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_OK);
  GtkWidget *grid = gtk_grid_new();
  gtk_grid_set_row_spacing(GTK_GRID(grid), 6);
  gtk_grid_set_column_spacing(GTK_GRID(grid), 12);
  gtk_container_set_border_width(GTK_CONTAINER(grid), 12);
  gtk_container_add(
      GTK_CONTAINER(gtk_dialog_get_content_area(GTK_DIALOG(dialog))), grid);

  int row = 0;
  GtkWidget *label = gtk_label_new_with_mnemonic("Keyboard la_yout:");
  gtk_widget_set_halign(label, GTK_ALIGN_START);
  ui.layout = gtk_combo_box_text_new();
  for (gsize i = 0; i < G_N_ELEMENTS(kLayouts); ++i)
    gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(ui.layout), kLayouts[i],
                              kLayouts[i]);
  gtk_label_set_mnemonic_widget(GTK_LABEL(label), ui.layout);
  gtk_grid_attach(GTK_GRID(grid), label, 0, row, 1, 1);
  gtk_grid_attach(GTK_GRID(grid), ui.layout, 1, row++, 1, 1);

  label = gtk_label_new("APL shift keys:");
  gtk_widget_set_halign(label, GTK_ALIGN_START);
  gtk_grid_attach(GTK_GRID(grid), label, 0, row, 1, 1);
  for (int i = 0; i < 4; ++i) {
    ui.shift[i] = gtk_check_button_new_with_mnemonic(kShiftLabels[i]);
    gtk_grid_attach(GTK_GRID(grid), ui.shift[i], 1, row++, 1, 1);
  }

  label = gtk_label_new_with_mnemonic("_Prefix key:");
  gtk_widget_set_halign(label, GTK_ALIGN_START);
  ui.prefix = gtk_entry_new();
  gtk_entry_set_max_length(GTK_ENTRY(ui.prefix), 1);
  gtk_entry_set_width_chars(GTK_ENTRY(ui.prefix), 3);
  gtk_entry_set_activates_default(GTK_ENTRY(ui.prefix), TRUE);
  gtk_label_set_mnemonic_widget(GTK_LABEL(label), ui.prefix);
  gtk_grid_attach(GTK_GRID(grid), label, 0, row, 1, 1);
  gtk_grid_attach(GTK_GRID(grid), ui.prefix, 1, row++, 1, 1);

  Load(&ui);
  gtk_widget_show_all(dialog);
  for (;;) {
    int response = gtk_dialog_run(GTK_DIALOG(dialog));
    if (response == GTK_RESPONSE_OK || response == GTK_RESPONSE_APPLY)
      Save(&ui);
    if (response != GTK_RESPONSE_APPLY) break;
  }
  gtk_widget_destroy(dialog);
  g_free(ui.path);
  return 0;
}
