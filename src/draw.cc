
#ifdef USE_PYTHON
#include <Python.h>
#endif // USE_PYTHON

#include "globjects.h"
#include "bandicoot-pixel-scale.hh"
#include "trackball.h"
#include "graphics-info.h"

#include "draw.hh"

#ifdef __APPLE__
#include "bandicoot_appkit.h" // bandicoot_top_overlay_height() - HUD safe area
#endif

#ifdef WINDOWS_MINGW
// in windows we need these for some newer openGL functions
#include <GL/glext.h>
#endif // WINDOWS_MINGW
// #define GRAPHICS_TESTING

#ifdef BANDICOOT_UI_WX
#include "wxUI/main/surface.hh"

// The wx build has one GL surface, so side-by-side stereo draws both images
// into it, one per half; the core sees a surface half as wide (see
// bandicoot_core_gl_resize). 0 outside a side-by-side pass, 1 the left half,
// 2 the right half.
static int sbs_half = 0;

// Exchange the two eyes' images.
static bool stereo_swap_eyes = false;

// Parity (0 or 1) of the GL rows, counted from the bottom of the surface, that
// fall on even rows of the monitor counted from its top. Row-interleaved
// displays assign eyes by physical row, so the stencil pattern follows the
// surface's position on the monitor.
static int zalman_even_row_parity = 0;

bool stereo_swap_eyes_state() { return stereo_swap_eyes; }
void set_stereo_swap_eyes(bool state) { stereo_swap_eyes = state; }
void set_zalman_even_row_parity(int parity) { zalman_even_row_parity = parity & 1; }
#endif // BANDICOOT_UI_WX


void
stereo_projection_setup_maybe(GtkWidget *widget, short int in_stereo_flag) {

   bool do_first  = false;
   bool do_second = false;

#ifdef BANDICOOT_UI_WX
   if (graphics_info_t::display_mode_use_secondary_p() && sbs_half != 0) {
      bool left_half = (sbs_half == 1);
      if (stereo_swap_eyes) left_half = ! left_half;
      do_first  = left_half;
      do_second = ! left_half;
   }
#else
   if (graphics_info_t::display_mode_use_secondary_p()) {
      if (widget == graphics_info_t::glarea_2) {
	 do_second = true;
      } else {
	 do_first = true;
      }
   }
#endif

   if (in_stereo_flag == IN_STEREO_HARDWARE_STEREO) {
      if (graphics_info_t::which_eye == graphics_info_t::LEFT_EYE)
         do_second = true;
      if (graphics_info_t::which_eye == graphics_info_t::RIGHT_EYE)
         do_first = true;
   }

   if (false)
      std::cout << "debug:: stereo_projection_setup_maybe() in_stereo_flag "
                << in_stereo_flag << " vs "
                << IN_STEREO_SIDE_BY_SIDE_LEFT << " "
                << IN_STEREO_SIDE_BY_SIDE_RIGHT << " "
                << "do first and second " << do_first << " " << do_second << std::endl;

   if (do_first || do_second) {

      if (graphics_info_t::stereo_style_2010) {

         float skew_factor = 0.05 * graphics_info_t::hardware_stereo_angle_factor;
         float view_skew_matrix[16];

         // identity matrices first
         for(unsigned int ii=0; ii<16; ii++) view_skew_matrix[ii]   = 0.0;
         for(unsigned int ii=0; ii<4;  ii++) view_skew_matrix[ii*5] = 1.0;

         if (do_first) {
            view_skew_matrix[8] = skew_factor; // 8 because this is the transpose
            glMultMatrixf(view_skew_matrix);
            glTranslatef(-0.1, 0.0, 0.0); // maybe needs more, reversed sign
         } else {
            view_skew_matrix[8] = -skew_factor;
            glMultMatrixf(view_skew_matrix);
            glTranslatef(0.1, 0.0, 0.0);
         }

      } else {
         float skew_factor = 0.05 * graphics_info_t::hardware_stereo_angle_factor;
         float view_skew_matrix[16];

         // identity matrices first
         for(unsigned int ii=0; ii<16; ii++) view_skew_matrix[ii]   = 0.0;
         for(unsigned int ii=0; ii<4;  ii++) view_skew_matrix[ii*5] = 1.0;
         float trans_fac = 0.038;

         if (graphics_info_t::display_mode == coot::SIDE_BY_SIDE_STEREO_WALL_EYE) {
            if (do_first) {
               view_skew_matrix[8] = -skew_factor; // 8 because this is the transpose
               glMultMatrixf(view_skew_matrix);
               glTranslatef(-trans_fac, 0.0, 0.0);
            } else {
               view_skew_matrix[8] = skew_factor;
               glMultMatrixf(view_skew_matrix);
               glTranslatef(trans_fac, 0.0, 0.0);
            }
         }

         if (graphics_info_t::display_mode == coot::SIDE_BY_SIDE_STEREO) {
            if (do_first) {
               view_skew_matrix[8] = skew_factor; // 8 because this is the transpose
               glMultMatrixf(view_skew_matrix);
               glTranslatef(trans_fac, 0.0, 0.0);
            } else {
               view_skew_matrix[8] = -skew_factor;
               glMultMatrixf(view_skew_matrix);
               glTranslatef(-trans_fac, 0.0, 0.0);
            }
         }

         if (graphics_info_t::display_mode == coot::HARDWARE_STEREO_MODE) {
            if (do_first) {
               view_skew_matrix[8] = skew_factor; // 8 because this is the transpose
               glMultMatrixf(view_skew_matrix);
               glTranslatef(trans_fac, 0.0, 0.0);
            } else {
               view_skew_matrix[8] = -skew_factor;
               glMultMatrixf(view_skew_matrix);
               glTranslatef(-trans_fac, 0.0, 0.0);
            }
         }
      }
   }
}

