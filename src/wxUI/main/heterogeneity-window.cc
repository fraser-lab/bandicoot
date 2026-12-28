// src/wxUI/main/heterogeneity-window.cc

#include "wxUI/main/heterogeneity-window.hh"
#include "wxUI/main/alt-conf-dialog.hh"
#include "wxUI/bridge/core-bridge.hh"
#include "wxUI/assets/bevel-button.hh"
#include "wxUI/assets/icons.hh"
#include "wxUI/assets/palette.hh"
#include "wxUI/dialogs/message.hh"
#include "wxUI/widgets/molecule-chooser.hh"

#include <wx/choice.h>
#include <wx/dcbuffer.h>
#include <wx/dcgraph.h>
#include <wx/dialog.h>
#include <wx/frame.h>
#include <wx/msgdlg.h>
#include <wx/scrolwin.h>
#include <wx/sizer.h>
#include <wx/splitter.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>
#include <wx/tglbtn.h>
#include <wx/timer.h>

#include <algorithm>
#include <functional>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace wxui {

namespace {

// geometry, in points
const int node_radius = 24;
const int slot_width  = 72;   // between neighbouring leaves
const int level_gap   = 84;   // between generations
const int margin      = 16;
const int ring_width  = 5;

const wxColour ring_colour(0xff, 0xf2, 0x80);  // the selected node's ring
// the tree's cursor while Assign to Node waits for its node
const wxStockCursor node_choice_cursor = wxCURSOR_BULLSEYE;

class TreeCanvas : public wxScrolledCanvas {
public:
   explicit TreeCanvas(wxWindow *parent)
      : wxScrolledCanvas(parent, wxID_ANY, wxDefaultPosition, wxSize(320, 300),
                         wxHSCROLL | wxVSCROLL | wxBORDER_SUNKEN | wxFULL_REPAINT_ON_RESIZE) {
      SetBackgroundStyle(wxBG_STYLE_PAINT);
      SetScrollRate(10, 10);
      Bind(wxEVT_PAINT, [this](wxPaintEvent &) { paint(); });
      Bind(wxEVT_SIZE, [this](wxSizeEvent &e) { Refresh(); e.Skip(); });
      Bind(wxEVT_LEFT_DOWN, [this](wxMouseEvent &e) {
         std::string id = node_at(CalcUnscrolledPosition(e.GetPosition()));
         if (on_click) on_click(id);
      });
   }

   std::function<void(const std::string &id)> on_click;

   void set_tree(const std::vector<bandicoot_het_node> &nodes_in, const std::string &selected_in) {
      nodes = nodes_in;
      selected = selected_in;
      layout();
      Refresh();
   }

private:
   std::vector<bandicoot_het_node> nodes;
   std::string selected;
   std::map<std::string, wxPoint> centre;   // in content coordinates, before centring
   wxSize content;

   void layout() {
      centre.clear();
      std::set<std::string> ids;
      for (const bandicoot_het_node &n : nodes) ids.insert(n.id);
      std::map<std::string, std::vector<std::string>> children;
      std::vector<std::string> roots;
      for (const bandicoot_het_node &n : nodes) {
         if (n.parent.empty() || ! ids.count(n.parent) || n.parent == n.id) roots.push_back(n.id);
         else children[n.parent].push_back(n.id);
      }
      // leaves take successive slots; a parent sits over its children
      int next_slot = 0, depth_max = 0;
      std::set<std::string> placed;
      std::function<double(const std::string &, int)> place = [&](const std::string &id, int depth) {
         placed.insert(id);
         depth_max = std::max(depth_max, depth);
         std::vector<double> xs;
         for (const std::string &c : children[id])
            if (! placed.count(c)) xs.push_back(place(c, depth + 1));
         double x = xs.empty() ? next_slot++ : (xs.front() + xs.back()) / 2.0;
         centre[id] = wxPoint(margin + node_radius + ring_width + int(x * slot_width),
                              margin + node_radius + ring_width + depth * level_gap);
         return x;
      };
      for (const std::string &r : roots) place(r, 0);
      for (const bandicoot_het_node &n : nodes)   // anything a cycle cut off
         if (! placed.count(n.id)) place(n.id, 0);
      int extent = node_radius + ring_width + margin;
      content = wxSize(2 * extent + std::max(0, next_slot - 1) * slot_width,
                       2 * extent + depth_max * level_gap);
      SetVirtualSize(content);
   }

