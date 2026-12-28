// src/wxUI/assets/appearance.hh
//
// Light and dark appearance: which one the desktop is using, and keeping open
// windows in step when it changes.

#ifndef BANDICOOT_WXUI_APPEARANCE_HH
#define BANDICOOT_WXUI_APPEARANCE_HH

#include <functional>

namespace wxui {

bool dark_appearance();

// Starts following the desktop's appearance; called once, at startup. Open
// windows are recoloured on a change, then on_change is called for whatever
// holds colours or images of its own.
void follow_appearance(std::function<void()> on_change);

} // namespace wxui

#endif // BANDICOOT_WXUI_APPEARANCE_HH
