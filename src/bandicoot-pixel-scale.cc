// src/bandicoot-pixel-scale.cc

#include "bandicoot-pixel-scale.hh"

#ifdef __APPLE__
#include <OpenGL/gl.h>
#else
#ifdef _WIN32
#include <windows.h>
#endif
#include <GL/gl.h>
#endif

#ifdef __linux__
#include <gdk/gdk.h>
#endif

double bandicoot_pixel_scale() {
#ifdef __linux__
   // GTK keeps the screen resolution in step with the desktop's Xft.dpi
   GdkScreen *screen = gdk_screen_get_default();
   double dpi = screen ? gdk_screen_get_resolution(screen) : -1.0;
   return dpi > 96.0 ? dpi / 96.0 : 1.0;
#else
   return 1.0;
#endif
}

void bandicoot_line_width(float width) {
   glLineWidth(width * float(bandicoot_pixel_scale()));
}

void bandicoot_point_size(float size) {
   glPointSize(size * float(bandicoot_pixel_scale()));
}