   // the content is centred when the window is wider or taller than it
   wxPoint offset() const {
      wxSize c = GetClientSize();
      return wxPoint(std::max(0, (c.x - content.x) / 2), std::max(0, (c.y - content.y) / 2));
   }

   std::string node_at(const wxPoint &p) const {
      wxPoint o = offset();
      for (const auto &kv : centre) {
         int dx = p.x - (kv.second.x + o.x), dy = p.y - (kv.second.y + o.y);
         if (dx * dx + dy * dy <= (node_radius + 2) * (node_radius + 2)) return kv.first;
      }
      return std::string();
   }

   void paint() {
      wxAutoBufferedPaintDC pdc(this);
      DoPrepareDC(pdc);
      pdc.SetBackground(*wxWHITE_BRUSH);
      pdc.Clear();
      wxGCDC dc(pdc);
      wxPoint o = offset();
      auto at = [&](const std::string &id) { wxPoint p = centre[id]; return wxPoint(p.x + o.x, p.y + o.y); };

      // connections: down from the parent to a junction, then out to each child
      dc.SetPen(wxPen(*wxBLACK, 2));
      std::set<std::string> ids;
      for (const bandicoot_het_node &n : nodes) ids.insert(n.id);
      for (const bandicoot_het_node &n : nodes) {
         if (n.parent.empty() || ! ids.count(n.parent) || n.parent == n.id) continue;
         wxPoint p = at(n.parent), c = at(n.id);
         wxPoint junction(p.x, p.y + node_radius + (level_gap - 2 * node_radius) / 2);
         dc.DrawLine(p, junction);
         dc.DrawLine(junction, c);
      }

      wxFont font = GetFont();
      font.SetWeight(wxFONTWEIGHT_BOLD);
      font.SetPointSize(std::max(9, int(node_radius * 0.6)));
      dc.SetFont(font);
      for (const bandicoot_het_node &n : nodes) {
         wxPoint c = at(n.id);
         if (n.id == selected) {
            dc.SetPen(wxPen(*wxBLACK, 1));
            dc.SetBrush(wxBrush(ring_colour));
            dc.DrawCircle(c, node_radius + ring_width);
         }
         wxColour fill(int(255 * n.r), int(255 * n.g), int(255 * n.b));
         dc.SetPen(wxPen(*wxBLACK, 2));
         dc.SetBrush(wxBrush(fill));
         dc.DrawCircle(c, node_radius);
         double luminance = 0.299 * n.r + 0.587 * n.g + 0.114 * n.b;
         dc.SetTextForeground(luminance > 0.5 ? *wxBLACK : *wxWHITE);
         wxString label = wxString::FromUTF8(n.id);
         wxSize t = dc.GetTextExtent(label);
         dc.DrawText(label, c.x - t.x / 2, c.y - t.y / 2);
      }
   }
};

std::string join(const std::vector<std::string> &v, const std::string &sep) {
   std::string r;
   for (const std::string &s : v) r += (r.empty() ? "" : sep) + s;
   return r;
}

// "B, C D" -> B C D
std::vector<std::string> split_ids(const std::string &s) {
   std::string t = s;
   std::replace(t.begin(), t.end(), ',', ' ');
   std::istringstream in(t);
   std::vector<std::string> v;
   for (std::string w; in >> w; ) v.push_back(w);
   return v;
}

// "Rename Node X to [letters]", OK and Cancel. "" if cancelled.
std::string ask_new_id(wxWindow *parent, const std::string &from, const std::vector<std::string> &free) {
   wxDialog d(parent, wxID_ANY, "Rename Node");
   d.SetBackgroundColour(palette::face());
   wxArrayString choices;
   for (const std::string &f : free) choices.Add(wxString::FromUTF8(f));
   wxChoice *to = new wxChoice(&d, wxID_ANY, wxDefaultPosition, wxDefaultSize, choices);
   if (! choices.empty()) to->SetSelection(0);
   wxBoxSizer *row = new wxBoxSizer(wxHORIZONTAL);
   row->Add(new wxStaticText(&d, wxID_ANY, wxString::FromUTF8("Rename Node " + from + " to ")), 0,
            wxALIGN_CENTER_VERTICAL);
   row->Add(to, 0, wxALIGN_CENTER_VERTICAL);
   wxBoxSizer *col = new wxBoxSizer(wxVERTICAL);
   col->Add(row, 0, wxALL, 12);
   col->Add(d.CreateStdDialogButtonSizer(wxOK | wxCANCEL), 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);
   d.SetSizerAndFit(col);
   d.CentreOnParent();
   if (d.ShowModal() != wxID_OK || to->GetSelection() == wxNOT_FOUND) return std::string();
   return to->GetStringSelection().utf8_string();
}

void warn(wxWindow *parent, const std::string &text) {
   std::cout << "WARNING:: " << text << std::endl;
   wxMessageDialog d(parent, wxString::FromUTF8(text), "Heterogeneity Hierarchy", wxOK | wxICON_WARNING);
   d.ShowModal();
}

class HeterogeneityWindow : public wxFrame {
public:
   explicit HeterogeneityWindow(wxWindow *parent)
      : wxFrame(parent, wxID_ANY, "Heterogeneity Hierarchy", wxDefaultPosition, wxSize(560, 620),
                wxDEFAULT_FRAME_STYLE) {
      wxPanel *panel = new wxPanel(this);
      panel->SetBackgroundColour(palette::face());

      chooser = new MoleculeChooser(panel, "Molecule:", models());

      wxSplitterWindow *split = new wxSplitterWindow(panel, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                                     wxSP_LIVE_UPDATE | wxSP_3DSASH);
      split->SetSashGravity(1.0);
      split->SetMinimumPaneSize(60);

      wxPanel *upper = new wxPanel(split);
      upper->SetBackgroundColour(palette::face());
      canvas = new TreeCanvas(upper);

      wxBoxSizer *buttons = new wxBoxSizer(wxVERTICAL);
      auto tool = [&](const char *icon_file, const char *tip) {
         BevelButton *b = new BevelButton(upper, wxID_ANY, wxEmptyString);
         b->set_icon(icon(icon_file, wxSize(28, 28)));
         b->SetToolTip(tip);
         b->SetMinSize(wxSize(44, 40));
         buttons->Add(b, 0, wxBOTTOM, 6);
         return b;
      };
      edit_mode  = tool("hh_locked.svg", "Edit Mode");
      edit_mode->set_toggle(true);
      buttons->AddSpacer(6);
      add_child  = tool("hh_add_node.svg", "Add Child Node");
      connect    = tool("hh_connect_nodes.svg", "Connect Nodes");
      erase      = tool("hh_erase_node.svg", "Erase Node");
      rename     = tool("hh_rename_node.svg", "Rename Node");
      assign     = tool("hh_assign_to_node.svg", "Assign to Node");
      assign->set_toggle(true);
      buttons->AddSpacer(6);
      accept     = tool("hh_accept_edits.svg", "Accept");
      cancel     = tool("hh_cancel_edits.svg", "Cancel");

      wxBoxSizer *row = new wxBoxSizer(wxHORIZONTAL);
      row->Add(canvas, 1, wxEXPAND | wxRIGHT, 8);
      row->Add(buttons, 0);
      upper->SetSizer(row);

      info = new wxScrolledWindow(split, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                  wxVSCROLL | wxBORDER_SUNKEN);
      info->SetBackgroundColour(palette::field());
      info->SetScrollRate(0, 10);
      split->SplitHorizontally(upper, info, -170);

      wxBoxSizer *col = new wxBoxSizer(wxVERTICAL);
      col->Add(chooser, 0, wxEXPAND | wxALL, 8);
      col->Add(split, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);
      panel->SetSizer(col);

      chooser->on_change = [this](int) {
         if (editing_imol >= 0) end_edit(false);   // leaving a model leaves its Edit Mode
         show_only_chosen();
         refresh(true);
      };
      canvas->on_click = [this](const std::string &id) { clicked(id); };
      edit_mode->Bind(wxEVT_TOGGLEBUTTON, [this](wxCommandEvent &) {
         if (edit_mode->is_on()) begin_edit();
         else end_edit(false);
      });
      add_child->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { do_add_child(); });
      connect->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { start_connect(); });
      erase->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { do_erase(); });
      rename->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { do_rename(); });
      assign->Bind(wxEVT_TOGGLEBUTTON, [this](wxCommandEvent &) {
         if (assign->is_on()) start_assign(); else stop_assign();
      });
      accept->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { end_edit(true); });
      cancel->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { end_edit(false); });
      canvas->Bind(wxEVT_KEY_DOWN, [this](wxKeyEvent &e) {
         if (e.GetKeyCode() == WXK_ESCAPE && connect_stage) stop_connect(); else e.Skip();
      });

      Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent &e) {
         if (editing_imol >= 0) end_edit(false);
         stop_assign();
         shown = nullptr;
         e.Skip();
      });
      // The model changes under the window (edits, undo, colour settings)
      // without telling it, so it looks again now and then.
      timer.Bind(wxEVT_TIMER, [this](wxTimerEvent &) { refresh(false); });
      show_only_chosen();
      refresh(true);
      timer.Start(1000);
   }

   ~HeterogeneityWindow() override { timer.Stop(); }

   static HeterogeneityWindow *shown;