// The projection for one image: returns the far clipping distance (fog uses it).
static GLdouble
set_view_projection(GtkWidget *widget, short int stereo_mode, float aspect_ratio) {

   glMatrixMode(GL_PROJECTION);
   glLoadIdentity();

   stereo_projection_setup_maybe(widget, stereo_mode);

   // 	 glOrtho(GLdouble left,   GLdouble right,
   //                 GLdouble bottom, GLdouble top,
   //                 GLdouble near,   GLdouble far);

   GLdouble near_scale = 0.1;

   GLdouble near = -near_scale*graphics_info_t::zoom * (graphics_info_t::clipping_front*-0.1 + 1.0);
   GLdouble far  =        0.30*graphics_info_t::zoom * (graphics_info_t::clipping_back* -0.1 + 1.0);

   glOrtho(-0.3*graphics_info_t::zoom*aspect_ratio, 0.3*graphics_info_t::zoom*aspect_ratio,
           -0.3*graphics_info_t::zoom,  0.3*graphics_info_t::zoom,
           near, far);
   return far;
}

// The model-view matrix for the current view; m is set to the scene rotation.
static void
set_view_modelview(GL_matrix &m) {

   glMatrixMode(GL_MODELVIEW);
   glLoadIdentity();

   // Scene Rotation
   m.from_quaternion(graphics_info_t::quat); // consider a constructor.
   glMultMatrixf(m.get());

   // Translate the scene to the the view centre
   // i.e. the screenrotation center is at (X(), Y(), Z())
   //
   glTranslatef(-graphics_info_t::RotationCentre_x(),
                -graphics_info_t::RotationCentre_y(),
                -graphics_info_t::RotationCentre_z());
}

#ifdef BANDICOOT_UI_WX
// Atom picking unprojects through the GL state left by the last frame. After
// a stereo frame that state belongs to one eye, so it is set again for the
// view the user aims at: the mid-point view for Zalman, and for side-by-side
// the image in the half that was clicked (half is 1 or 2), with that half's
// viewport at the origin because the pointer is given relative to the half.
void
stereo_set_pick_view(int half) {

   GtkWidget *widget = graphics_info_t::glarea;
   if (! widget) return;
   if (! graphics_info_t::make_current_gl_context(widget)) return;

   int w = 0, h = 0;
   bandicoot_wx_surface_pixel_size(&w, &h);
   if (w <= 0 || h <= 0) return;

   short int stereo_mode = IN_STEREO_MONO;
   if (graphics_info_t::display_mode_use_secondary_p()) {
      int wl = w / 2;
      bandicoot_wx_surface_set_viewport(0, 0, (half == 2) ? (w - wl) : wl, h);
      sbs_half = (half == 2) ? 2 : 1;
      stereo_mode = (half == 2) ? IN_STEREO_SIDE_BY_SIDE_RIGHT : IN_STEREO_SIDE_BY_SIDE_LEFT;
   } else {
      bandicoot_wx_surface_set_viewport(0, 0, w, h);
   }
   float aspect_ratio = float(widget->allocation.width)/float(widget->allocation.height);
   set_view_projection(widget, stereo_mode, aspect_ratio);
   GL_matrix m;
   set_view_modelview(m);
   sbs_half = 0;
}

// Both images of side-by-side stereo, each in its half of the surface.
static gint
draw_side_by_side_in_one_surface(GtkWidget *widget, GdkEventExpose *event) {

   int w = 0, h = 0;
   bandicoot_wx_surface_pixel_size(&w, &h);
   if (w <= 0 || h <= 0) return TRUE;
   if (! graphics_info_t::make_current_gl_context(widget)) return TRUE;

   int wl = w / 2;
   int wr = w - wl;

   // each half clears and draws only itself; the left pass leaves the swap
   // to the right pass (see draw_mono)
   sbs_half = 1;
   bandicoot_wx_surface_set_viewport(0, 0, wl, h);
   bandicoot_wx_surface_set_scissor(true, 0, 0, wl, h);
   draw_mono(widget, event, IN_STEREO_SIDE_BY_SIDE_LEFT);

   sbs_half = 2;
   bandicoot_wx_surface_set_viewport(wl, 0, wr, h);
   bandicoot_wx_surface_set_scissor(true, wl, 0, wr, h);
   draw_mono(widget, event, IN_STEREO_SIDE_BY_SIDE_RIGHT);

   bandicoot_wx_surface_set_scissor(false);
   sbs_half = 0;

   stereo_set_pick_view(1);
   return TRUE;
}
#endif // BANDICOOT_UI_WX

