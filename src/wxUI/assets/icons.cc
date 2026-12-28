// src/wxUI/assets/icons.cc

#include "wxUI/assets/icons.hh"
#include "wxUI/assets/appearance.hh"
#include "bandicoot-pixel-scale.hh"

#include <wx/ffile.h>
#include <wx/filename.h>
#include <wx/image.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <iostream>
#include <set>
#include <string>

namespace wxui {

namespace {

wxString icon_directory;

// ---- SVG icons in dark appearance
//
// The icons are drawn for a light background. For a dark one, black and dark
// greys become light and colours too deep to see are lightened; the rest stay
// as they are. In a gradient greys are usually shading, and stay too.

// Icons whose dark parts lie on light parts of their own, which show well on
// either background as they are drawn.
const std::set<std::string> kept_as_drawn = {
   "coords-open.svg", "map-open.svg", "mtz-open.svg", "display-active.svg",
   "display-manager.svg", "hh_edit_mode.svg", "hh_assign_to_node.svg",
   "glyco-structures.svg", "kleywegt.svg", "mutate.svg", "mutate-auto-fit.svg",
   "curlew-128-filled.svg"
};

// Icons whose gradient is the drawing itself, not shading on it.
const std::set<std::string> gradient_recoloured = { "clear_labels.svg" };

const char *const dark_default_fill = "#e6e6e6";   // what black becomes

std::string colour_for_dark(int r, int g, int b, bool keep_greys) {
   const int top = std::max({ r, g, b }), bottom = std::min({ r, g, b });
   const double luma = 0.299 * r + 0.587 * g + 0.114 * b;
   if (top - bottom < 24) {
      if (luma < 110.0 && ! keep_greys)
         r = g = b = int(std::lround(230.0 - 0.6 * luma));
   } else {
      const double wanted = 105.0;
      if (luma < wanted) {
         double t = (wanted - luma) / (255.0 - luma);   // towards white
         r = int(std::lround(r + t * (255 - r)));
         g = int(std::lround(g + t * (255 - g)));
         b = int(std::lround(b + t * (255 - b)));
      }
   }
   char hex[8];
   std::snprintf(hex, sizeof(hex), "#%02x%02x%02x", r & 0xff, g & 0xff, b & 0xff);
   return hex;
}

bool is_name_char(char c) {
   return std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_';
}

// The property whose value starts at pos, written either as an attribute or in
// a style; empty if none does.
std::string property_at(const std::string &s, size_t pos) {
   size_t i = pos;
   while (i > 0 && (s[i - 1] == '"' || s[i - 1] == '\'' || s[i - 1] == ' ')) i--;
   if (i == 0 || (s[i - 1] != '=' && s[i - 1] != ':')) return std::string();
   i--;
   while (i > 0 && s[i - 1] == ' ') i--;
   size_t end = i;
   while (i > 0 && is_name_char(s[i - 1])) i--;
   return s.substr(i, end - i);
}

std::string svg_for_dark(const std::string &svg, bool keep_gradient_greys) {

   std::string out;
   out.reserve(svg.size() + 64);
   for (size_t i = 0; i < svg.size(); ) {
      std::string property = svg[i] == '#' ? property_at(svg, i) : std::string();
      if (property == "fill" || property == "stroke" || property == "stop-color") {
         size_t n = 0;
         while (i + 1 + n < svg.size() && std::isxdigit(static_cast<unsigned char>(svg[i + 1 + n]))) n++;
         if (n == 3 || n == 6) {
            unsigned v = unsigned(std::stoul(svg.substr(i + 1, n), nullptr, 16));
            int r = n == 6 ? (v >> 16) & 0xff : ((v >> 8) & 0xf) * 17;
            int g = n == 6 ? (v >> 8) & 0xff  : ((v >> 4) & 0xf) * 17;
            int b = n == 6 ? v & 0xff         : (v & 0xf) * 17;
            out += colour_for_dark(r, g, b, keep_gradient_greys && property == "stop-color");
            i += 1 + n;
            continue;
         }
      }
      out += svg[i++];
   }

   // A shape with no fill of its own is black: a group round the whole drawing
   // gives those the dark counterpart.
   size_t root = out.find("<svg");
   size_t open_end = root == std::string::npos ? root : out.find('>', root);
   size_t close = out.rfind("</svg");
   if (open_end != std::string::npos && close != std::string::npos && close > open_end) {
      out.insert(close, "</g>");
      out.insert(open_end + 1, std::string("<g fill=\"") + dark_default_fill + "\">");
   }
   return out;
}

// An SVG icon that is drawn for the appearance in use at the time.
class SvgIcon : public wxBitmapBundleImpl {
public:
   SvgIcon(const std::string &svg, const wxSize &size, bool recolour, bool keep_gradient_greys)
      : light(wxBitmapBundle::FromSVG(svg.c_str(), size)),
        dark(recolour ? wxBitmapBundle::FromSVG(svg_for_dark(svg, keep_gradient_greys).c_str(), size) : light) {}