private:
   MoleculeChooser *chooser;
   TreeCanvas *canvas;
   BevelButton *edit_mode, *add_child, *connect, *erase, *rename, *assign, *accept, *cancel;
   wxScrolledWindow *info;
   wxTimer timer;
   bandicoot_heterogeneity current;
   std::string signature;
   int editing_imol = -1;
   int connect_stage = 0;        // 1: choosing the parent, 2: the child
   int assign_stage = 0;         // 1: picking atoms in the model, 2: choosing the node
   bool edit_icon_set = false, edit_icon_unlocked = false;
   std::string connect_parent;

   int imol() const { return chooser->get_imol(); }

   // ---- the model shown

   void show_only_chosen() {
      int chosen = imol();
      if (chosen < 0) return;
      for (const bandicoot_dm_molecule &d : bandicoot_core_dm_models())
         if (d.displayed != (d.imol == chosen))
            bandicoot_core_set_model_displayed(d.imol, d.imol == chosen);
   }

   static MoleculeChooser::molecule_list models() {
      MoleculeChooser::molecule_list m;
      for (const bandicoot_dm_molecule &d : bandicoot_core_dm_models()) m.push_back({ d.imol, d.name });
      return m;
   }

   static std::string signature_of(int imol, const bandicoot_heterogeneity &h) {
      std::string s = std::to_string(imol) + "|" + h.selected + (h.editing ? "E" : "")
                      + (h.from_file ? "f" : "s") + (h.edited ? "e" : "") + "|" + join(h.problems, ";");
      for (const bandicoot_het_node &n : h.nodes)
         s += "|" + n.id + "<" + n.parent + ":" + n.name + ":" + n.details + ":" + std::to_string(n.n_atoms)
              + ":" + std::to_string(int(n.r * 255)) + "," + std::to_string(int(n.g * 255)) + ","
              + std::to_string(int(n.b * 255));
      for (const bandicoot_het_rule &r : h.rules)
         s += "|" + r.rule + " " + r.node + " " + join(r.nodes, ",");
      return s;
   }

   void refresh(bool force) {
      chooser->set_molecules(models());
      int m = imol();
      if (editing_imol >= 0 && m != editing_imol) editing_imol = -1;   // the model went away
      bandicoot_heterogeneity h;
      if (m >= 0) h = bandicoot_core_heterogeneity(m);
      std::string sig = signature_of(m, h);
      if (! force && sig == signature) return;
      // a refresh would destroy an entry being typed in
      wxWindow *focus = wxWindow::FindFocus();
      if (! force && focus && info->IsDescendant(focus)) return;
      signature = sig;
      current = h;
      canvas->set_tree(h.nodes, h.selected);
      fill_info(m);
      enable_tools();
   }

   // after the event in hand, which may come from a control that refresh destroys
   void refresh_later() { CallAfter([this]() { refresh(true); }); }

   const bandicoot_het_node *node(const std::string &id) const {
      for (const bandicoot_het_node &n : current.nodes)
         if (n.id == id) return &n;
      return nullptr;
   }

   const bandicoot_het_node *selected_node() const { return node(current.selected); }

   void enable_tools() {
      bool on = editing_imol >= 0;
      const bandicoot_het_node *n = selected_node();
      bool movable = n && ! n->parent.empty();   // the root stays as it is
      edit_mode->Enable(imol() >= 0);
      if (! edit_icon_set || edit_icon_unlocked != on) {
         // locked while the tools are, unlocked while they can be used
         edit_mode->set_icon(icon(on ? "hh_unlocked.svg" : "hh_locked.svg", wxSize(28, 28)));
         edit_icon_set = true;
         edit_icon_unlocked = on;
      }
      edit_mode->set_on(on);
      add_child->Enable(on && n && ! current.free_ids.empty());
      connect->Enable(on);
      erase->Enable(on && movable);
      rename->Enable(on && movable && ! current.free_ids.empty());
      assign->Enable(on);
      if (! on && assign->is_on()) stop_assign();
      accept->Enable(on);
      cancel->Enable(on);
   }

   // ---- clicking the tree

   void clicked(const std::string &id) {
      int m = imol();
      if (m < 0) return;
      if (assign_stage == 2) {
         stop_assign();
         if (id.empty()) return;
         std::string why;
         if (! bandicoot_core_het_assign_to(m, id, why))
            warn(this, "Cannot assign to node " + id + ": " + why);
         refresh(true);
         return;
      }
      if (assign_stage == 1) return;   // the atoms come first
      if (connect_stage == 1) {
         if (id.empty()) { stop_connect(); return; }
         connect_parent = id;
         connect_stage = 2;
         return;
      }
      if (connect_stage == 2) {
         std::string parent = connect_parent;
         stop_connect();
         if (id.empty() || ! confirm_logic_replaced()) return;
         std::string why;
         if (! bandicoot_core_het_connect(m, parent, id, why))
            warn(this, "Cannot connect node " + id + " to node " + parent + ": " + why);
         refresh(true);
         return;
      }
      bandicoot_core_set_heterogeneity_selection(m, id, true);
      refresh(true);
   }

   void start_connect() {
      stop_assign();
      connect_stage = 1;
      connect_parent.clear();
      canvas->SetCursor(wxCursor(wxCURSOR_CROSS));
      canvas->SetFocus();
   }

   void stop_connect() {
      connect_stage = 0;
      canvas->SetCursor(wxNullCursor);
   }

   // ---- Edit Mode

   void begin_edit() {
      int m = imol();
      if (m < 0) return;
      bandicoot_core_het_edit_begin(m);
      editing_imol = m;
      refresh(true);
   }

   void end_edit(bool keep) {
      stop_connect();
      stop_assign();
      if (editing_imol >= 0) bandicoot_core_het_edit_end(editing_imol, keep);
      editing_imol = -1;
      refresh(true);
   }

   // A tree edit replaces logic edited by hand; say so first.
   bool confirm_logic_replaced() {
      if (! current.logic_hand_edited) return true;
      wxMessageDialog d(this, "The coexistence logic was edited by hand. This change will replace it.",
                        "Heterogeneity Hierarchy", wxOK | wxCANCEL | wxICON_WARNING);
      d.SetOKCancelLabels("Continue", "Cancel");
      return d.ShowModal() == wxID_OK;
   }

   void do_add_child() {
      const bandicoot_het_node *n = selected_node();
      if (! n) return;
      std::string id = n->id;
      if (! confirm_logic_replaced()) return;
      if (bandicoot_core_het_add_child(imol(), id).empty())
         warn(this, "Cannot add a child to node " + id + ": no free node ids");
      refresh(true);
   }

   void do_erase() {
      const bandicoot_het_node *n = selected_node();
      if (! n) return;
      std::string id = n->id;
      int own = n->n_atoms;
      std::vector<std::string> children;
      int below = 0;   // atoms in the nodes under this one
      std::function<void(const std::string &)> walk = [&](const std::string &p) {
         for (const bandicoot_het_node &c : current.nodes)
            if (c.parent == p) { below += c.n_atoms; walk(c.id); }
      };
      for (const bandicoot_het_node &c : current.nodes)
         if (c.parent == id) children.push_back(c.id);
      walk(id);
      if (own > 0 || below > 0) {
         warn(this, "Node " + id + (own > 0 ? " has atoms" : " has child nodes with atoms")
                    + ". Remove or reassign them first.");
         return;
      }
      bool with_children = false;
      if (! children.empty()) {
         wxMessageDialog d(this, wxString::FromUTF8("Node " + id + " has child nodes."),
                           "Erase Node", wxYES_NO | wxCANCEL | wxICON_QUESTION);
         d.SetYesNoCancelLabels("Erase Children", "Connect to Parent", "Cancel");
         int r = d.ShowModal();
         if (r == wxID_CANCEL) return;
         with_children = (r == wxID_YES);
      }
      if (! confirm_logic_replaced()) return;
      std::string why;
      if (! bandicoot_core_het_erase(imol(), id, with_children, why))
         warn(this, "Cannot erase node " + id + ": " + why);
      refresh(true);
   }

   // Every state shown; the next two atoms picked in the model give a
   // residue range, then a click on a node puts it there. The button stays
   // down until then.
   void start_assign() {
      int m = imol();
      if (m < 0 || ! confirm_logic_replaced()) {
         assign->set_on(false);
         return;
      }
      stop_connect();
      bandicoot_core_set_heterogeneity_selection(m, std::string(), true);
      assign_stage = 1;
      bandicoot_core_het_assign_begin(m, [this](bool picked) {
         CallAfter([this, picked]() {
            if (assign_stage != 1) return;
            if (! picked) { stop_assign(); return; }
            assign_stage = 2;
            canvas->SetCursor(wxCursor(node_choice_cursor));
            Raise();
         });
      });
      refresh(true);
   }

   void stop_assign() {
      assign_stage = 0;
      bandicoot_core_het_assign_end();
      assign->set_on(false);
      canvas->SetCursor(wxNullCursor);
   }

   void do_rename() {
      const bandicoot_het_node *n = selected_node();
      if (! n) return;
      std::string from = n->id;
      std::string to = ask_new_id(this, from, current.free_ids);
      if (to.empty() || ! confirm_logic_replaced()) return;
      std::string why;
      if (! bandicoot_core_het_rename(imol(), from, to, why))
         warn(this, "Cannot rename node " + from + ": " + why);
      refresh(true);
   }

   // ---- the information panel

   // An entry committed on Enter or on leaving it, if changed.
   wxTextCtrl *entry(const std::string &text, bool editable, std::function<void(const std::string &)> commit) {
      wxTextCtrl *t = new wxTextCtrl(info, wxID_ANY, wxString::FromUTF8(text), wxDefaultPosition,
                                     wxSize(260, -1), wxTE_PROCESS_ENTER);
      t->SetEditable(editable);
      if (! editable) t->SetBackgroundColour(palette::face());
      auto done = [t, text, commit, this]() {
         std::string now = t->GetValue().utf8_string();
         if (now != text) { commit(now); refresh_later(); }
      };
      t->Bind(wxEVT_TEXT_ENTER, [done](wxCommandEvent &) { done(); });
      t->Bind(wxEVT_KILL_FOCUS, [done](wxFocusEvent &e) { done(); e.Skip(); });
      return t;
   }

   void fill_info(int m) {
      wxWindow *focus = wxWindow::FindFocus();
      if (focus && info->IsDescendant(focus)) canvas->SetFocus();   // commits the entry first
      info->DestroyChildren();
      wxFlexGridSizer *grid = new wxFlexGridSizer(2, 4, 10);
      grid->AddGrowableCol(1);
      auto label = [&](const std::string &s) {
         grid->Add(new wxStaticText(info, wxID_ANY, wxString::FromUTF8(s)), 0,
                   wxALIGN_CENTER_VERTICAL | wxALIGN_RIGHT);
      };
      auto text = [&](const std::string &s) {
         grid->Add(new wxStaticText(info, wxID_ANY, wxString::FromUTF8(s)), 0, wxALIGN_CENTER_VERTICAL);
      };

      const bandicoot_het_node *n = selected_node();
      if (m < 0) {
         text("No models loaded.");
      } else if (! n) {
         std::string origin = current.from_file ? "read from the file"
                                                : "made from the alternate conformations";
         if (current.edited) origin += ", edited";
         label("Hierarchy:");          text(origin);
         label("Nodes:");              text(std::to_string(current.nodes.size()));
         label("Coexistence rules:");  text(std::to_string(current.rules.size()));
         if (! current.problems.empty()) {
            label("Not used from the file:");
            text(join(current.problems, "\n"));
         }
      } else {
         bool editable = editing_imol >= 0;
         std::string id = n->id;
         // every node it may not coexist with, from either side of a rule
         std::set<std::string> excluded;
         for (const bandicoot_het_rule &r : current.rules) {
            if (r.rule != "NOT") continue;
            if (r.node == id)
               excluded.insert(r.nodes.begin(), r.nodes.end());
            else if (std::find(r.nodes.begin(), r.nodes.end(), id) != r.nodes.end())
               excluded.insert(r.node);
         }
         label("Node ID:");          text(id);
         label("Node Name:");
         grid->Add(entry(n->name, editable, [this, id](const std::string &v) {
            bandicoot_core_het_set_node_text(imol(), id, "name", v);
         }), 1, wxEXPAND);
         label("Details:");
         grid->Add(entry(n->details, editable, [this, id](const std::string &v) {
            bandicoot_core_het_set_node_text(imol(), id, "details", v);
         }), 1, wxEXPAND);
         label("Parent:");           text(n->parent.empty() ? std::string("(none)") : n->parent);
         label("Number of atoms:");  text(std::to_string(n->n_atoms));
         label("Coexistence (NOT):");
         grid->Add(entry(join(std::vector<std::string>(excluded.begin(), excluded.end()), ", "), editable,
                         [this, id](const std::string &v) {
            bandicoot_core_het_set_node_logic(imol(), id, split_ids(v));
         }), 1, wxEXPAND);
      }
      wxBoxSizer *pad = new wxBoxSizer(wxVERTICAL);
      pad->Add(grid, 1, wxEXPAND | wxALL, 8);
      info->SetSizer(pad);
      info->FitInside();
      info->Layout();
   }
};

HeterogeneityWindow *HeterogeneityWindow::shown = nullptr;

} // namespace

bool heterogeneity_window_is_open() { return HeterogeneityWindow::shown != nullptr; }

void show_heterogeneity_window(wxWindow *parent) {
   if (alt_conf_dialog_is_open()) {
      info(parent, "Toggle Alt. Conf. is open. Please close it before opening Heterogeneity Hierarchy.");
      return;
   }
   if (HeterogeneityWindow::shown) {
      HeterogeneityWindow::shown->Raise();
      return;
   }
   HeterogeneityWindow::shown = new HeterogeneityWindow(parent);
   HeterogeneityWindow::shown->CentreOnParent();
   HeterogeneityWindow::shown->Show();
}

} // namespace wxui