gint
draw_mono(GtkWidget *widget, GdkEventExpose *event, short int stereo_mode) {

   // std::cout << "draw_mono() with widget " << widget << std::endl;

   if ((event-1) != 0) { 
      /* Draw only last expose. */
      if (event->count > 0) {
	 //       cout << "event->count is " << event->count << endl;
	 //       cout << "chucking an event" << endl;
	 return TRUE;
      }
   }

   // graphics_info_t info;          // static members
   // Those two classes should be rationalised.

   if (graphics_info_t::GetFPSFlag()) {
      graphics_info_t::ShowFPS();
   }

   // GLCONTEXT
   int gl_context = GL_CONTEXT_MAIN;
#ifndef BANDICOOT_UI_WX
   // the wx build draws both side-by-side images with its one context
   if (stereo_mode == IN_STEREO_SIDE_BY_SIDE_RIGHT)
      gl_context = GL_CONTEXT_SECONDARY;
#endif

   gl_context_info_t gl_info(graphics_info_t::glarea, graphics_info_t::glarea_2);

   bool is_bb = graphics_info_t::background_is_black_p();
   
// void glDepthRange(GLclampd near, GLclampd far); Defines an encoding
// for z coordinates that's performed during the viewport
// transformation. The near and far values represent adjustments to the
// minimum and maximum values that can be stored in the depth buffer. By
// default, they're 0.0 and 1.0, respectively, which work for most
// applications. These parameters are clamped to lie within [0,1].
   
   /* OpenGL functions can be called only if make_current returns true */
   if (graphics_info_t::make_current_gl_context(widget)) {

      float aspect_ratio = float (widget->allocation.width)/
	 float (widget->allocation.height);

      if (graphics_info_t::display_mode == coot::DTI_SIDE_BY_SIDE_STEREO) {
	 aspect_ratio *= 2.0; // DTI side by side stereo mode
      } 

      // Clear the scene
      // 
      // BL says:: another hack!? FIXME
      // dont clear when we want to draw the 2 Zalman views
      
      if (stereo_mode != IN_STEREO_ZALMAN_LEFT)
      	glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);


      // From Bernhard

      // do these need to be here every frame?
      glEnable (GL_FOG);
      glFogi(GL_FOG_MODE, GL_LINEAR);
      glFogf(GL_FOG_START, -20.0);
      glFogf(GL_FOG_END, 20.0);
      glDepthFunc (GL_LESS);
      glFogfv(GL_FOG_COLOR, graphics_info_t::background_colour);
      glEnable(GL_DEPTH_TEST);

      // BL:: this is code for Zalman monitor. Maybe can be somewhere else!?
      // Zalman works here?! but crap lighting!?
      if (stereo_mode == IN_STEREO_ZALMAN_RIGHT) {
	// draws one Zalman lines
	glEnable(GL_STENCIL_TEST);
	glStencilFunc(GL_EQUAL, 1, 1);
	glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
	glEnable(GL_STENCIL_TEST);

	/* red triangle for testing*/
	//glColor3ub(200, 0, 0);
	//glBegin(GL_POLYGON);
	//glVertex3i(-4, -4, 0);
	//glVertex3i(4, -4, 0);
	//glVertex3i(0, 4, 0);
	//glEnd();

	//glDisable(GL_STENCIL_TEST);
      }

      if (stereo_mode == IN_STEREO_ZALMAN_LEFT) {
	// draws the other Zalman lines
	glStencilFunc(GL_EQUAL, 0, 1);
	glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
	glEnable(GL_STENCIL_TEST);
	/* green square for testing */
	//glColor3ub(0, 200, 0);
	//glBegin(GL_POLYGON);
	//glVertex3i(3, 3, 0);
	//glVertex3i(-3, 3, 0);
	//glVertex3i(-3, -3, 0);
	//glVertex3i(3, -3, 0);
	//glEnd();
      }


      GLdouble far = set_view_projection(widget, stereo_mode, aspect_ratio);

      if (graphics_info_t::esoteric_depth_cue_flag) {
	 glFogf(GL_FOG_START,  0.0f);
	 glFogf(GL_FOG_END, far);
      } else {
	 glFogf(GL_FOG_COORD_SRC, GL_FRAGMENT_DEPTH);
	 glFogf(GL_FOG_DENSITY, 1.0);
	 GLdouble fog_start = 0;
	 GLdouble fog_end =  far;
	 glFogf(GL_FOG_START,  fog_start);
	 glFogf(GL_FOG_END,    fog_end);
	 // std::cout << "GL_FOG_START " << fog_start << " with far  " << far  << std::endl;
	 // std::cout << "GL_FOG_END "   << fog_end   << " with near " << near << std::endl;
      }

      if (false) { // try/test clipping
	 // I don't understand what I need to do
	 GLdouble plane[] = { 0.0, 0.0, -1.0, -2.0};
	 glEnable(GL_CLIP_PLANE0);
	 glClipPlane(GL_CLIP_PLANE0, plane);
	 glPopMatrix();
      }

      GL_matrix m;
      set_view_modelview(m);

      draw_molecular_triangles(widget);

      if (false) { // try/test clipping
	 // This does indeed clip the model, but it's in world coordinates,
	 // not eye coordinates
	 GLdouble plane[] = { 0.0, 0.0, -1.0, -2.0};
	 glEnable(GL_CLIP_PLANE0);
	 glClipPlane(GL_CLIP_PLANE0, plane);
	 glPopMatrix();
      }

      if (! graphics_info_t::esoteric_depth_cue_flag) {
	 coot::Cartesian front = unproject(0.0);
	 coot::Cartesian back  = unproject(1.0);
	 coot::Cartesian front_to_back = back - front;
	 coot::Cartesian fbs = front_to_back.by_scalar(-0.2);
	 // glTranslatef(fbs.x(), fbs.y(), fbs.z());
      }

      if (true) {
	 glPushMatrix();
	 glLoadIdentity(); // this doesn't seem to have an effect on mol-triangles lighting
	 GLfloat  light_0_position[] = {  0.7,   0.0,   0.7, 0.0}; // 1 is positional, 0 is directional
	 GLfloat  light_1_position[] = { -0.3,   0.2,   1.0, 0.0};
	 GLfloat  light_2_position[] = {  0.7,  -0.7,  21.0, 0.0};
	 GLfloat  light_3_position[] = {  0.7,  -0.7,  21.0, 0.0};
	 GLfloat  light_4_position[] = {  0.7,   0.7, -21.0, 0.0};
	 GLfloat  light_5_position[] = { -0.7,   0.7,  21.0, 0.0};

	 glLightfv(GL_LIGHT0, GL_POSITION, light_0_position);
	 glLightfv(GL_LIGHT1, GL_POSITION, light_1_position);
	 glLightfv(GL_LIGHT2, GL_POSITION, light_2_position);

	 glLightfv(GL_LIGHT3, GL_POSITION, light_3_position);
	 glLightfv(GL_LIGHT4, GL_POSITION, light_4_position);
	 glLightfv(GL_LIGHT5, GL_POSITION, light_5_position);

	 glLightf(GL_LIGHT0, GL_LINEAR_ATTENUATION,    0.0);
	 glLightf(GL_LIGHT0, GL_QUADRATIC_ATTENUATION, 0.0);
	 glLightf(GL_LIGHT1, GL_LINEAR_ATTENUATION,    0.0);
	 glLightf(GL_LIGHT1, GL_QUADRATIC_ATTENUATION, 0.0);
	 glLightf(GL_LIGHT2, GL_LINEAR_ATTENUATION,    0.0);
	 glLightf(GL_LIGHT2, GL_QUADRATIC_ATTENUATION, 0.0);

	 glLightf(GL_LIGHT3, GL_LINEAR_ATTENUATION,    0.0);
	 glLightf(GL_LIGHT3, GL_QUADRATIC_ATTENUATION, 0.0);
	 glLightf(GL_LIGHT4, GL_LINEAR_ATTENUATION,    0.0);
	 glLightf(GL_LIGHT4, GL_QUADRATIC_ATTENUATION, 0.0);
	 glLightf(GL_LIGHT5, GL_LINEAR_ATTENUATION,    0.0);
	 glLightf(GL_LIGHT5, GL_QUADRATIC_ATTENUATION, 0.0);

// 	 GLfloat light_ambient[] =  { 0.1, 0.1, 0.1, 1.0 };
// 	 GLfloat light_diffuse[] =  { 1.0, 1.0, 1.0, 1.0 };
// 	 GLfloat light_specular[] = { 1.0, 1.0, 1.0, 1.0 };
	 
// 	 glLightfv(GL_LIGHT0, GL_AMBIENT, light_ambient);
// 	 glLightfv(GL_LIGHT0, GL_DIFFUSE, light_diffuse);
// 	 glLightfv(GL_LIGHT0, GL_SPECULAR, light_specular);

// 	 glLightfv(GL_LIGHT1, GL_AMBIENT, light_ambient);
// 	 glLightfv(GL_LIGHT1, GL_DIFFUSE, light_diffuse);
// 	 glLightfv(GL_LIGHT1, GL_SPECULAR, light_specular);

	 glPopMatrix();
      }

      glMatrixMode(GL_MODELVIEW);

      // do we need to turn on the lighting?
      int n_display_list_objects = 0;

      for (int ii=graphics_info_t::n_molecules()-1; ii>=0; ii--) {

	 // Molecule stuff
	 //
	 // turning off cis-peptides goes hand in hand with turning off atom disks in
	 // display_bonds(). We don't want to see them - they confuse the view
	 bool dcp =  graphics_info_t::draw_cis_peptide_markups;
	 if (graphics_info_t::moving_atoms_displayed_p())
	    dcp = false;
	 graphics_info_t::molecules[ii].draw_molecule(graphics_info_t::draw_zero_occ_spots_flag, is_bb, dcp);

	 //
	 graphics_info_t::molecules[ii].draw_dipoles();

	 // draw display list objects
         if (true) {
	    if (graphics_info_t::molecules[ii].has_display_list_objects()) {
	       glEnable(GL_LIGHTING);
	       glEnable(GL_LIGHT0);
	       glEnable(GL_LIGHT1);
	       // glDisable(GL_LIGHT2);
               n_display_list_objects += graphics_info_t::molecules[ii].draw_display_list_objects(gl_context);
	       glDisable(GL_LIGHTING);
	    }
	 }
	 
	 if (graphics_info_t::molecules[ii].draw_animated_ligand_interactions_flag) { 
	    glEnable(GL_LIGHTING);
	    glEnable(GL_LIGHT0);
	    glEnable(GL_LIGHT1);
	    glDisable(GL_LIGHT2);
	    graphics_info_t::molecules[ii].draw_animated_ligand_interactions(gl_info, graphics_info_t::time_holder_for_ligand_interactions);
	    glDisable(GL_LIGHTING);
	 }

	 // draw anisotropic atoms maybe
	 graphics_info_t::molecules[ii].draw_anisotropic_atoms();

	 // We need to (also) pass whether we are drawing the first or
	 // secondary window, so that, when display lists are being
	 // used we use the correct part of theMapContours.
	 //
         // BL says:: bad hack FIXME
#ifdef BANDICOOT_UI_WX
         // one context, so one set of map display lists, whichever image
         if (true) {
#else
         if (stereo_mode == IN_STEREO_ZALMAN_LEFT || stereo_mode == IN_STEREO_ZALMAN_RIGHT) {
#endif
	    graphics_info_t::molecules[ii].draw_density_map(graphics_info_t::display_lists_for_maps_flag,
							    0);
         } else {
	    graphics_info_t::molecules[ii].draw_density_map(graphics_info_t::display_lists_for_maps_flag,
							    stereo_mode);
         }

	 // Turn the light(s) on and after off, if needed.
	 // 
	 graphics_info_t::molecules[ii].draw_surface();

	 // extra restraints - thin blue lines or some such
	 graphics_info_t::molecules[ii].draw_extra_restraints_representation();

	 // Label the atoms in the atoms label list.
	 //
	 graphics_info_t::molecules[ii].draw_atom_labels(graphics_info_t::brief_atom_labels_flag,
                                                         graphics_info_t::seg_ids_in_atom_labels_flag);

	 // Draw the dotted atoms:
	 graphics_info_t::molecules[ii].draw_dots();

	 // Draw Unit cell maybe.
	 graphics_info_t::molecules[ii].draw_coord_unit_cell(graphics_info_t::cell_colour);

	 // Draw Map unit cell maybe;
	 graphics_info_t::molecules[ii].draw_map_unit_cell(graphics_info_t::cell_colour);

	 //
	 graphics_info_t::molecules[ii].draw_skeleton(is_bb);
      }

      // atom pull restraint
      graphics_info_t::draw_atom_pull_restraint();

      // and the pull restraint neighbour displacement radius (maybe)
      graphics_info_t::draw_pull_restraint_neighbour_displacement_max_radius_circle();

      // regularize object 
      graphics_info_t::draw_moving_atoms_graphics_object(is_bb);

      // restraints for regularize/moving atoms object
      graphics_info_t::draw_moving_atoms_restraints_graphics_object();

      // environment object
      graphics_info_t::draw_environment_graphics_object();

      // flash the picked intermediate atom (Erik-mode)
      graphics_info_t::picked_intermediate_atom_graphics_object();

      //
      graphics_info_t::draw_baton_object();

      //
      graphics_info_t::draw_geometry_objects(); // angles and distances

      // pointer distances
      graphics_info_t::draw_pointer_distances_objects();

      // lsq atom blobs
      if (graphics_info_t::lsq_plane_atom_positions->size() > 0) {
         graphics_info_t g;
         g.render_lsq_plane_atoms();
      }

      // ligand flash bond
      graphics_info_t::draw_chi_angles_flash_bond();
	 
      // draw reference object, which sits at the model origin.
      //
      if (graphics_info_t::show_origin_marker_flag) { 
         bandicoot_line_width(1.0);
         glColor3f(0.8,0.8,0.8);
	      myWireCube (0.6);
      }

      graphics_info_t::draw_generic_objects();
      graphics_info_t::draw_generic_text();

      // Put a wirecube at the rotation centre.
      //
      glPushMatrix();
      glTranslatef(graphics_info_t::RotationCentre_x(),
		   graphics_info_t::RotationCentre_y(),
		   graphics_info_t::RotationCentre_z());

      draw_axes(m);

      graphics_info_t::graphics_ligand_view();

      glScalef (graphics_info_t::rotation_centre_cube_size, 
		graphics_info_t::rotation_centre_cube_size, 
		graphics_info_t::rotation_centre_cube_size);
	 
      if (! graphics_info_t::smooth_scroll_on) { 
	 bandicoot_line_width(2.0);
	 glColor3f(0.8,0.6,0.7);
	 myWireCube (1.0);
      }

      // Now we have finished displaying our annotation objects and
      // making transformations, lets put the matrix back how it used
      // to be.
      glPopMatrix();

      // Note that is important to leave with the modelling and
      // view matrices that are the same as those that were when
      // the molecule was drawn.  Atom picking depends on this.

      // Transparent density maps
      // 
      for (int ii=graphics_info_t::n_molecules()-1; ii>=0; ii--) {
	 if (graphics_info_t::is_valid_map_molecule(ii)) {
	    // enable lighting internal to this function
	    bool do_flat =
	       graphics_info_t::do_flat_shading_for_solid_density_surface;
	    graphics_info_t::molecules[ii].draw_solid_density_surface(do_flat);
	 }
      }

      //
      draw_crosshairs_maybe();

      //
      display_density_level_maybe();

      // BL says:: not sure if we dont need to do this for 2nd Zalman view
      bool swap_now = (stereo_mode != IN_STEREO_HARDWARE_STEREO && stereo_mode != IN_STEREO_ZALMAN_RIGHT);
#ifdef BANDICOOT_UI_WX
      if (stereo_mode == IN_STEREO_SIDE_BY_SIDE_LEFT) swap_now = false;
#endif
      if (swap_now) {
         /* Swap backbuffer to front */
#ifdef BANDICOOT_UI_WX
         bandicoot_wx_surface_swap_buffers();
#else
         GdkGLDrawable *gldrawable = gtk_widget_get_gl_drawable (widget);
         if (gdk_gl_drawable_is_double_buffered (gldrawable)) {
            gdk_gl_drawable_swap_buffers (gldrawable);
         } else {
            glFlush ();
         }
#endif
         graphics_info_t::Increment_Frames();
      }


      if (graphics_info_t::display_mode == coot::ZALMAN_STEREO)
	 glDisable(GL_STENCIL_TEST);

      // show_lighting();

   } // gtkgl make area current test


   gdkglext_finish_frame(widget);
   return TRUE;
}

