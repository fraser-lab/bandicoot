/* coords/mmdb.cc
 * 
 * Copyright 2005 by The University of York
 * Copyright 2009 by the University of Oxford
 * Copyright 2013, 2015 by Medical Research Council
 * Author: Paul Emsley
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

#include <iostream>
#include <string>
#include <vector> // for Cartesian.h

#include "string.h"


#ifdef MAKE_ENHANCED_LIGAND_TOOLS
#include "lidia-core/rdkit-interface.hh"
#include <RDGeneral/FileParseException.h>
#include <RDGeneral/BadFileException.h>
#include <GraphMol/FileParsers/FileParsers.h>
#endif

#include <mmdb2/mmdb_manager.h>
#include "mmdb-extras.h"
#include "Cartesian.h"
#include "mmdb.h"
#include "coot-utils/lidia-core-functions.hh"

#include "utils/coot-utils.hh"
#include "coot-utils/coot-coord-utils.hh"
#include "coot-utils/coot-shelx.hh"

#include "coot-utils/read-sm-cif.hh"
#include "coot-utils/gemmi-write.hh"   // Bandicoot v0.2: the gemmi mmCIF write path
#include "coot-utils/heterogeneity-hierarchy.hh"
#include "coot-utils/model-bundle.hh"




// Dump this.  Use instead GetCentreOfMass(selhand)
//
coot::Cartesian
centre_of_molecule(atom_selection_container_t SelAtom) {

   coot::Cartesian centre; // defaults construction at (0,0,0).
   coot::Cartesian rs;     // running sum
   mmdb::PAtom atom;

   if (SelAtom.n_selected_atoms > 0) { 
      for (int i=0; i< SelAtom.n_selected_atoms; i++) {
	 
	 atom = SelAtom.atom_selection[i];
	 coot::Cartesian atom_pos (atom->x, atom->y, atom->z);
	 
	 rs += atom_pos;
      }
      
      float scale = 1/float (SelAtom.n_selected_atoms);
      centre = coot::Cartesian(rs.get_x()*scale, rs.get_y()*scale, rs.get_z()*scale);
   }
   
   return centre;
   
}


// should be a const reference in an ideal world.
//
std::ostream& operator<<(std::ostream& s, mmdb::Atom &atom) {

   //
   s << atom.GetModelNum() << "/" << atom.GetChainID() << "/"
     << atom.GetSeqNum() << atom.GetInsCode() << "/" << atom.GetResName()
     << "/" << atom.name << " altLoc :" << atom.altLoc << ": pos: ("
     << atom.x << "," << atom.y << "," << atom.z
     << ") B-factor: " << atom.tempFactor;

   return s;

}
  
// needs <iostream.h>
// 
std::ostream& operator<<(std::ostream& s, mmdb::PAtom atom) {

   //
   if (atom) {
      s << atom->GetModelNum() << "/" << atom->GetChainID() << "/"
	<< atom->GetSeqNum()   << atom->GetInsCode() << " {"
	<< atom->GetResName() << "}/"
	<< atom->name << " altLoc :" << atom->altLoc << ": segid :"
	<< atom->segID << ":" << " pos: ("
	<< atom->x << "," << atom->y << "," << atom->z
	<< ") B-factor: " << atom->tempFactor;
   } else {
      s << "NULL";
   } 

   return s;

}
  

int
write_atom_selection_file(const coot::model_t &model,
			  const std::string &filename,
			  bool write_as_cif_flag,
			  mmdb::byte gz,
			  bool write_hydrogens,     // optional arg
			  bool write_aniso_records, // optional arg
			  bool write_conect_records // optional arg
			  ) {

   int ierr = 0;
   const atom_selection_container_t &asc = model.atom_sel;
   coot::util::remove_wrong_cis_peptides(asc.mol);
   mmdb::Manager *mol = asc.mol;
   bool mol_needs_deleting = false; // unless mol is reassigned...

   // BANDICOOT v0.2 (Phase 3): the three write options below used to apply to
   // the PDB branch ONLY -- the mmCIF branch ignored all of them. Two of them
   // are user-facing checkboxes in the write-file dialog, so ticking "no
   // hydrogens" and saving as mmCIF silently wrote the hydrogens anyway.
   // Predates the gemmi work; fixed here by hoisting the stripping out of the
   // PDB branch so both formats honour it.
   if (! write_hydrogens) {
      mmdb::Manager *n = new mmdb::Manager;
      n->Copy(mol, mmdb::MMDBFCM_All);
      coot::heterogeneity::copy_atom_ids(mol, n);  // a copy does not carry them
      coot::delete_hydrogens_from_mol(n);
      if (mol_needs_deleting) delete mol;
      mol = n;
      mol_needs_deleting = true;
   }

   if (! write_aniso_records) {
      mmdb::Manager *n = new mmdb::Manager;
      n->Copy(mol, mmdb::MMDBFCM_All);
      coot::heterogeneity::copy_atom_ids(mol, n);
      coot::delete_aniso_records_from_atoms(n);
      if (mol_needs_deleting) delete mol;
      mol = n;
      mol_needs_deleting = true;
   }

   if (write_as_cif_flag) {

      // BANDICOOT v0.2 (Phase 3): mmCIF is written by gemmi.
      //
      // copy_from_mmdb -> update_mmcif_block -> write. A COPY of the retained
      // document is updated -- the retained one is const and untouched -- so
      // every category Bandicoot does not regenerate reaches the file exactly
      // as it was read. (This comment said "updated IN PLACE" until 2026-08-26;
      // that stopped being true on 2026-08-17, when in-place editing was found
      // to be putting _atom_site back into the retained document on every
      // backup.) mmdb's own WriteCIFASCII
      // re-synthesised from a hard-coded tag list and turned 65 categories
      // into 15; that is what this replaces.
      //
      // Note write_conect_records is deliberately NOT honoured here: CONECT is
      // a PDB record type with no mmCIF equivalent (connectivity lives in
      // struct_conn, which is passed through), so there is nothing to strip.
      //
      // There is NO fallback to mmdb's WriteCIFASCII, deliberately.
      //
      // This used to fall back to the old writer on failure, reasoning that a
      // save doing nothing was worse than a save in a poorer format. That was
      // a false choice: any save that silently does something other than what
      // the user asked for is bad, and the fallback is exactly that -- it
      // reports SUCCESS while writing 24 categories in mmdb's obsolete NDB
      // dialect where this path writes 77 faithfully. The user is told their
      // file is saved; it is saved as something else.
      //
      // The third road is to fail LOUDLY. Return non-zero and let the caller
      // say so: save_coordinates() and make_backup() both already raise a
      // dialog on a non-zero return, and the fallback is precisely what kept
      // those from ever firing.
      //
      // The gemmi message goes to stdout rather than being plumbed upwards:
      // the dialog says the save failed, the terminal says why.
      std::string gemmi_message;
      coot::model_t to_write = (mol == asc.mol) ? model : coot::with_atoms(model, make_asc(mol));
      if (coot::write_coords_with_gemmi(to_write, filename, &gemmi_message)) {
         ierr = 0;
      } else {
         // Not "no file was written": the writer can fail after opening the
         // output (a gzclose() error, say), so what is on disk may be absent,
         // truncated or complete-but-unflushed. None of those is a saved copy.
         std::cout << "ERROR:: mmCIF write FAILED for " << filename << ": "
                   << gemmi_message << std::endl;
         std::cout << "ERROR:: " << filename << " must not be relied on as a "
                   << "saved copy -- it may be missing or incomplete."
                   << std::endl;
         ierr = 1;
      }

   } else {

      // write_hydrogens and write_aniso_records are handled above, before the
      // format branch, so that mmCIF honours them too. write_conect_records is
      // PDB-only: CONECT has no mmCIF equivalent.

      if (model.hierarchy.should_write())
         std::cout << "WARNING:: " << filename << " is written in PDB format, which cannot hold "
                   << "the heterogeneity hierarchy: it is not in the file" << std::endl;
      if (! write_conect_records) {
	 mmdb::Manager *n = new mmdb::Manager;
	 n->Copy(mol, mmdb::MMDBFCM_All);
	 // Eugene's magic code
	 n->Delete ( mmdb::MMDBFCM_SC );
	 mol = n;
	 mol_needs_deleting = true;
      }

      coot::util::remove_long_links(mol, 2.1);
      
      // we need to put the hydrogen names back to how they used to be
      // when we read in the pdb file and then put them put them back
      // to how they currently are!

      int udd_old = mol->GetUDDHandle(mmdb::UDR_ATOM, "initial hydrogen name");
      int udd_new = mol->GetUDDHandle(mmdb::UDR_ATOM, "new hydrogen name");
//       std::cout << "udd_old: " << udd_old << std::endl;
//       std::cout << "udd_new: " << udd_new << std::endl;
      char *str;
      if (udd_old > 0 && udd_new > 0) { 
	 for (int i=0; i<asc.n_selected_atoms; i++) {
	    str = 0; 
	    if (asc.atom_selection[i]->GetUDData(udd_old, str) == mmdb::UDDATA_Ok) {
// 	       std::cout << "pre  UDD: " << asc.atom_selection[i]
// 			  << " gave udd str: " << str << std::endl;
	       asc.atom_selection[i]->SetAtomName(str);
	    } else {
	       // not a hydrogen, probably
	    }
	 }
      }
      ierr = mol->WritePDBASCII(filename.c_str());
      // now put the names back
      if (udd_old > 0 && udd_new > 0) { 
      	 for (int i=0; i<asc.n_selected_atoms; i++) {
	    str = 0; 
      	    if (asc.atom_selection[i]->GetUDData(udd_new, str) == mmdb::UDDATA_Ok) { 
       	       asc.atom_selection[i]->SetAtomName(str);
//        	       std::cout << "post UDD: " << asc.atom_selection[i]
//        			 << " gave udd str: " << str << std::endl;
	    } else {
	       // not a hydrogen, probably
       	    }
       	 }
      }
   }

   if (mol_needs_deleting)
      delete mol;
   
   return ierr; 
}


void
coot::delete_hydrogens_from_mol(mmdb::Manager *mol) {

   for(int imod = 1; imod<=mol->GetNumberOfModels(); imod++) {
      mmdb::Model *model_p = mol->GetModel(imod);
      mmdb::Chain *chain_p;
      int nchains = model_p->GetNumberOfChains();
      for (int ichain=0; ichain<nchains; ichain++) {
	 chain_p = model_p->GetChain(ichain);
	 int nres = chain_p->GetNumberOfResidues();
	 mmdb::Residue *residue_p;
	 mmdb::Atom *at;
	 for (int ires=0; ires<nres; ires++) { 
	    residue_p = chain_p->GetResidue(ires);
	    int n_atoms = residue_p->GetNumberOfAtoms();
	    bool deleted = 0;
	    for (int iat=0; iat<n_atoms; iat++) {
	       at = residue_p->GetAtom(iat);
	       std::string ele(at->element);
	       if (is_hydrogen(ele)) {
		  // delete this atom
		  deleted = 1;
		  residue_p->DeleteAtom(iat);
	       }
	    }
	    if (deleted)
	       residue_p->TrimAtomTable();
	 }
      }
   }
}


void
coot::delete_aniso_records_from_atoms(mmdb::Manager *mol) {

   std::cout << "ASET_Anis_tFac " << mmdb::ASET_Anis_tFac << " " << ~mmdb::ASET_Anis_tFac << std::endl;
   for(int imod = 1; imod<=mol->GetNumberOfModels(); imod++) {
      mmdb::Model *model_p = mol->GetModel(imod);
      mmdb::Chain *chain_p;
      int nchains = model_p->GetNumberOfChains();
      for (int ichain=0; ichain<nchains; ichain++) {
	 chain_p = model_p->GetChain(ichain);
	 int nres = chain_p->GetNumberOfResidues();
	 mmdb::Residue *residue_p;
	 mmdb::Atom *at;
	 for (int ires=0; ires<nres; ires++) { 
	    residue_p = chain_p->GetResidue(ires);
	    int n_atoms = residue_p->GetNumberOfAtoms();
	    for (int iat=0; iat<n_atoms; iat++) {
	       at = residue_p->GetAtom(iat);
	       // BOTH flags, not just ASET_Anis_tFac. gemmi's copy_to_mmdb marks
	       // anisotropic atoms with ASET_Anis_tFSigma (see adjustment 10 in
	       // gemmi-coords.cc), and copy_from_mmdb reads that flag back when
	       // writing mmCIF -- so clearing only tFac would strip ANISOU from a
	       // PDB save while still emitting _atom_site_anisotrop on an mmCIF
	       // save, from the same "no anisotropic records" checkbox.
	       at->WhatIsSet &=  ~mmdb::ASET_Anis_tFac;
	       at->WhatIsSet &=  ~mmdb::ASET_Anis_tFSigma;
	    }
	 }
      }
   }
}


// This is here because it's an mmdb function. There is nothing
// coordinates related here. Perhaps this should be a coot-utils
// function?

std::vector<std::string>
coot::get_compound_lines(mmdb::Manager *mol) {

   std::vector<std::string> compound_lines;

   access_mol *am = static_cast<access_mol *>(mol); // causes indent problem

   const mmdb::Title *tt = am->GetTitle();
   mmdb::Title *ttmp = const_cast<mmdb::Title *>(tt);
   access_title *at = static_cast<access_title *> (ttmp);
   mmdb::TitleContainer *compound = at->GetCompound();
   int cl = compound->Length();

   if (cl > 0) {
      for(int i=0; i<cl; i++)  {
	 mmdb::Compound *CLine = mmdb::PCompound(compound->GetContainerClass(i));
	 if (CLine) {
	    std::string line(CLine->Line);
	    compound_lines.push_back(line);
	 }
      }
   }
   return compound_lines;
}


// This is here because it's an mmdb function. There is nothing
// coordinates related here. Perhaps this should be a coot-utils
// function?
std::string coot::get_title(mmdb::Manager *mol) {

   std::string tt;

   char *title = new char[10240];

   char *t = mol->GetStructureTitle(title);

   if (t) {
      tt = std::string(t);
   }
   delete [] title;

   return tt;
}
