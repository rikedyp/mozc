// SPIKE: APL IME settings dialog, libui-ng (C; wraps Win32 / Cocoa / GTK 3).
// Settings live in $XDG_CONFIG_HOME/aplime/settings.conf (INI, group [apl]).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include <ui.h>

static const char *const kLayouts[] = {"en-GB", "en-US"};
static const char *const kShiftKeys[] = {"shift_altgr", "shift_left_ctrl",
                                         "shift_right_ctrl", "shift_meta"};
static const char *const kShiftLabels[] = {"Right Alt (AltGr)", "Left Ctrl",
                                           "Right Ctrl", "Super (Windows key)"};
static int shift_value[] = {1, 0, 0, 0};
static int layout_value = 0;
static char prefix_value[16] = "";

static uiCombobox *layout;
static uiCheckbox *shift[4];
static uiEntry *prefix;
static char parent[3900], dir[4000], path[4096];

static void Load(void) {
  const char *xdg = getenv("XDG_CONFIG_HOME");
  if (xdg && *xdg)
    snprintf(parent, sizeof parent, "%s", xdg);
  else
    snprintf(parent, sizeof parent, "%s/.config", getenv("HOME"));
  snprintf(dir, sizeof dir, "%s/aplime", parent);
  snprintf(path, sizeof path, "%s/settings.conf", dir);
  FILE *f = fopen(path, "r");
  if (!f) return;
  char line[256];
  while (fgets(line, sizeof line, f)) {
    line[strcspn(line, "\r\n")] = 0;
    char *eq = strchr(line, '=');
    if (!eq) continue;
    *eq++ = 0;
    if (!strcmp(line, "layout")) {
      for (int i = 0; i < 2; ++i)
        if (!strcmp(eq, kLayouts[i])) layout_value = i;
    } else if (!strcmp(line, "prefix_key")) {
      snprintf(prefix_value, sizeof prefix_value, "%s", eq);
    } else {
      for (int i = 0; i < 4; ++i)
        if (!strcmp(line, kShiftKeys[i])) shift_value[i] = !strcmp(eq, "true");
    }
  }
  fclose(f);
}

// NOTE: unlike the GKeyFile/wxFileConfig variants this drops unknown keys.
static void Save(uiButton *b, void *data) {
  char tmp[4200];
  mkdir(parent, 0700);
  mkdir(dir, 0700);
  snprintf(tmp, sizeof tmp, "%s.tmp", path);
  FILE *f = fopen(tmp, "w");
  if (!f) return;
  char *text = uiEntryText(prefix);
  fprintf(f, "[apl]\nlayout=%s\n", kLayouts[uiComboboxSelected(layout)]);
  for (int i = 0; i < 4; ++i)
    fprintf(f, "%s=%s\n", kShiftKeys[i],
            uiCheckboxChecked(shift[i]) ? "true" : "false");
  fprintf(f, "prefix_key=%s\n", text);
  uiFreeText(text);
  fclose(f);
  rename(tmp, path);
}
static void Cancel(uiButton *b, void *data) { uiQuit(); }
static void Ok(uiButton *b, void *data) { Save(b, data); uiQuit(); }
static int OnClosing(uiWindow *w, void *data) { uiQuit(); return 1; }

int main(void) {
  uiInitOptions options = {0};
  const char *err = uiInit(&options);
  if (err) {
    fprintf(stderr, "uiInit: %s\n", err);
    return 1;
  }
  Load();
  uiWindow *win = uiNewWindow("APL Keyboard Preferences", 360, 240, 0);
  uiWindowSetMargined(win, 1);
  uiWindowOnClosing(win, OnClosing, NULL);
  uiBox *top = uiNewVerticalBox();
  uiBoxSetPadded(top, 1);
  uiWindowSetChild(win, uiControl(top));
  uiForm *form = uiNewForm();
  uiFormSetPadded(form, 1);
  uiBoxAppend(top, uiControl(form), 1);

  layout = uiNewCombobox();
  for (int i = 0; i < 2; ++i) uiComboboxAppend(layout, kLayouts[i]);
  uiComboboxSetSelected(layout, layout_value);
  uiFormAppend(form, "Keyboard layout:", uiControl(layout), 0);
  for (int i = 0; i < 4; ++i) {
    shift[i] = uiNewCheckbox(kShiftLabels[i]);
    uiCheckboxSetChecked(shift[i], shift_value[i]);
    uiFormAppend(form, i ? "" : "APL shift keys:", uiControl(shift[i]), 0);
  }
  prefix = uiNewEntry();
  uiEntrySetText(prefix, prefix_value);
  uiFormAppend(form, "Prefix key:", uiControl(prefix), 0);

  uiBox *buttons = uiNewHorizontalBox();
  uiBoxSetPadded(buttons, 1);
  uiBoxAppend(top, uiControl(buttons), 0);
  uiButton *cancel = uiNewButton("Cancel");
  uiButton *apply = uiNewButton("Apply");
  uiButton *ok = uiNewButton("OK");
  uiButtonOnClicked(cancel, Cancel, NULL);
  uiButtonOnClicked(apply, Save, NULL);
  uiButtonOnClicked(ok, Ok, NULL);
  uiBoxAppend(buttons, uiControl(cancel), 1);
  uiBoxAppend(buttons, uiControl(apply), 1);
  uiBoxAppend(buttons, uiControl(ok), 1);

  uiControlShow(uiControl(win));
  uiMain();
  uiControlDestroy(uiControl(win));  // libui aborts on exit otherwise
  uiUninit();
  return 0;
}