void draw_molecular_triangles(GtkWidget *widget) {

#ifdef USE_MOLECULES_TO_TRIANGLES
#ifdef HAVE_CXX11

      // Martin's triangular molecules
      //
      // centre of the screen
      FCXXCoord pos(graphics_info_t::RotationCentre_x(),
		    graphics_info_t::RotationCentre_y(),
		    graphics_info_t::RotationCentre_z());
      // where is the eye?  That's what we want.
      // front plane is at z=0;
      coot::Cartesian tp_1_cart = unproject_xyz(widget->allocation.width/2,
						widget->allocation.height/2, 1);
      FCXXCoord tp_1(tp_1_cart.x(), tp_1_cart.y(), tp_1_cart.z());
      FCXXCoord diff = tp_1 - pos;
      FCXXCoord eye_pos = pos + diff * 5.0;
      // std::cout << "eye_pos: " << eye_pos << "\n";
      // coot::Cartesian eye_cart = pos + 20 * diff;
      // FCXXCoord eye_pos(eye_cart.x(), eye_cart.y(), eye_cart.z());
      if (graphics_info_t::mol_tri_scene_setup) {
         if (graphics_info_t::mol_tri_renderer) {

	    //Can retrieve reference to the light if so preferred
	    // This doesn't move the lights
	    // FCXXCoord random_trans(50.0 * coot::util::random()/float(RAND_MAX),
	    //                        50.0 * coot::util::random()/float(RAND_MAX),
	    //                        50.0 * coot::util::random()/float(RAND_MAX));
	    FCXXCoord light_pos = pos + diff * 10; //  + random_trans;
	    FCXXCoord neg_light_pos = pos + diff * 10; // - random_trans;

            graphics_info_t::mol_tri_scene_setup->getLight(0)->setTranslation(light_pos);
            graphics_info_t::mol_tri_scene_setup->getLight(1)->setTranslation(neg_light_pos);

	    for (int ii=graphics_info_t::n_molecules()-1; ii>=0; ii--) {
	       if (graphics_info_t::is_valid_model_molecule(ii)) {
	          if (graphics_info_t::molecules[ii].draw_it) {
	             if (graphics_info_t::molecules[ii].molrepinsts.size()) {
                        // molrepinsts get added to mol_tri_scene_setup when then are made
                        // turns on glLighting.
                        graphics_info_t::mol_tri_scene_setup->renderWithRendererFromViewpoint(graphics_info_t::mol_tri_renderer, eye_pos);
		     }
		  }
	       }
	    }
	    glDisable(GL_LIGHTING);
	 }
      }
#endif // CXX11
#endif // USE_MOLECULES_TO_TRIANGLES

}

