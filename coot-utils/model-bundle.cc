/* coot-utils/model-bundle.cc
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or (at
 * your option) any later version.
 */

#include "model-bundle.hh"
#include "mmcif-document.hh"

coot::model_t
coot::read_model(const std::string &file_name,
                 bool allow_duplseqnum,
                 bool verbose,
                 bool convert_to_v2_atom_names) {

   std::shared_ptr<mmcif_document_t> doc;
   atom_selection_container_t asc = get_atom_selection(file_name, allow_duplseqnum, verbose,
                                                       convert_to_v2_atom_names, &doc);
   if (asc.read_success != 1) {
      model_t m;
      m.atom_sel = asc;
      m.doc = doc;
      return m;
   }
   return model_from(asc, doc);
}

coot::model_t
coot::model_from(const atom_selection_container_t &atom_sel,
                 std::shared_ptr<const mmcif_document_t> doc) {

   model_t m;
   m.atom_sel = atom_sel;
   m.doc = doc;
   m.hierarchy = heterogeneity::hierarchy_for_model(doc.get(), atom_sel.mol,
                                                    &m.hierarchy_problems);
   if (m.hierarchy.empty())
      m.hierarchy = heterogeneity::make_flat(atom_sel.mol);
   return m;
}

coot::model_t
coot::with_atoms(const model_t &m, const atom_selection_container_t &atom_sel) {
   model_t r = m;
   r.atom_sel = atom_sel;
   return r;
}

coot::model_t
coot::copy_model(const model_t &m) {
   model_t r = m;
   if (m.atom_sel.mol) {
      mmdb::Manager *n = new mmdb::Manager;
      n->Copy(m.atom_sel.mol, mmdb::MMDBFCM_All);
      heterogeneity::copy_atom_ids(m.atom_sel.mol, n);  // a copy does not carry them
      r.atom_sel = make_asc(n);
   }
   return r;
}