   bool is_ok() const { return light.IsOk() && dark.IsOk(); }

   wxSize GetDefaultSize() const override { return light.GetDefaultSize(); }
   wxSize GetPreferredBitmapSizeAtScale(double scale) const override {
      return light.GetPreferredBitmapSizeAtScale(scale);
   }
   wxBitmap GetBitmap(const wxSize &size) override {
      return (dark_appearance() ? dark : light).GetBitmap(size);
   }

private:
   wxBitmapBundle light, dark;
};

wxBitmapBundle svg_icon(const wxString &path, const wxSize &size) {
   wxFFile f(path, "rb");
   std::string svg;
   const std::string name = wxFileName(path).GetFullName().utf8_string();
   const bool recolour = ! kept_as_drawn.count(name);
   const bool keep_gradient_greys = ! gradient_recoloured.count(name);
   if (f.IsOpened()) {
      svg.resize(size_t(f.Length()));
      if (! svg.empty() && f.Read(&svg[0], svg.size()) != svg.size()) svg.clear();
   }
   wxObjectDataPtr<SvgIcon> made(new SvgIcon(svg, size, recolour, keep_gradient_greys));
   if (! made->is_ok()) {
      std::cout << "WARNING:: icon could not be read: " << path.utf8_string() << std::endl;
      return wxBitmapBundle();
   }
   return wxBitmapBundle::FromImpl(made.release());
}

} // namespace

void set_icon_directory(const wxString &dir) {
   icon_directory = dir;
}

wxSize scaled_icon_size(const wxSize &size) {
   double s = bandicoot_pixel_scale();
   return wxSize(int(std::lround(size.x * s)), int(std::lround(size.y * s)));
}

wxBitmapBundle icon(const wxString &file_name, const wxSize &size_in) {

   wxFileName path(icon_directory, file_name);
   if (! path.FileExists()) {
      std::cout << "WARNING:: icon not found: " << path.GetFullPath().utf8_string() << std::endl;
      return wxBitmapBundle();
   }
   wxSize size = scaled_icon_size(size_in);
   if (path.GetExt().Lower() == "svg")
      return svg_icon(path.GetFullPath(), size);

   wxInitAllImageHandlers();
   wxImage image(path.GetFullPath(), wxBITMAP_TYPE_ANY);
   if (! image.IsOk()) {
      std::cout << "WARNING:: icon could not be read: " << path.GetFullPath().utf8_string() << std::endl;
      return wxBitmapBundle();
   }
   // A bitmap image big enough for the double-scale screen gets a copy at
   // each scale; a smaller one is scaled up by the system, as GTK did.
   wxImage one = image.Scale(size.x, size.y, wxIMAGE_QUALITY_HIGH);
   if (image.GetWidth() >= 2 * size.x && image.GetHeight() >= 2 * size.y) {
      wxImage two = image.Scale(2 * size.x, 2 * size.y, wxIMAGE_QUALITY_HIGH);
      return wxBitmapBundle::FromBitmaps(wxBitmap(one), wxBitmap(two));
   }
   return wxBitmapBundle::FromBitmap(wxBitmap(one));
}

} // namespace wxui