void gdkglext_finish_frame(GtkWidget *widget) {

   // should not even be called by GTK.
#ifndef BANDICOOT_UI_WX
  GdkGLDrawable *gldrawable = gtk_widget_get_gl_drawable (widget);
  gdk_gl_drawable_gl_end (gldrawable);
#endif

}


void
display_density_level_maybe() {

   if (graphics_info_t::display_density_level_on_screen == 1) {
      if (graphics_info_t::display_density_level_this_image == 1) {

	 //	 std::cout << "DEBUG:: screen label: "
	 // << graphics_info_t::display_density_level_screen_string
	 // << std::endl;
	 
	 bool is_bb = graphics_info_t::background_is_black_p();

	 GLfloat white[3] = {1.0, 1.0, 1.0};
	 GLfloat black[3] = {0.0, 0.0, 0.0};

	 if (is_bb)
	    glColor3fv(white);
	 else 
	    glColor3fv(black);

	 glPushMatrix();
	 glLoadIdentity();

 	 glMatrixMode(GL_PROJECTION);
	 glPushMatrix();
 	 glLoadIdentity();

	 // Disable the fog so that the density level text will not
	 // change intensity in a zoom-dependent way:
	 glPushAttrib(GL_ENABLE_BIT);
	 glDisable(GL_FOG);

	 // The readout is pinned near the top edge of the GL surface (NDC spans
	 // [-1,1], so 0.95 is 2.5% down from the top).
	 double y_hud = 0.95;

#ifdef __APPLE__
	 // BANDICOOT (GitHub #14): the Accept/Reject bar and a docked sequence view are
	 // native child NSWindows pinned over the top of the GL surface. GTK never sees
	 // them, so the glarea keeps its full allocation and this string is drawn
	 // underneath them. Shift it down past whatever is overlaying the top edge.
	 {
	    double overlay_pts = bandicoot_top_overlay_height();
	    GtkWidget *gla = graphics_info_t::glarea;
	    if (overlay_pts > 0.0 && gla && gla->allocation.height > 0) {
	       // allocation is in points on Quartz (reshape() applies the backing scale
	       // separately), so this ratio is unit-consistent.
	       double frac = overlay_pts / static_cast<double>(gla->allocation.height);
	       if (frac > 0.5) frac = 0.5; // a huge docked sequence view must not push it off-screen
	       y_hud -= 2.0 * frac;        // NDC height is 2.0
	    }
	 }
#endif

	 // glRasterPos3f();
	 graphics_info_t::printString_for_density_level(graphics_info_t::display_density_level_screen_string,
							0.0, y_hud, -0.98);

         glPopAttrib();
	 glPopMatrix();
	 glMatrixMode(GL_MODELVIEW);
	 
	 glPopMatrix();

      }
   }
   graphics_info_t::display_density_level_this_image = 0;

   // glScalef (2.0, 2.0, 2.0);
   // glRasterPos3f(2.0, 28.0,0.0);

   // This does resonable things when changing the contour level (it
   // waits until each change has been made before returning (rather
   // than combining them into one change), but terrible things to
   // regular rotation (unusable jerkiness).
//    while (gtk_events_pending())
//       gtk_main_iteration();

}

