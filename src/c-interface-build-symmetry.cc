/* src/c-interface-build.cc
 * 
 * Copyright 2002, 2003, 2004, 2005, 2006, 2007, 2008 The University of York
 * Author: Paul Emsley
 * Copyright 2007 by Paul Emsley
 * Copyright 2007 by Bernhard Lohkamp
 * Copyright 2008 by Kevin Cowtan
 * Copyright 2007, 2008, 2009, 2010, 2011 The University of Oxford
 * Copyright 2016 by Medical Research Council
 * 
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or (at
 * your option) any later version.
 * 
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 * 
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA
 * 02110-1301, USA
 */

#ifdef USE_PYTHON
#include <Python.h>  // before system includes to stop "POSIX_C_SOURCE" redefined problems
#endif

#include "compat/coot-sysdep.h"

#include <stdlib.h>
#include <iostream>
#include <vector>
#include <string>
#include <algorithm>

#define HAVE_CIF  // will become unnessary at some stage.

#include <sys/types.h> // for stating
#include <sys/stat.h>
#include <string.h> // strncmp
#if !defined _MSC_VER
#include <unistd.h>
#else
#define S_ISDIR(m) (((m) & S_IFMT) == S_IFDIR)
#define S_ISREG(m) (((m) & S_IFMT) == S_IFREG)
#include <windows.h>
#endif
 

#include <mmdb2/mmdb_manager.h>
#include "coords/mmdb-extras.h"
#include "coords/mmdb.h"

#include "globjects.h" //includes gtk/gtk.h

#include "callbacks.h"
#include "interface.h" // now that we are moving callback
		       // functionality to the file, we need this
		       // header since some of the callbacks call
		       // fuctions built by glade.

#include "coords/mmdb-crystal.h"

#include "coords/Cartesian.h"
#include "coords/Bond_lines.h"

#include "graphics-info.h"

#include "save-coords-options.hh"   // the toolkit-free Save Coordinates options

#include "coot-utils/coot-coord-utils.hh"
#include "coot-utils/heterogeneity-hierarchy.hh"
#include "utils/coot-fasta.hh"

#include "skeleton/BuildCas.h"
#include "ligand/helix-placement.hh"
#include "ligand/fast-ss-search.hh"

#include "trackball.h" // adding exportable rotate interface

#include "utils/coot-utils.hh"  // for is_member_p
#include "coot-utils/coot-map-heavy.hh"  // for fffear

#include "guile-fixups.h"


#include "c-interface.h"
#include "c-interface-gtk-widgets.h"
#include "cc-interface.hh"
#include "cc-interface-scripting.hh"

#include "ligand/ligand.hh" // for rigid body fit by atom selection.

#include "cmtz-interface.hh" // for valid columns mtz_column_types_info_t
#include "c-interface-mmdb.hh"
#include "c-interface-scm.hh"
#include "c-interface-python.hh"

#ifdef USE_DUNBRACK_ROTAMERS
#include "ligand/dunbrack.hh"
#else 
#include "ligand/richardson-rotamer.hh"
#endif

#include "ligand/backrub-rotamer.hh"
#include "rotamer-search-modes.hh"

#include "protein_db/protein_db_utils.h"
#include "protein_db-interface.hh"

#include "cootilus/cootilus-build.h"

#include "c-interface-refine.hh"
									 



// --------------------------------------------------------------
//                 symmetry
// --------------------------------------------------------------

/* for shelx FA pdb files, there is no space group.  So allow the user
   to set it.  This can be initted with a HM symbol or a symm list for
   clipper */
short int set_space_group(int imol, const char *spg) {

   short int r = 0;

   // we should test that this is a clipper string here...
   // does it contain X Y and Z chars?
   // 
   if (is_valid_model_molecule(imol)) {
      r = graphics_info_t::molecules[imol].set_mmdb_symm(spg);
   }

   return r; 
}

