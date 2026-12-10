// src/wxUI/main/heterogeneity-window.cc

#include "wxUI/main/heterogeneity-window.hh"
#include "wxUI/bridge/core-bridge.hh"
#include "wxUI/assets/palette.hh"
#include "wxUI/widgets/molecule-chooser.hh"

#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/dcbuffer.h>
#include <wx/dcgraph.h>
#include <wx/frame.h>
#include <wx/scrolwin.h>
#include <wx/sizer.h>
#include <wx/splitter.h>
#include <wx/textctrl.h>
#include <wx/timer.h>

#include <algorithm>
#include <functional>
#include <map>
#include <set>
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

class HeterogeneityWindow : public wxFrame {
public:
   explicit HeterogeneityWindow(wxWindow *parent)
      : wxFrame(parent, wxID_ANY, "Heterogeneity Hierarchy", wxDefaultPosition, wxSize(560, 600),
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
      children = new wxCheckBox(upper, wxID_ANY, "Include Child States");
      children->SetValue(true);
      wxBoxSizer *left = new wxBoxSizer(wxVERTICAL);
      left->Add(canvas, 1, wxEXPAND);
      left->Add(children, 0, wxTOP, 6);

      // Placeholders until the hierarchy can be edited.
      wxBoxSizer *buttons = new wxBoxSizer(wxVERTICAL);
      for (const char *label : { "Add Node", "Cut Connection", "Connect Nodes", "Erase Node",
                                 "Rebuild from AltLocs", "Rename", "Accept", "Cancel" }) {
         wxButton *b = new wxButton(upper, wxID_ANY, label);
         b->Disable();
         buttons->Add(b, 0, wxEXPAND | wxBOTTOM, 6);
      }
      wxBoxSizer *row = new wxBoxSizer(wxHORIZONTAL);
      row->Add(left, 1, wxEXPAND | wxRIGHT, 8);
      row->Add(buttons, 0);
      upper->SetSizer(row);

      info = new wxTextCtrl(split, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
                            wxTE_MULTILINE | wxTE_READONLY | wxTE_RICH2);
      split->SplitHorizontally(upper, info, -130);

      wxBoxSizer *col = new wxBoxSizer(wxVERTICAL);
      col->Add(chooser, 0, wxEXPAND | wxALL, 8);
      col->Add(split, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);
      panel->SetSizer(col);

      chooser->on_change = [this](int) { show_only_chosen(); refresh(true); };
      canvas->on_click = [this](const std::string &id) {
         int imol = chooser->get_imol();
         if (imol < 0) return;
         bandicoot_core_set_heterogeneity_selection(imol, id, children->GetValue());
         refresh(true);
      };
      children->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent &) {
         int imol = chooser->get_imol();
         if (imol < 0) return;
         bandicoot_core_set_heterogeneity_selection(imol, current.selected, children->GetValue());
         refresh(true);
      });
      Bind(wxEVT_CLOSE_WINDOW, [](wxCloseEvent &e) { shown = nullptr; e.Skip(); });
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
   wxCheckBox *children;
   wxTextCtrl *info;
   wxTimer timer;
   bandicoot_heterogeneity current;
   std::string signature;

   // The chosen model is shown and the other models hidden.
   void show_only_chosen() {
      int imol = chooser->get_imol();
      if (imol < 0) return;
      for (const bandicoot_dm_molecule &d : bandicoot_core_dm_models())
         if (d.displayed != (d.imol == imol))
            bandicoot_core_set_model_displayed(d.imol, d.imol == imol);
   }

   static MoleculeChooser::molecule_list models() {
      MoleculeChooser::molecule_list m;
      for (const bandicoot_dm_molecule &d : bandicoot_core_dm_models()) m.push_back({ d.imol, d.name });
      return m;
   }

   static std::string signature_of(int imol, const bandicoot_heterogeneity &h) {
      std::string s = std::to_string(imol) + "|" + h.selected + (h.include_children ? "+" : "-")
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
      int imol = chooser->get_imol();
      bandicoot_heterogeneity h;
      if (imol >= 0) h = bandicoot_core_heterogeneity(imol);
      std::string sig = signature_of(imol, h);
      if (! force && sig == signature) return;
      signature = sig;
      current = h;
      children->SetValue(h.include_children);
      canvas->set_tree(h.nodes, h.selected);
      info->SetValue(wxString::FromUTF8(describe(imol, h)));
   }

   static std::string describe(int imol, const bandicoot_heterogeneity &h) {
      if (imol < 0) return "No models loaded.";
      const bandicoot_het_node *node = nullptr;
      for (const bandicoot_het_node &n : h.nodes)
         if (n.id == h.selected) node = &n;

      if (! node) {
         std::string s = h.from_file ? "Hierarchy read from the file"
                                     : "Hierarchy made from the alternate conformations";
         if (h.edited) s += ", edited";
         s += "\nNodes: " + std::to_string(h.nodes.size()) +
              "\nCoexistence rules: " + std::to_string(h.rules.size());
         if (! h.problems.empty()) {
            s += "\n\nThe file's hierarchy could not be used:";
            for (const std::string &p : h.problems) s += "\n  " + p;
         }
         return s;
      }

      // the nodes this one may not coexist with, from either side of a rule
      std::set<std::string> excluded;
      for (const bandicoot_het_rule &r : h.rules) {
         if (r.rule != "NOT") continue;
         if (r.node == node->id)
            excluded.insert(r.nodes.begin(), r.nodes.end());
         else if (std::find(r.nodes.begin(), r.nodes.end(), node->id) != r.nodes.end())
            excluded.insert(r.node);
      }
      std::string s = "Node ID: " + node->id +
                      "\nNode Name: " + node->name +
                      "\nParent: " + (node->parent.empty() ? std::string("(none)") : node->parent) +
                      "\nDetails: " + node->details +
                      "\nNumber of atoms: " + std::to_string(node->n_atoms) +
                      "\nCoexistence: " + (excluded.empty() ? std::string("no exclusions")
                                           : "not with " + join(std::vector<std::string>(excluded.begin(), excluded.end()), ", "));
      return s;
   }
};

HeterogeneityWindow *HeterogeneityWindow::shown = nullptr;

} // namespace

void show_heterogeneity_window(wxWindow *parent) {
   if (HeterogeneityWindow::shown) {
      HeterogeneityWindow::shown->Raise();
      return;
   }
   HeterogeneityWindow::shown = new HeterogeneityWindow(parent);
   HeterogeneityWindow::shown->CentreOnParent();
   HeterogeneityWindow::shown->Show();
}

} // namespace wxui
