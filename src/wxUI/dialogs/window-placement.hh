// src/wxUI/dialogs/window-placement.hh
//
// Placing a window at a remembered position. A position saved on a display
// that has since gone (an external monitor unplugged, or a state file saved
// on another machine) would put the window where it cannot be seen or
// reached, so it is used only if the window's title bar lands on a display.

#ifndef BANDICOOT_WXUI_WINDOW_PLACEMENT_HH
#define BANDICOOT_WXUI_WINDOW_PLACEMENT_HH

#include <wx/gdicmn.h>

class wxWindow;

namespace wxui {

// Moves w to at when its title bar would be on a display there; otherwise,
// or when at is wxDefaultPosition, centres it on its parent. Call once w has
// its size.
void move_or_centre(wxWindow *w, const wxPoint &at);

} // namespace wxui

#endif // BANDICOOT_WXUI_WINDOW_PLACEMENT_HH