//! \brief set the unit cell for a given molecule
//!
//! @return  the success status of the setting (1 good, 0 fail).
int set_unit_cell_and_space_group(int imol, float a, float b, float c,
				  float alpha, float beta, float gamma,
				  const char *sp_in) {

   int status = 0;
   if (is_valid_model_molecule(imol)) {
      graphics_info_t g;
      std::pair<std::vector<float>, std::string> cs_pair;
      cs_pair.second = sp_in;
      cs_pair.first.resize(6);
      cs_pair.first[0] = a;     cs_pair.first[1] = b;    cs_pair.first[2] = c;
      cs_pair.first[3] = alpha; cs_pair.first[4] = beta; cs_pair.first[5] = gamma;
      g.molecules[imol].set_mmdb_cell_and_symm(cs_pair); // no return value
      status = 1; // hmm.
   }
   return status;
}

//! \brief set the unit cell for a given molecule using the cell of moecule imol_from
//!
//! @return  the success status of the setting (1 good, 0 fail).
int set_unit_cell_and_space_group_using_molecule(int imol, int imol_from) {

   int status = 0;
   if (is_valid_model_molecule(imol)) {
      if (is_valid_model_molecule(imol_from)) {
	 graphics_info_t g;
	 std::pair<std::vector<float>, std::string> cs_pair = g.molecules[imol_from].get_cell_and_symm();
	 g.molecules[imol].set_mmdb_cell_and_symm(cs_pair); // void
	 status =1 ;
      }
   }
   return status;
}



// 
void setup_save_symmetry_coords() {

   graphics_info_t::in_save_symmetry_define = 1;
   std::string s = "Now click on a symmetry atom";
   graphics_info_t g;
   g.add_status_bar_text(s);
   pick_cursor_maybe();

}


