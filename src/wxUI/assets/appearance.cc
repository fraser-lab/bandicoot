// src/wxUI/assets/appearance.cc

#include "wxUI/assets/appearance.hh"
#include "wxUI/assets/palette.hh"

#include <wx/app.h>
#include <wx/event.h>
#include <wx/settings.h>
#include <wx/window.h>

#include <vector>

namespace wxui {

namespace {

// Held rather than asked for each time, so that all of a window is drawn in
// one appearance.
bool dark = false;
bool known = false;

struct Colours {
   std::vector<wxColour> backgrounds, texts;
};

// the palette's colours that windows are given to keep
Colours current_colours() {
   return { { palette::face(), palette::list_background(), palette::field() },
            { palette::text(), palette::text_on() } };
}

int index_of(const std::vector<wxColour> &v, const wxColour &c) {
   for (size_t i = 0; i < v.size(); i++)
      if (v[i] == c) return int(i);
   return -1;
}

void recolour(wxWindow *w, const Colours &from, const Colours &to) {

   int bg = w->UseBackgroundColour() ? index_of(from.backgrounds, w->GetBackgroundColour()) : -1;
   // a window with a background from outside the palette keeps the text colour
   // chosen for it
   bool own_background = w->UseBackgroundColour() && bg < 0;
   int fg = w->UseForegroundColour() && ! own_background
          ? index_of(from.texts, w->GetForegroundColour()) : -1;
   if (bg >= 0) w->SetBackgroundColour(to.backgrounds[bg]);
   if (fg >= 0) w->SetForegroundColour(to.texts[fg]);
   w->Refresh();
   for (wxWindow *c : w->GetChildren()) recolour(c, from, to);
}

class AppearanceFilter : public wxEventFilter {
public:
   explicit AppearanceFilter(std::function<void()> f) : on_change(std::move(f)) {
      wxEvtHandler::AddFilter(this);
   }
   ~AppearanceFilter() override { wxEvtHandler::RemoveFilter(this); }

   int FilterEvent(wxEvent &e) override {
      // every window is told of a change; the first one is enough
      if (e.GetEventType() == wxEVT_SYS_COLOUR_CHANGED && ! pending && wxTheApp) {
         pending = true;
         wxTheApp->CallAfter([this]() { update(); });
      }
      return Event_Skip;
   }

private:
   std::function<void()> on_change;
   bool pending = false;

   void update() {
      pending = false;
      bool now = wxSystemSettings::GetAppearance().IsDark();
      if (now == dark_appearance()) return;
      Colours from = current_colours();
      dark = now;
      Colours to = current_colours();
      for (wxWindow *w : wxTopLevelWindows) recolour(w, from, to);
      if (on_change) on_change();
   }
};

} // namespace

bool dark_appearance() {
   if (! known) {
      dark = wxSystemSettings::GetAppearance().IsDark();
      known = true;
   }
   return dark;
}

void follow_appearance(std::function<void()> on_change) {
   dark_appearance();
   static AppearanceFilter filter(std::move(on_change));
}

} // namespace wxui
