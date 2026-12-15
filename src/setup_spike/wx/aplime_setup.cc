// SPIKE: APL IME settings dialog, wxWidgets (one source for Windows, macOS, GTK).
// Settings live in <user config dir>/aplime/settings.conf (INI, group [apl]).
#include <wx/wx.h>
#include <wx/fileconf.h>
#include <wx/filename.h>
#include <wx/stdpaths.h>
#include <wx/wfstream.h>

namespace {
const char *const kLayouts[] = {"en-GB", "en-US"};
const char *const kShiftKeys[] = {"shift_altgr", "shift_left_ctrl",
                                  "shift_right_ctrl", "shift_meta"};
const char *const kShiftLabels[] = {"Right &Alt (AltGr)", "&Left Ctrl",
                                    "&Right Ctrl", "&Super (Windows key)"};
const bool kShiftDefaults[] = {true, false, false, false};

wxString SettingsPath() {
  wxString dir;
  if (!wxGetEnv("XDG_CONFIG_HOME", &dir) || dir.empty())
    dir = wxStandardPaths::Get().GetUserConfigDir() +
#ifdef __WXGTK__
          "/.config";
#else
          "";
#endif
  return dir + wxFILE_SEP_PATH + "aplime" + wxFILE_SEP_PATH + "settings.conf";
}

class SetupDialog : public wxDialog {
 public:
  SetupDialog()
      : wxDialog(nullptr, wxID_ANY, "APL Keyboard Preferences"),
        path_(SettingsPath()) {
    auto *grid = new wxFlexGridSizer(2, wxSize(12, 6));
    grid->Add(new wxStaticText(this, wxID_ANY, "Keyboard la&yout:"), 0,
              wxALIGN_CENTER_VERTICAL);
    layout_ = new wxChoice(this, wxID_ANY);
    for (const char *name : kLayouts) layout_->Append(name);
    grid->Add(layout_);
    for (int i = 0; i < 4; ++i) {
      grid->Add(new wxStaticText(this, wxID_ANY, i ? "" : "APL shift keys:"));
      shift_[i] = new wxCheckBox(this, wxID_ANY, kShiftLabels[i]);
      grid->Add(shift_[i]);
    }
    grid->Add(new wxStaticText(this, wxID_ANY, "&Prefix key:"), 0,
              wxALIGN_CENTER_VERTICAL);
    prefix_ = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition,
                             FromDIP(wxSize(40, -1)));
    prefix_->SetMaxLength(1);
    grid->Add(prefix_);

    auto *top = new wxBoxSizer(wxVERTICAL);
    top->Add(grid, 1, wxALL, 12);
    top->Add(CreateStdDialogButtonSizer(wxOK | wxCANCEL | wxAPPLY), 0,
             wxALL | wxEXPAND, 12);
    SetSizerAndFit(top);
    Load();
    Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { Save(); }, wxID_APPLY);
    Bind(wxEVT_BUTTON, [this](wxCommandEvent &e) { Save(); e.Skip(); }, wxID_OK);
  }

 private:
  void Load() {
    wxFileConfig cfg("", "", path_, "", wxCONFIG_USE_LOCAL_FILE);
    if (!layout_->SetStringSelection(cfg.Read("/apl/layout", kLayouts[0])))
      layout_->SetSelection(0);
    for (int i = 0; i < 4; ++i)
      shift_[i]->SetValue(
          cfg.ReadBool(wxString("/apl/") + kShiftKeys[i], kShiftDefaults[i]));
    prefix_->SetValue(cfg.Read("/apl/prefix_key", ""));
  }
  void Save() {
    wxFileName::Mkdir(wxPathOnly(path_), 0700, wxPATH_MKDIR_FULL);
    wxFileConfig cfg("", "", path_, "", wxCONFIG_USE_LOCAL_FILE);
    cfg.Write("/apl/layout", layout_->GetStringSelection());
    for (int i = 0; i < 4; ++i)
      cfg.Write(wxString("/apl/") + kShiftKeys[i],
                wxString(shift_[i]->GetValue() ? "true" : "false"));
    cfg.Write("/apl/prefix_key", prefix_->GetValue());
    cfg.Flush();
  }

  wxString path_;
  wxChoice *layout_;
  wxCheckBox *shift_[4];
  wxTextCtrl *prefix_;
};

class App : public wxApp {
 public:
  bool OnInit() override {
    SetupDialog dialog;
    dialog.ShowModal();
    return false;
  }
};
}  // namespace

wxIMPLEMENT_APP(App);