// BANDICOOT v0.2: the option-aware symmetry save.
//
// The long-standing scripting entry point save_symmetry_coords() below
// delegates here with today's defaults, so its behaviour is unchanged.
//
// Two things this gained over the old body:
//   - it honours the hydrogens / anisotropic / File Type options, which the
//     symmetry save never had because it was built from a SEPARATE glade widget
//     from Save Coordinates -- the merge is what makes them available here;
//   - it writes through write_atom_selection_file(), so an mmCIF symmetry mate
//     goes out via gemmi instead of mmdb's obsolete WriteCIFASCII (24
//     categories in the NDB dialect, against 77 faithful ones).
//
// It also passes the PARENT molecule's retained mmCIF document. A symmetry mate
// is an exact duplicate of its parent differing only in coordinates, so it
// should carry the parent's metadata; passing nullptr would synthesise a thin
// document and silently drop entity/struct_conf/citation/refine and the rest.
// This is safe -- write_coords_with_gemmi() updates a COPY, never the retained
// document itself (see the note in gemmi-write.hh).
int
coot::save_symmetry_coords_with_options(const coot::save_coords_options_t &opts,
                                        const std::string &file_name) {

   const int imol                   = opts.imol;
   const int symop_no               = opts.symop;
   const int shift_a                = opts.shift_a;
   const int shift_b                = opts.shift_b;
   const int shift_c                = opts.shift_c;
   const int pre_shift_to_origin_na = opts.pre_shift_a;
   const int pre_shift_to_origin_nb = opts.pre_shift_b;
   const int pre_shift_to_origin_nc = opts.pre_shift_c;
   const char *filename             = file_name.c_str();
   int status = 1;  // fail unless we get all the way through

   // Copy the coordinates molecule manager
   // Transform them
   // write them out

   if (imol >= 0) {
      if (imol < graphics_info_t::n_molecules()) { 
	 if (graphics_info_t::molecules[imol].has_model()) { 
	    mmdb::Manager *mol2 = new mmdb::Manager;
	    mol2->Copy(graphics_info_t::molecules[imol].atom_sel.mol, mmdb::MMDBFCM_All);
	    // a copy does not carry the heterogeneity ids
	    coot::heterogeneity::copy_atom_ids(graphics_info_t::molecules[imol].atom_sel.mol, mol2);
	    
	    atom_selection_container_t asc = make_asc(mol2);
	    mmdb::mat44 mat;
	    mmdb::mat44 mat_origin_shift;

	    mol2->GetTMatrix(mat_origin_shift, 0,
			     -pre_shift_to_origin_na,
			     -pre_shift_to_origin_nb,
			     -pre_shift_to_origin_nc);
			     
	    mol2->GetTMatrix(mat, symop_no, shift_a, shift_b, shift_c);

	    clipper::RTop_orth to_origin_rtop(clipper::Mat33<double>(1,0,0,0,1,0,0,0,1),
					      clipper::Coord_orth(mat_origin_shift[0][3],
								  mat_origin_shift[1][3],
								  mat_origin_shift[2][3]));
	    
	    for (int i=0; i<asc.n_selected_atoms; i++) {
	       clipper::Coord_orth co;
	       clipper::Coord_orth trans_pos; 

	       clipper::Mat33<double> clipper_mat(mat[0][0], mat[0][1], mat[0][2],
						  mat[1][0], mat[1][1], mat[1][2],
						  mat[2][0], mat[2][1], mat[2][2]);
	       clipper::Coord_orth  cco(mat[0][3], mat[1][3], mat[2][3]);
	       clipper::RTop_orth rtop(clipper_mat, cco);
	       co = clipper::Coord_orth(asc.atom_selection[i]->x, 
					asc.atom_selection[i]->y, 
					asc.atom_selection[i]->z);
	       trans_pos = co.transform(to_origin_rtop);
	       trans_pos = trans_pos.transform(rtop);
	       asc.atom_selection[i]->x = trans_pos.x();
	       asc.atom_selection[i]->y = trans_pos.y();
	       asc.atom_selection[i]->z = trans_pos.z();

	       // BANDICOOT v0.2: rotate the anisotropic U tensor as well.
	       //
	       // Coot 0.9 transformed only x/y/z, so a symmetry mate related by a
	       // ROTATION carried its parent's thermal ellipsoids in the PARENT's
	       // orientation -- silently, in a file that looks entirely plausible.
	       // U is a tensor: it must transform as U' = R U R^T. For a 2-fold
	       // about b that flips the signs of U12 and U23.
	       //
	       // ONLY rtop is applied. to_origin_rtop is built above with an
	       // explicit IDENTITY rotation, so it is a pure translation, and a
	       // translation leaves U unchanged. That is also why a mate related
	       // by a lattice translation was already correct -- so do NOT use one
	       // to test this: it passes either way. Use a mate related by a
	       // rotation (2GEW in P 1 21 1 has the 2-1 screw).
	       //
	       // SIGUIJ (su11..su23, ASET_Anis_tFSigma) is deliberately NOT
	       // touched: those are uncertainties, and they do not propagate under
	       // rotation as R S R^T. Rare in practice; left alone rather than
	       // transformed wrongly.
	       mmdb::Atom *at = asc.atom_selection[i];
	       if (at->WhatIsSet & mmdb::ASET_Anis_tFac) {
		  clipper::U_aniso_orth u(at->u11, at->u22, at->u33,
					  at->u12, at->u13, at->u23);
		  clipper::U_aniso_orth ut = u.transform(rtop);
		  at->u11 = ut.mat00();
		  at->u22 = ut.mat11();
		  at->u33 = ut.mat22();
		  at->u12 = ut.mat01();
		  at->u13 = ut.mat02();
		  at->u23 = ut.mat12();
	       }
	    }
	    asc.mol->PDBCleanup(mmdb::PDBCLEAN_SERIAL|mmdb::PDBCLEAN_INDEX);
	    asc.mol->FinishStructEdit();
	    
	    mmdb_manager_delete_conect(mol2);

	    // The File Type menu decides the format now, not the extension.
	    const bool as_cif = (opts.format == coot::coord_file_format_t::MMCIF);

	    // Writes through the SAME path as Save Coordinates, so mmCIF goes via
	    // gemmi and the hydrogens/aniso options are honoured. The mate is the
	    // parent's model with other atoms, so it keeps the parent's metadata
	    // and heterogeneity scheme.
	    coot::model_t mate = coot::with_atoms(graphics_info_t::molecules[imol].model_for_io(), asc);
	    int ierr = write_atom_selection_file(mate, file_name, as_cif,
						 mmdb::io::GZM_NONE,
						 opts.hydrogens,
						 opts.aniso,
						 opts.conect);
	    status = ierr;
	    if (ierr) {
	       // This used to say "WritePDBASCII" whichever branch had run.
	       std::cout << "WARNING:: writing symmetry coordinates to " << filename
			 << " failed." << std::endl;
	       std::string s = "WARNING:: writing symmetry coordinates to file ";
	       s += filename;
	       s += " failed.";
	       graphics_info_t g;
	       g.add_status_bar_text(s);
	    } else {
	       std::cout << "INFO:: Wrote symmetry atoms to " << filename << "." << std::endl;
	       std::string s = "INFO:: Wrote symmetry atoms to file ";
	       s += filename;
	       s += ".";
	       graphics_info_t g;
	       g.add_status_bar_text(s);
	    }
	    
	    std::vector<std::string> command_strings;
	    command_strings.push_back("save-symmetry-coords");
	    command_strings.push_back(coot::util::int_to_string(imol));
	    command_strings.push_back(single_quote(filename));
	    command_strings.push_back(coot::util::int_to_string(symop_no));
	    command_strings.push_back(coot::util::int_to_string(shift_a));
	    command_strings.push_back(coot::util::int_to_string(shift_b));
	    command_strings.push_back(coot::util::int_to_string(shift_c));
	    command_strings.push_back(coot::util::int_to_string(pre_shift_to_origin_na));
	    command_strings.push_back(coot::util::int_to_string(pre_shift_to_origin_nb));
	    command_strings.push_back(coot::util::int_to_string(pre_shift_to_origin_nc));
	    add_to_history(command_strings);
	 }
      }
   }
   return status;
}


