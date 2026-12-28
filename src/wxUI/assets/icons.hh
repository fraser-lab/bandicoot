// src/wxUI/assets/icons.hh
//
// Icons from Bandicoot's pixmaps directory (SVG or PNG), sized in points and
// kept sharp at any backing scale.

#ifndef BANDICOOT_WXUI_ICONS_HH
#define BANDICOOT_WXUI_ICONS_HH

#include <wx/bmpbndl.h>
#include <wx/string.h>

namespace wxui {

// Where icons are looked up; set once at startup.
void set_icon_directory(const wxString &dir);

// An empty bundle when the file is missing (noted on the terminal). The size is
// multiplied by the desktop's scale where the toolkit does not scale icons
// itself (GTK 2 on a scaled Linux desktop). An SVG icon suits the appearance,
// light or dark, in use when it is drawn; native controls keep the image they
// were given, so they are given the icon again when the appearance changes.
wxBitmapBundle icon(const wxString &file_name, const wxSize &size);

// A size in points as the icons above are made: multiplied by that scale.
wxSize scaled_icon_size(const wxSize &size);

} // namespace wxui

#endif // BANDICOOT_WXUI_ICONS_HH
