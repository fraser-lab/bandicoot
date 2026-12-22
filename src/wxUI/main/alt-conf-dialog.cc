// src/wxUI/main/alt-conf-dialog.cc

#include "wxUI/main/alt-conf-dialog.hh"
#include "wxUI/main/heterogeneity-window.hh"
#include "wxUI/bridge/core-bridge.hh"
#include "wxUI/assets/bevel-button.hh"
#include "wxUI/assets/palette.hh"
#include "wxUI/dialogs/message.hh"
#include "wxUI/widgets/molecule-chooser.hh"
#include "wxUI/widgets/titled-panel.hh"

#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/dialog.h>
#include <wx/frame.h>
#include <wx/sizer.h>
#include <wx/tglbtn.h>
#include <wx/timer.h>

#include <string>
#include <utility>
#include <vector>

namespace wxui {

namespace {

const int max_rows = 10;   // of buttons, before another column is started

class AltConfDialog : public wxDialog {
public:
   explicit AltConfDialog(wxWindow *parent)
      : wxDialog(parent, wxID_ANY, "Toggle Alt. Conf.", wxDefaultPosition, wxDefaultSize,
                 (wxDEFAULT_DIALOG_STYLE | wxFRAME_FLOAT_ON_PARENT) & ~wxRESIZE_BORDER) {
      SetBackgroundColour(palette::face());

      molecules = models();
      chooser = new MoleculeChooser(this, "Molecule:", molecules);
      // a long file name must not set the width of the dialog
      chooser->SetMinSize(wxSize(FromDIP(220), chooser->GetBestSize().y));

      panel = new TitledPanel(this);
      buttons = new wxBoxSizer(wxVERTICAL);
      panel->content_sizer()->Add(buttons, 0, wxEXPAND);
      only = new wxCheckBox(panel->content(), wxID_ANY, "Show alt. conf. only");
      panel->content_sizer()->Add(only, 0, wxTOP, 8);

      wxBoxSizer *col = new wxBoxSizer(wxVERTICAL);
      col->Add(chooser, 0, wxEXPAND | wxALL, 12);
      col->Add(panel, 0, wxEXPAND | wxLEFT | wxRIGHT, 12);
      col->Add(new wxButton(this, wxID_CLOSE), 0, wxALIGN_RIGHT | wxALL, 12);
      SetSizer(col);
      SetEscapeId(wxID_CLOSE);

      chooser->on_change = [this](int) { refresh(); };
      only->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent &) { apply(); });
      Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { finish(); }, wxID_CLOSE);
      Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent &) { finish(); });

      // Models are opened, closed and edited without the dialog being told, so
      // it looks again now and then.
      timer.Bind(wxEVT_TIMER, [this](wxTimerEvent &) { refresh(); });
      make_buttons();
      refresh();
      timer.Start(1000);
   }

   ~AltConfDialog() override { timer.Stop(); }

   static AltConfDialog *shown;

private:
   MoleculeChooser *chooser;
   TitledPanel *panel;
   wxBoxSizer *buttons;
   wxCheckBox *only;
   wxTimer timer;
   MoleculeChooser::molecule_list molecules;
   std::vector<std::pair<std::string, BevelButton *>> toggles;   // "" is Show All
   std::vector<std::string> alt_confs;
   std::string selected;
   int imol = -1;   // the model being shown by alt conf

   static MoleculeChooser::molecule_list models() {
      MoleculeChooser::molecule_list m;
      for (const bandicoot_dm_molecule &d : bandicoot_core_dm_models()) m.push_back({ d.imol, d.name });
      return m;
   }

   void show_only_chosen() {
      for (const bandicoot_dm_molecule &d : bandicoot_core_dm_models())
         if (d.displayed != (d.imol == imol))
            bandicoot_core_set_model_displayed(d.imol, d.imol == imol);
   }

   void refresh() {
      MoleculeChooser::molecule_list now = models();
      if (now != molecules) {
         molecules = now;
         chooser->set_molecules(molecules);
      }
      if (chooser->get_imol() != imol) {
         bandicoot_core_alt_conf_view_end(imol);
         imol = chooser->get_imol();
         selected.clear();
         only->SetValue(false);
         if (imol >= 0) {
            show_only_chosen();
            bandicoot_core_alt_conf_view_begin(imol);
         }
         mark_selected();
      }
      std::vector<std::string> labels = bandicoot_core_alt_confs(imol);
      if (labels == alt_confs) return;
      alt_confs = labels;
      make_buttons();
   }

   void make_buttons() {
      buttons->Clear(true);
      toggles.clear();
      std::vector<std::string> choices(1);   // Show All first
      choices.insert(choices.end(), alt_confs.begin(), alt_confs.end());
      bool still_there = false;
      for (const std::string &c : choices) if (c == selected) still_there = true;

      wxFlexGridSizer *grid = new wxFlexGridSizer(0, (int(choices.size()) + max_rows - 1) / max_rows, 4, 4);
      for (int c = 0; c < grid->GetCols(); c++) grid->AddGrowableCol(c, 1);
      for (const std::string &c : choices) {
         wxString label = c.empty() ? wxString("Show All") : "Alt. Conf. " + wxString::FromUTF8(c);
         BevelButton *b = new BevelButton(panel->content(), wxID_ANY, label);
         b->set_toggle(true);
         b->Bind(wxEVT_TOGGLEBUTTON, [this, c](wxCommandEvent &) {
            selected = c;
            apply();
         });
         grid->Add(b, 0, wxEXPAND);
         toggles.push_back({ c, b });
      }
      buttons->Add(grid, 0, wxEXPAND);
      if (still_there) {
         mark_selected();
      } else {
         selected.clear();
         apply();
      }
      GetSizer()->SetSizeHints(this);
      Fit();
      Layout();
   }

   // one button is always down, the one pressed again included
   void mark_selected() {
      for (const auto &t : toggles) t.second->set_on(t.first == selected);
   }

   void apply() {
      mark_selected();
      bandicoot_core_set_alt_conf_view(imol, selected, only->GetValue());
   }

   void finish() {
      if (shown != this) return;
      shown = nullptr;
      timer.Stop();
      bandicoot_core_alt_conf_view_end(imol);
      Destroy();
   }
};

AltConfDialog *AltConfDialog::shown = nullptr;

} // namespace

bool alt_conf_dialog_is_open() { return AltConfDialog::shown != nullptr; }

void show_alt_conf_dialog(wxWindow *parent) {
   if (heterogeneity_window_is_open()) {
      info(parent, "Heterogeneity Hierarchy is open. Please close it before opening Toggle Alt. Conf.");
      return;
   }
   if (AltConfDialog::shown) {
      AltConfDialog::shown->Raise();
      return;
   }
   AltConfDialog::shown = new AltConfDialog(parent);
   AltConfDialog::shown->CentreOnParent();
   AltConfDialog::shown->Show();
}

} // namespace wxui