// The scripting entry point, unchanged in signature and behaviour: today's
// defaults are hydrogens and anisotropic records ON, CONECT off, and the format
// taken from the filename -- which is exactly what this function did before the
// options object existed.
void save_symmetry_coords(int imol,
			  const char *filename,
			  int symop_no,
			  int shift_a,
			  int shift_b,
			  int shift_c,
			  int pre_shift_to_origin_na,
			  int pre_shift_to_origin_nb,
			  int pre_shift_to_origin_nc) {

   coot::save_coords_options_t opts;
   opts.imol        = imol;
   opts.is_symmetry = true;
   opts.symop       = symop_no;
   opts.shift_a     = shift_a;
   opts.shift_b     = shift_b;
   opts.shift_c     = shift_c;
   opts.pre_shift_a = pre_shift_to_origin_na;
   opts.pre_shift_b = pre_shift_to_origin_nb;
   opts.pre_shift_c = pre_shift_to_origin_nc;
   opts.hydrogens   = true;
   opts.aniso       = true;
   opts.conect      = false;
   opts.format      = coot::save_coords_options_t::format_from_filename(filename);

   coot::save_symmetry_coords_with_options(opts, std::string(filename));
}

/*! \brief create a new molecule (molecule number is the return value)
  from imol.

The rotation/translation matrix components are given in *orthogonal*
coordinates.

Allow a shift of the coordinates to the origin before symmetry
expansion is apllied.

Return -1 on failure. */ 
int new_molecule_by_symmetry(int imol,
			     const char *name_in,
			     double m11, double m12, double m13, 
			     double m21, double m22, double m23, 
			     double m31, double m32, double m33, 
			     double tx, double ty, double tz,
			     int pre_shift_to_origin_na,
			     int pre_shift_to_origin_nb,
			     int pre_shift_to_origin_nc) {
   int istate = -1;
   if (is_valid_model_molecule(imol)) { 
      std::pair<bool, clipper::Cell> cell_info = graphics_info_t::molecules[imol].cell();

      mmdb::Manager *mol_orig = graphics_info_t::molecules[imol].atom_sel.mol;
      // test if returned molecule is non-null
      std::string name = "Symmetry copy of ";
      name += coot::util::int_to_string(imol);
      if (std::string(name_in) != "")
	 name = name_in;
      mmdb::Manager *mol_symm = new_molecule_by_symmetry_matrix_from_molecule(mol_orig,
									     m11, m12, m13,
									     m21, m22, m23,
									     m31, m32, m33,
									     tx, ty, tz,
									     pre_shift_to_origin_na,
									     pre_shift_to_origin_nb,
									     pre_shift_to_origin_nc);

      if (mol_symm) { 
	 int imol_new = graphics_info_t::create_molecule(); 
	 atom_selection_container_t asc = make_asc(mol_symm);
	 graphics_info_t g;
	 g.molecules[imol_new].install_model(imol_new, asc, g.Geom_p(), name, 1);
	 g.molecules[imol].set_have_unsaved_changes_from_outside();
	 update_go_to_atom_window_on_new_mol();
	 graphics_draw();
	 istate = imol_new;
      } else { 
	 std::cout << "WARNING:: molecule " << imol << " does not have a proper cell " 
		   << std::endl;
      }
   } else { 
	 std::cout << "WARNING:: molecule " << imol << " is not a valid model molecule " 
		   << std::endl;
   }
   return istate; 
} 



