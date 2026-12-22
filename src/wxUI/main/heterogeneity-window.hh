// src/wxUI/main/heterogeneity-window.hh
//
// Draw > Heterogeneity Hierarchy: a model's heterogeneity scheme drawn as a
// tree, each node in the colour Colour by Alt. Conf. gives it. Clicking a node
// describes it and shows only that state (with its parents and children) in
// the model; clicking elsewhere shows every state again. The chosen model is
// shown and the others hidden.
// Edit Mode unlocks the tools that change the tree; Accept keeps the changes
// and Cancel (or leaving Edit Mode) restores the tree as it was.

#ifndef BANDICOOT_WXUI_HETEROGENEITY_WINDOW_HH
#define BANDICOOT_WXUI_HETEROGENEITY_WINDOW_HH

class wxWindow;

namespace wxui {

// Opens the window, or raises it if it is open. Refused, with a message, while
// the Toggle Alt. Conf. dialog is open: both choose which atoms are shown.
void show_heterogeneity_window(wxWindow *parent);
bool heterogeneity_window_is_open();

} // namespace wxui

#endif // BANDICOOT_WXUI_HETEROGENEITY_WINDOW_HH
