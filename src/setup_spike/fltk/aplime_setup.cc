// SPIKE: APL IME settings dialog, FLTK 1.3/1.4.
// Settings live in $XDG_CONFIG_HOME/aplime/settings.conf (INI, group [apl]).
#include <FL/Fl.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Check_Button.H>
#include <FL/Fl_Choice.H>
#include <FL/Fl_Input.H>
#include <FL/Fl_Return_Button.H>
#include <FL/Fl_Window.H>
#include <FL/filename.H>

#include <cstdlib>
#include <fstream>
#include <map>
#include <string>

namespace {
const char *const kLayouts[] = {"en-GB", "en-US"};
const char *const kShiftKeys[] = {"shift_altgr", "shift_left_ctrl",
                                  "shift_right_ctrl", "shift_meta"};
const char *const kShiftLabels[] = {"Right &Alt (AltGr)", "&Left Ctrl",
                                    "&Right Ctrl", "&Super (Windows key)"};
const char *const kShiftDefaults[] = {"true", "false", "false", "false"};

Fl_Choice *layout;
Fl_Check_Button *shift[4];
Fl_Input *prefix;

std::string Dir() {
  const char *xdg = std::getenv("XDG_CONFIG_HOME");
  const char *home = std::getenv("HOME");
  return (xdg && *xdg ? std::string(xdg)
                      : std::string(home ? home : ".") + "/.config") +
         "/aplime";
}

std::map<std::string, std::string> Read() {
  std::map<std::string, std::string> kv;
  std::ifstream in(Dir() + "/settings.conf");
  for (std::string line; std::getline(in, line);) {
    const size_t eq = line.find('=');
    if (eq != std::string::npos && line[0] != '#' && line[0] != '[')
      kv[line.substr(0, eq)] = line.substr(eq + 1);
  }
  return kv;
}

void Load() {
  auto kv = Read();
  layout->value(0);
  for (int i = 0; i < 2; ++i)
    if (kv["layout"] == kLayouts[i]) layout->value(i);
  for (int i = 0; i < 4; ++i) {
    auto it = kv.find(kShiftKeys[i]);
    shift[i]->value((it == kv.end() ? kShiftDefaults[i] : it->second) ==
                    "true");
  }
  prefix->value(kv["prefix_key"].c_str());
}

void Save(Fl_Widget *, void *) {
  auto kv = Read();  // keep keys we do not know about
  kv["layout"] = kLayouts[layout->value()];
  for (int i = 0; i < 4; ++i)
    kv[kShiftKeys[i]] = shift[i]->value() ? "true" : "false";
  kv["prefix_key"] = prefix->value();
  const std::string dir = Dir();
  fl_make_path(dir.c_str());
  std::ofstream out(dir + "/settings.conf.tmp");
  out << "[apl]\n";
  for (const auto &[k, v] : kv) out << k << "=" << v << "\n";
  out.close();
  std::rename((dir + "/settings.conf.tmp").c_str(),
              (dir + "/settings.conf").c_str());
}
void Close(Fl_Widget *w, void *) { w->window()->hide(); }
void Ok(Fl_Widget *w, void *) { Save(w, nullptr); Close(w, nullptr); }
}  // namespace

int main(int argc, char **argv) {
  Fl::scheme("gtk+");
  Fl_Window win(380, 250, "APL Keyboard Preferences");
  layout = new Fl_Choice(150, 15, 120, 26, "Keyboard la&yout:");
  for (const char *name : kLayouts) layout->add(name);
  for (int i = 0; i < 4; ++i)
    shift[i] = new Fl_Check_Button(150, 50 + 26 * i, 210, 24, kShiftLabels[i]);
  shift[0]->parent()->begin();
  (new Fl_Button(15, 50, 130, 24, "APL shift keys:"))->box(FL_NO_BOX);
  prefix = new Fl_Input(150, 162, 40, 26, "&Prefix key:");
  prefix->maximum_size(1);
  auto *cancel = new Fl_Button(100, 210, 85, 28, "Cancel");
  auto *apply = new Fl_Button(190, 210, 85, 28, "Apply");
  auto *ok = new Fl_Return_Button(280, 210, 85, 28, "OK");
  cancel->callback(Close);
  apply->callback(Save);
  ok->callback(Ok);
  win.end();
  Load();
  win.show(argc, argv);
  return Fl::run();
}