int new_molecule_by_symop(int imol, const char *symop_string, 
			  int pre_shift_to_origin_na,
			  int pre_shift_to_origin_nb,
			  int pre_shift_to_origin_nc) {

   int imol_new = -1;
   if (is_valid_model_molecule(imol)) { 
      std::pair<bool, clipper::Cell> cell_info = graphics_info_t::molecules[imol].cell();
      if (cell_info.first) { 
	 coot::symm_card_composition_t sc(symop_string);
	 std::cout << symop_string << " ->\n" 
		   << sc.x_element[0] << " " << sc.y_element[0] << " " << sc.z_element[0] << "\n"
		   << sc.x_element[1] << " " << sc.y_element[1] << " " << sc.z_element[1] << "\n"
		   << sc.x_element[2] << " " << sc.y_element[2] << " " << sc.z_element[2] << "\n"
		   << "translations: "
		   << sc.trans_frac(0) << " "
		   << sc.trans_frac(1) << " "
		   << sc.trans_frac(2) << std::endl;
	 std::cout << "pre-trans: "
		   << pre_shift_to_origin_na << " "
		   << pre_shift_to_origin_nb << " " 
		   << pre_shift_to_origin_nc << std::endl;

	 // those matrix elements are in fractional coordinates.  We want to
	 // pass a components for an rtop_orth.

	 clipper::Mat33<double> mat(sc.x_element[0], sc.y_element[0], sc.z_element[0], 
				    sc.x_element[1], sc.y_element[1], sc.z_element[1], 
				    sc.x_element[2], sc.y_element[2], sc.z_element[2]);

	 clipper::Vec3<double> vec(sc.trans_frac(0),
				   sc.trans_frac(1),
				   sc.trans_frac(2));

	 clipper::RTop_frac rtop_frac(mat, vec);
	 clipper::RTop_orth rtop_orth = rtop_frac.rtop_orth(cell_info.second);
	 clipper::Mat33<double> orth_mat = rtop_orth.rot();
	 clipper::Coord_orth    orth_trn(rtop_orth.trn());

	 std::string new_mol_name = "SymOp_";
	 new_mol_name += symop_string;
	 new_mol_name += "_Copy_of_";
	 new_mol_name += coot::util::int_to_string(imol);

	 imol_new =  new_molecule_by_symmetry(imol,
					      new_mol_name.c_str(),
					      orth_mat(0,0), orth_mat(0,1), orth_mat(0,2), 
					      orth_mat(1,0), orth_mat(1,1), orth_mat(1,2), 
					      orth_mat(2,0), orth_mat(2,1), orth_mat(2,2), 
					      orth_trn.x(), orth_trn.y(), orth_trn.z(),
					      pre_shift_to_origin_na,
					      pre_shift_to_origin_nb,
					      pre_shift_to_origin_nc);
      }
   }
   return imol_new;
}


