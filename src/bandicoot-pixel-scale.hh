// src/bandicoot-pixel-scale.hh
//
// Sizes given in pixels, on a scaled desktop. On Linux a scaled desktop gives
// X11 programs a whole-number scale (with the DPI to match) and shrinks their
// windows to fit; GTK scales its fonts from the DPI, but anything the program
// sizes in pixels -- line and point widths in the 3D canvas, the toolbar
// icons -- has to be multiplied by the scale itself, or it comes out small.

#ifndef BANDICOOT_PIXEL_SCALE_HH
#define BANDICOOT_PIXEL_SCALE_HH

#if defined(__APPLE__) || defined(__linux__)
// Canvas text is drawn from text textures (bandicoot_make_text_texture and
// bandicoot_gl_bitmap_string in bandicoot_appkit.h), not GLUT's fonts: GLUT's
// are missing on macOS and cannot be scaled on Linux.
#define BANDICOOT_TEXT_TEXTURES 1
#endif

// The desktop's scale, by which a size in pixels is multiplied: Xft.dpi / 96 on
// Linux (2 on a desktop scaled to 125-200%), and never below 1. 1 on macOS, where
// the toolkit and the canvas viewport already work in physical pixels.
double bandicoot_pixel_scale();

// glLineWidth and glPointSize for widths in desktop pixels.
void bandicoot_line_width(float width);
void bandicoot_point_size(float size);

#endif // BANDICOOT_PIXEL_SCALE_HH