/* When widget is exposed it's contents are redrawn. */
gint draw(GtkWidget *widget, GdkEventExpose *event) {

//    GtkWidget *w = graphics_info_t::glarea;
//    GdkGLContext *glcontext = gtk_widget_get_gl_context (w);
//    GdkGLDrawable *gldrawable = gtk_widget_get_gl_drawable (w);
//    int i = gdk_gl_drawable_gl_begin (gldrawable, glcontext);
//    std::cout << "DEBUG gdk_gl_drawable_gl_begin returns state: "
// 	     << i << std::endl;
//    if (i == 0)
//       return TRUE;

// for every graphics_draw()
// this function is called for glarea (and then glarea_2 if needed)

#ifdef USE_PYTHON
   // Hamish function
   if (! graphics_info_t::python_draw_function_string.empty()) {
      // v0.1.0.1: per-frame draw -- GTK callback context, GIL not held.
      PyGILState_STATE gstate = PyGILState_Ensure();
      PyRun_SimpleString(graphics_info_t::python_draw_function_string.c_str());
      PyGILState_Release(gstate);
   }
#endif
#ifdef BANDICOOT_UI_WX
   // One surface for every mode; a mode leaves the viewport as it needs it.
   if (graphics_info_t::display_mode_use_secondary_p()) {
      draw_side_by_side_in_one_surface(widget, event);
   } else {
      int w = 0, h = 0;
      bandicoot_wx_surface_pixel_size(&w, &h);
      if (w > 0 && h > 0)
         bandicoot_wx_surface_set_viewport(0, 0, w, h);
      if (graphics_info_t::display_mode == coot::ZALMAN_STEREO)
         draw_zalman_stereo(widget, event);
      else
         draw_mono(widget, event, IN_STEREO_MONO);
   }
   return TRUE;
#endif
   if (graphics_info_t::display_mode == coot::HARDWARE_STEREO_MODE) {
      draw_hardware_stereo(widget, event);
   } else {
      if (graphics_info_t::display_mode == coot::ZALMAN_STEREO) {
	 draw_zalman_stereo(widget, event);
      } else {
	 if (graphics_info_t::display_mode_use_secondary_p()) {

            if (graphics_info_t::display_mode == coot::SIDE_BY_SIDE_STEREO) {
               if (widget == graphics_info_t::glarea_2) {
                  draw_mono(widget, event, IN_STEREO_SIDE_BY_SIDE_RIGHT);
               } else {
                  draw_mono(widget, event, IN_STEREO_SIDE_BY_SIDE_LEFT);
               }
            } else {
               // the other way around
               if (widget == graphics_info_t::glarea_2) {
                  draw_mono(widget, event, IN_STEREO_SIDE_BY_SIDE_LEFT);
               } else {
                  draw_mono(widget, event, IN_STEREO_SIDE_BY_SIDE_RIGHT);
               }
            }
	 } else {
	    draw_mono(widget, event, IN_STEREO_MONO);
	 }
      }
   }
   return TRUE;
}