int
new_molecule_by_symmetry_with_atom_selection(int imol, 
					     const char *name,
					     const char *mmdb_atom_selection_string,
					     double m11, double m12, double m13, 
					     double m21, double m22, double m23, 
					     double m31, double m32, double m33, 
					     double tx, double ty, double tz,
					     int pre_shift_to_origin_na,
					     int pre_shift_to_origin_nb,
					     int pre_shift_to_origin_nc) {

   int imol_new = -1;
   if (is_valid_model_molecule(imol)) {
      mmdb::Manager *mol_orig = graphics_info_t::molecules[imol].atom_sel.mol;
      int SelectionHandle = mol_orig->NewSelection();
      mol_orig->Select(SelectionHandle, mmdb::STYPE_ATOM,
		       mmdb_atom_selection_string,
		       mmdb::SKEY_OR);

      mmdb::Manager *mol =
	 coot::util::create_mmdbmanager_from_atom_selection(mol_orig, SelectionHandle);

      mmdb::Manager *new_mol = new_molecule_by_symmetry_matrix_from_molecule(mol,
									    m11, m12, m13,
									    m21, m22, m23,
									    m31, m32, m33,
									    tx, ty, tz,
									    pre_shift_to_origin_na,
									    pre_shift_to_origin_nb,
									    pre_shift_to_origin_nc);

      delete mol; // done with it
      if (new_mol) {
	 imol_new = graphics_info_t::create_molecule();
	 atom_selection_container_t asc = make_asc(new_mol);
	 graphics_info_t g;
	 g.molecules[imol_new].install_model(imol_new, asc, g.Geom_p(), name, 1);
	 g.molecules[imol].set_have_unsaved_changes_from_outside();
	 update_go_to_atom_window_on_new_mol();
	 graphics_draw();
      }
      mol_orig->DeleteSelection(SelectionHandle);
   }
   return imol_new;
}

mmdb::Manager *new_molecule_by_symmetry_matrix_from_molecule(mmdb::Manager *mol,
							    double m11, double m12, double m13, 
							    double m21, double m22, double m23, 
							    double m31, double m32, double m33, 
							    double tx, double ty, double tz,
							    int pre_shift_to_origin_na,
							    int pre_shift_to_origin_nb,
							    int pre_shift_to_origin_nc) {
   mmdb::Manager *new_mol = 0;

   try {
      std::pair<clipper::Cell, clipper::Spacegroup> cell_info = coot::util::get_cell_symm(mol);
      std::vector<int> pre_shift(3);
      pre_shift[0] = pre_shift_to_origin_na;
      pre_shift[1] = pre_shift_to_origin_nb;
      pre_shift[2] = pre_shift_to_origin_nc;
      clipper::Mat33<double> mat(m11, m12, m13, m21, m22, m23, m31, m32, m33);
      clipper::Vec3<double> vec(tx, ty, tz);
      clipper::RTop_orth rtop_orth(mat, vec);
      clipper::RTop_frac rtop_frac = rtop_orth.rtop_frac(cell_info.first);
      if (0) { 
	 std::cout << "DEBUG:: tx,ty,tz:  " << tx << " " << ty << " " << tz << std::endl;
	 std::cout << "DEBUG:: mol_by_symmetry() passed args:\n" << cell_info.first.format()
		   << std::endl << rtop_frac.format() << "     "
		   << pre_shift_to_origin_na << " "
		   << pre_shift_to_origin_nb << " "
		   << pre_shift_to_origin_nc << " "
		   << std::endl;
      }
      new_mol = coot::mol_by_symmetry(mol, cell_info.first, rtop_frac, pre_shift);
   }
   catch (const std::runtime_error &rte) {
      std::cout << rte.what() << std::endl;
   } 
   return new_mol;
}

