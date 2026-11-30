// src/bandicoot-text-linux.cc
//
// Canvas text on Linux, drawn with Pango and Cairo into textures: the Linux
// counterparts of the macOS functions in bandicoot_appkit.mm, declared in
// bandicoot_appkit.h. GLUT's fonts are fixed bitmaps that cannot follow a
// scaled desktop.

#ifdef __linux__

#include "bandicoot_appkit.h"
#include "bandicoot-pixel-scale.hh"

#include <GL/gl.h>
#include <pango/pangocairo.h>

#include <cmath>
#include <vector>

extern "C" unsigned int bandicoot_make_text_texture(const char *text,
                                                    double point_size,
                                                    int *out_width,
                                                    int *out_height) {
   if (! text || ! *text) return 0;
   if (point_size < 8.0) point_size = 8.0;

   // measured on a scratch surface, then drawn on one of the right size
   cairo_surface_t *probe = cairo_image_surface_create(CAIRO_FORMAT_A8, 1, 1);
   cairo_t *probe_cr = cairo_create(probe);
   PangoLayout *layout = pango_cairo_create_layout(probe_cr);
   // monospaced, so stacked atom labels line up as on macOS
   PangoFontDescription *font = pango_font_description_from_string("Monospace");
   pango_font_description_set_absolute_size(font, point_size * PANGO_SCALE);
   pango_layout_set_font_description(layout, font);
   pango_font_description_free(font);
   pango_layout_set_text(layout, text, -1);
   int lw = 0, lh = 0;
   pango_layout_get_pixel_size(layout, &lw, &lh);
   int w = lw + 8;
   int h = lh + 8;

   GLuint tex = 0;
   cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_A8, w, h);
   if (cairo_surface_status(surface) == CAIRO_STATUS_SUCCESS) {
      cairo_t *cr = cairo_create(surface);
      cairo_move_to(cr, 4, 4);
      pango_cairo_update_layout(cr, layout);
      pango_cairo_show_layout(cr, layout);
      cairo_destroy(cr);
      cairo_surface_flush(surface);

      // white, with the glyph coverage as alpha, for glColor to tint; rows
      // top-down, as the macOS texture's are
      const unsigned char *coverage = cairo_image_surface_get_data(surface);
      int stride = cairo_image_surface_get_stride(surface);
      std::vector<unsigned char> rgba(size_t(w) * size_t(h) * 4, 255);
      for (int y = 0; y < h; y++)
         for (int x = 0; x < w; x++)
            rgba[(size_t(y) * w + x) * 4 + 3] = coverage[y * stride + x];

      glGenTextures(1, &tex);
      glBindTexture(GL_TEXTURE_2D, tex);
      glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
      glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
   }
   cairo_surface_destroy(surface);
   g_object_unref(layout);
   cairo_destroy(probe_cr);
   cairo_surface_destroy(probe);

   if (! tex) return 0;
   if (out_width)  *out_width  = w;
   if (out_height) *out_height = h;
   return tex;
}

extern "C" void bandicoot_free_text_texture(unsigned int tex) {
   if (tex == 0) return;
   GLuint t = tex;
   glDeleteTextures(1, &t);
}

// Text at the current raster position, a fixed size on screen whatever the
// zoom, as GLUT's bitmap fonts were. Callers give the size for a double-density
// macOS screen, where the canvas works in physical pixels; here it is halved
// and then multiplied by the desktop's scale.
extern "C" void bandicoot_gl_bitmap_string(const char *text, double point_size) {
   if (text == NULL || text[0] == '\0') return;

   GLboolean valid = GL_FALSE;
   glGetBooleanv(GL_CURRENT_RASTER_POSITION_VALID, &valid);
   if (! valid) return;

   GLfloat rpos[4] = { 0, 0, 0, 1 };
   glGetFloatv(GL_CURRENT_RASTER_POSITION, rpos);
   GLfloat col[4] = { 1, 1, 1, 1 };
   glGetFloatv(GL_CURRENT_COLOR, col);
   GLint vp[4] = { 0, 0, 0, 0 };
   glGetIntegerv(GL_VIEWPORT, vp);

   int tw = 0, th = 0;
   unsigned int tex = bandicoot_make_text_texture(text, 0.5 * point_size * bandicoot_pixel_scale(),
                                                  &tw, &th);
   if (tex == 0 || tw <= 0 || th <= 0) {
      if (tex) bandicoot_free_text_texture(tex);
      return;
   }

   glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_TEXTURE_BIT |
                GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_TRANSFORM_BIT);
   glMatrixMode(GL_PROJECTION);
   glPushMatrix();
   glLoadIdentity();
   glOrtho(vp[0], vp[0] + vp[2], vp[1], vp[1] + vp[3], -1.0, 1.0);
   glMatrixMode(GL_MODELVIEW);
   glPushMatrix();
   glLoadIdentity();

   glDisable(GL_LIGHTING);
   glDisable(GL_DEPTH_TEST);
   glDisable(GL_FOG);
   glEnable(GL_TEXTURE_2D);
   glEnable(GL_BLEND);
   glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
   glBindTexture(GL_TEXTURE_2D, tex);
   glColor4f(col[0], col[1], col[2], 1.0f);

   float x0 = rpos[0], y0 = rpos[1];
   float x1 = x0 + float(tw), y1 = y0 + float(th);
   // texture rows are top-down
   glBegin(GL_QUADS);
   glTexCoord2f(0.0f, 1.0f); glVertex2f(x0, y0);
   glTexCoord2f(1.0f, 1.0f); glVertex2f(x1, y0);
   glTexCoord2f(1.0f, 0.0f); glVertex2f(x1, y1);
   glTexCoord2f(0.0f, 0.0f); glVertex2f(x0, y1);
   glEnd();

   glMatrixMode(GL_PROJECTION);
   glPopMatrix();
   glMatrixMode(GL_MODELVIEW);
   glPopMatrix();
   glPopAttrib();

   bandicoot_free_text_texture(tex);
}

#endif // __linux__