gint draw_hardware_stereo(GtkWidget *widget, GdkEventExpose *event) {

   if (graphics_info_t::stereo_style_2010) {

      // tinker with graphics_info_t::quat, rotate it left, draw it,
      // rotate it right, draw it.
      graphics_info_t g; // is this a slow thing?
      float tbs =  g.get_trackball_size();
      float spin_quat[4];
      // 0.0174 = 1/(2*pi)
      trackball(spin_quat, 0, 0, -g.hardware_stereo_angle_factor*0.0358, 0.0, tbs);
      add_quats(spin_quat, graphics_info_t::quat, graphics_info_t::quat);

      // draw right:
      glDrawBuffer(GL_BACK_RIGHT);
      draw_mono(widget, event, IN_STEREO_HARDWARE_STEREO);

      trackball(spin_quat, 0, 0, 2.0*g.hardware_stereo_angle_factor*0.0358, 0.0, tbs);
      add_quats(spin_quat, graphics_info_t::quat, graphics_info_t::quat);

      // draw left:
      glDrawBuffer(GL_BACK_LEFT);
      draw_mono(widget, event, IN_STEREO_HARDWARE_STEREO);

      // reset the viewing angle:
      trackball(spin_quat, 0, 0, -g.hardware_stereo_angle_factor*0.0358, 0.0, tbs);
      add_quats(spin_quat, graphics_info_t::quat, graphics_info_t::quat);
      graphics_info_t::which_eye = graphics_info_t::FRONT_EYE;

      // show it
#ifdef BANDICOOT_UI_WX
      bandicoot_wx_surface_swap_buffers();
#else
      GdkGLDrawable *gldrawable = gtk_widget_get_gl_drawable(widget);
      gdk_gl_drawable_swap_buffers(gldrawable);
#endif

   } else {

      // do the skew thing in draw_mono() depending on which stereo eye.

      // draw right:
      graphics_info_t::which_eye = graphics_info_t::RIGHT_EYE;
      glDrawBuffer(GL_BACK_RIGHT);
      draw_mono(widget, event, IN_STEREO_HARDWARE_STEREO);

      // draw left:
      graphics_info_t::which_eye = graphics_info_t::LEFT_EYE;
      glDrawBuffer(GL_BACK_LEFT);
      draw_mono(widget, event, IN_STEREO_HARDWARE_STEREO);

      // reset the viewing angle:
      graphics_info_t::which_eye = graphics_info_t::FRONT_EYE;

      // show it
#ifdef BANDICOOT_UI_WX
      bandicoot_wx_surface_swap_buffers();
#else
      GdkGLDrawable *gldrawable = gtk_widget_get_gl_drawable(widget);
      gdk_gl_drawable_swap_buffers(gldrawable);
#endif
   }
   return TRUE;
}