/*! \brief return the number of symmetry operators for the given molecule

return -1 on no-symmetry for molecule or inappropriate imol molecule number */
int n_symops(int imol) {

   int r = -1;

   if (is_valid_model_molecule(imol)) {
      std::pair<std::vector<float>, std::string> cs =
	 graphics_info_t::molecules[imol].get_cell_and_symm();
      if (cs.second.length() >0) { 
	 r = graphics_info_t::molecules[imol].atom_sel.mol->GetNumberOfSymOps();
      }
   };

   if (is_valid_map_molecule(imol)) {
      r = graphics_info_t::molecules[imol].xmap.spacegroup().num_symops();
   } 
   return r;
}

/* This function works by active symm atom. */
int move_reference_chain_to_symm_chain_position() {

   graphics_info_t g;
   return g.move_reference_chain_to_symm_chain_position();
} 



#ifdef USE_GUILE
/*! \brief return the pre-shift as a list of fraction or scheme false
  on failure  */
SCM origin_pre_shift_scm(int imol) {

   SCM r = SCM_BOOL_F;
   if (is_valid_model_molecule(imol)) {
      mmdb::Manager *mol = graphics_info_t::molecules[imol].atom_sel.mol;
      try { 
	 clipper::Coord_frac cf = coot::util::shift_to_origin(mol);
	 r = SCM_EOL;
	 r = scm_cons(SCM_MAKINUM(int(round(cf.w()))), r);
	 r = scm_cons(SCM_MAKINUM(int(round(cf.v()))), r);
	 r = scm_cons(SCM_MAKINUM(int(round(cf.u()))), r);
      }
      catch (const std::runtime_error &rte) {
	 std::cout << rte.what() << std::endl;
      } 
   } 
   return r;
} 
#endif  /* USE_GUILE */

#ifdef USE_PYTHON
/*! \brief return the pre-shift as a list of fraction or python false
  on failure  */
PyObject *origin_pre_shift_py(int imol) {
   
   PyObject *r = Py_False;
   if (is_valid_model_molecule(imol)) {
      mmdb::Manager *mol = graphics_info_t::molecules[imol].atom_sel.mol;
      try { 
	 clipper::Coord_frac cf = coot::util::shift_to_origin(mol);
	 r = PyList_New(0);
	 PyList_Append(r, PyInt_FromLong(int(round(cf.u()))));
	 PyList_Append(r, PyInt_FromLong(int(round(cf.v()))));
	 PyList_Append(r, PyInt_FromLong(int(round(cf.w()))));
      }
      catch (const std::runtime_error &rte) {
	 std::cout << rte.what() << std::endl;
      }
   }
   if (PyBool_Check(r)) {
     Py_INCREF(r);
   }
   return r;
} 
#endif  /* USE_PYTHON */


/*  ----------------------------------------------------------------------- */
/*                  cis <-> trans conversion                                */
/*  ----------------------------------------------------------------------- */
void do_cis_trans_conversion_setup(int istate) {

   if (istate == 1) {

      graphics_info_t::in_cis_trans_convert_define = 1;
      pick_cursor_maybe(); // depends on ctrl key for rotate

   } else {
      graphics_info_t::in_cis_trans_convert_define = 0;
      normal_cursor(); // depends on ctrl key for rotate
   }
} 

// scriptable interface:
// 
void
cis_trans_convert(int imol, const char *chain_id, int resno, const char *inscode) {

   
   graphics_info_t g;
   if (is_valid_model_molecule(imol)) {
      mmdb::Manager *standard_residues_mol = g.standard_residues_asc.mol;
      g.molecules[imol].cis_trans_conversion(chain_id, resno, inscode, standard_residues_mol);
      graphics_draw();
   }
}


/*  ----------------------------------------------------------------------- */
/*                  reverse direction                                       */
/*  ----------------------------------------------------------------------- */
void
setup_reverse_direction(short int istate) {

   graphics_info_t::in_reverse_direction_define = istate;
   graphics_info_t g;
   if (istate == 1) {
      g.pick_cursor_maybe();
      g.add_status_bar_text("Click on an atom in the fragment that you want to reverse");
      g.pick_pending_flag = 1;
   } else {
      g.normal_cursor();
   }

}

