// src/wxUI/main/heterogeneity-window.hh
//
// Draw > Heterogeneity Hierarchy: a model's heterogeneity scheme drawn as a
// tree, each node in the colour Colour by Alt. Conf. gives it. Clicking a node
// describes it and shows only that state in the model; clicking elsewhere
// shows every state again. The chosen model is shown and the others hidden.
// The editing buttons are placeholders.

#ifndef BANDICOOT_WXUI_HETEROGENEITY_WINDOW_HH
#define BANDICOOT_WXUI_HETEROGENEITY_WINDOW_HH

class wxWindow;

namespace wxui {

// Opens the window, or raises it if it is open.
void show_heterogeneity_window(wxWindow *parent);

} // namespace wxui

#endif // BANDICOOT_WXUI_HETEROGENEITY_WINDOW_HH