gint draw_zalman_stereo(GtkWidget *widget, GdkEventExpose *event) {

#ifdef BANDICOOT_UI_WX
   // Without a stencil buffer every row would get both images; draw mono.
   if (graphics_info_t::make_current_gl_context(widget)) {
      GLint stencil_bits = 0;
      glGetIntegerv(GL_STENCIL_BITS, &stencil_bits);
      if (stencil_bits < 1) {
         std::cout << "WARNING:: Zalman stereo needs a stencil buffer and the GL surface "
                   << "has none; switching to mono" << std::endl;
         graphics_info_t::display_mode = coot::MONO_MODE;
         return draw_mono(widget, event, IN_STEREO_MONO);
      }
   }
#endif

   // tinker with graphics_info_t::quat, rotate it left, draw it,
   // rotate it right, draw it.
   graphics_info_t g; // is this a slow thing?
   float tbs =  g.get_trackball_size();
   float spin_quat[4];
   // 0.0174 = 1/(2*pi)
   if (graphics_info_t::display_mode == coot::ZALMAN_STEREO) {
     GLint viewport[4];
     glGetIntegerv(GL_VIEWPORT,viewport);

     glPushAttrib(GL_ENABLE_BIT);
     glMatrixMode(GL_PROJECTION);
     glPushMatrix();
     glLoadIdentity();
     glOrtho(0,viewport[2],0,viewport[3],-10.0,10.0);
     glMatrixMode(GL_MODELVIEW);
     glPushMatrix();
     glLoadIdentity();
     glTranslatef(0.33F,0.33F,0.0F);
     glDisable(GL_STENCIL_TEST);
     /* We/you may not need all of these... FIXME*/

     glDisable(GL_ALPHA_TEST);
     glDisable(GL_LIGHTING);
     glDisable(GL_FOG);
     glDisable(GL_NORMALIZE);
     glDisable(GL_DEPTH_TEST);
     glDisable(GL_COLOR_MATERIAL);
     glDisable(GL_LINE_SMOOTH);
     glDisable(GL_DITHER);
     glDisable(GL_BLEND);
     glShadeModel(GL_SMOOTH);
     glDisable(0x809D); /* GL_MULTISAMPLE_ARB */

     //glDisable(GL_STENCIL_TEST);
     glClearStencil(0);
     glColorMask(false,false,false,false);
     glDepthMask(false);
     glClear(GL_STENCIL_BUFFER_BIT);

     glEnable(GL_STENCIL_TEST);
     glStencilFunc(GL_ALWAYS, 1, 1);
     glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);

#ifdef BANDICOOT_UI_WX
     // Whole-pixel rows rather than lines: a line's width is scaled on some
     // desktops and would cover more than one row. The ortho above maps one
     // unit to one pixel, so undo the quarter-pixel nudge.
     glTranslatef(-0.33F,-0.33F,0.0F);
     int h = viewport[3], w=viewport[2];
     int first_row = zalman_even_row_parity ^ (stereo_swap_eyes ? 1 : 0);
     for (int y=first_row; y<h; y+=2)
        glRecti(0, y, w, y+1);
#else
     bandicoot_line_width(1.0);
     glBegin(GL_LINES);
     int h = viewport[3], w=viewport[2];
     int y;
     for(y=0;y<h;y+=2) {
       glVertex2i(0,y);
       glVertex2i(w,y);
     }
     glEnd();
#endif

     glColorMask(true,true,true,true);
     glDepthMask(true);

     glMatrixMode(GL_MODELVIEW);
     glPopMatrix();
     glMatrixMode(GL_PROJECTION);
     glPopMatrix();
     //
     glPopAttrib();
   }

   trackball(spin_quat, 0, 0, -g.hardware_stereo_angle_factor*0.0358, 0.0, tbs);
   add_quats(spin_quat, graphics_info_t::quat, graphics_info_t::quat);

   // draw right (should maybe be left)??:
   draw_mono(widget, event, IN_STEREO_ZALMAN_RIGHT); // 5 for right

   trackball(spin_quat, 0, 0, 2.0*g.hardware_stereo_angle_factor*0.0358, 0.0, tbs);
   add_quats(spin_quat, graphics_info_t::quat, graphics_info_t::quat);

   // draw left (should maybe be right)??:
   draw_mono(widget, event, IN_STEREO_ZALMAN_LEFT); // 6 for left

   // reset the viewing angle:
   trackball(spin_quat, 0, 0, -g.hardware_stereo_angle_factor*0.0358, 0.0, tbs);
   add_quats(spin_quat, graphics_info_t::quat, graphics_info_t::quat);

#ifdef BANDICOOT_UI_WX
   stereo_set_pick_view(0);
#endif
   return TRUE;
}


#include "c-interface-generic-objects.h"

coot::Cartesian eye_position() {

   // eye position is the screen centre rotated by graphics_info_t::quat matrix
   // and translated by a length related to graphics_info_t::zoom

   coot::Cartesian rc(graphics_info_t::RotationCentre_x(),
		      graphics_info_t::RotationCentre_y(),
		      graphics_info_t::RotationCentre_z());

   float dist = 0.5 * graphics_info_t::zoom;

   GL_matrix glm;
   clipper::Coord_orth eye_dir(0,0,1);
   glm.from_quaternion(graphics_info_t::quat);
   clipper::Mat33<double> m = glm.to_clipper_mat();

   clipper::Coord_orth rot_dir(m * eye_dir);
   coot::Cartesian rot_dir_c(rot_dir.x(), rot_dir.y(), rot_dir.z());

   coot::Cartesian eye_position(rc + rot_dir_c * dist);

   return eye_position;
}

void
debug_eye_position(GtkWidget *widget) {

   coot::Cartesian rc(graphics_info_t::RotationCentre_x(),
		      graphics_info_t::RotationCentre_y(),
		      graphics_info_t::RotationCentre_z());

   coot::Cartesian ep = eye_position();

   coot::Cartesian pt((ep + rc) * 0.5);

   int go = generic_object_index("eye position");
   if (go == -1)
      go = new_generic_object_number("eye position");

   to_generic_object_add_point(go, "red", 4, pt.x(), pt.y(), pt.z());
   set_display_generic_object(go, 1);
}

