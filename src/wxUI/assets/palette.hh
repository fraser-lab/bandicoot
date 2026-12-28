// src/wxUI/assets/palette.hh
//
// Colours of the custom controls. In light appearance they match Coot 0.9 as
// Bandicoot renders it: where cootrc styles a state, the value comes from
// there; the rest are GTK 2's own defaults, under which a bevel's shadow is its
// face darkened to 70% and its highlight is white. In dark appearance each has
// a counterpart that keeps the same relations between them.

#ifndef BANDICOOT_WXUI_PALETTE_HH
#define BANDICOOT_WXUI_PALETTE_HH

#include "wxUI/assets/appearance.hh"

#include <wx/colour.h>
#include <wx/gdicmn.h>

namespace wxui {
namespace palette {

inline wxColour either(unsigned long light, unsigned long dark) { // 0xRRGGBB
   unsigned long c = dark_appearance() ? dark : light;
   return wxColour((c >> 16) & 0xff, (c >> 8) & 0xff, c & 0xff);
}

inline wxColour face()             { return either(0xdcdcdc, 0x363638); }
inline wxColour face_pressed()     { return either(0xc4c4c4, 0x262628); }
inline wxColour face_hover()       { return either(0xededf5, 0x464650); } // light: cootrc "button"
inline wxColour face_hover_toggle(){ return either(0xebebfa, 0x484858); } // light: cootrc "toggle_button"
inline wxColour face_on()          { return either(0xe6cce6, 0x604660); } // light: cootrc toggle bg[ACTIVE]

inline wxColour text()             { return either(0x000000, 0xe6e6e6); }
inline wxColour text_on()          { return either(0x330000, 0xf6dcf6); } // light: cootrc toggle fg[ACTIVE]
inline wxColour text_disabled()    { return either(0x828282, 0x808080); }
inline wxColour text_error()       { return either(0xff0000, 0xff7066); }

inline wxColour highlight()        { return either(0xffffff, 0x5c5c5e); }
inline wxColour outer_shadow()     { return either(0x000000, 0x141414); }
// GTK 2's shadow for a given face colour
inline wxColour shadow_of(const wxColour &c) {
   return wxColour(c.Red() * 7 / 10, c.Green() * 7 / 10, c.Blue() * 7 / 10);
}
// the sidebar's hovered buttons are drawn with a bluer shadow than the rule gives
inline wxColour toolbar_hover_shadow() { return either(0x8787c9, 0x2c2c4c); }

// lists and trees, set apart from the face so rows stand out from it
inline wxColour list_background()  { return either(0xe8e8e8, 0x2a2a2c); }
// text entries and boxes of text
inline wxColour field()            { return either(0xffffff, 0x1e1e20); }

inline wxColour indicator_ring()   { return either(0x000000, 0xd0d0d0); }
inline wxColour indicator_fill()   { return either(0xffffff, 0x1e1e20); }

// what a disabled control's icon is faded towards
inline unsigned char disabled_icon_brightness() { return dark_appearance() ? 60 : 255; }

} // namespace palette
} // namespace wxui

#endif // BANDICOOT_WXUI_PALETTE_HH
