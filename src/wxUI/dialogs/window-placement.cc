// src/wxUI/dialogs/window-placement.cc

#include "wxUI/dialogs/window-placement.hh"

#include <wx/display.h>
#include <wx/toplevel.h>
#include <wx/window.h>

#include <algorithm>

namespace wxui {

namespace {

// The title bar's whole height must be inside a display's usable area (not
// under a menu bar or dock), and enough of its width to grab it.
bool title_bar_on_a_display(wxWindow *w, const wxPoint &at) {
   int width = w->GetSize().x;
   wxRect title_bar(at, wxSize(std::max(width, 1), w->FromDIP(24)));
   int grab = std::min(std::max(width, 1), w->FromDIP(48));
   for (unsigned int i = 0; i < wxDisplay::GetCount(); i++) {
      wxRect visible = title_bar.Intersect(wxDisplay(i).GetClientArea());
      if (visible.height == title_bar.height && visible.width >= grab) return true;
   }
   return false;
}

} // namespace

void move_or_centre(wxWindow *w, const wxPoint &at) {
   if (at != wxDefaultPosition && title_bar_on_a_display(w, at)) {
      w->Move(at);
   } else {
      w->CentreOnParent();
   }
}

} // namespace wxui
