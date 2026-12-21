/* coot-utils/model-bundle.hh
 *
 * Bandicoot: a model together with everything that has to travel with it.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or (at
 * your option) any later version.
 */

#ifndef COOT_MODEL_BUNDLE_HH
#define COOT_MODEL_BUNDLE_HH

#include <memory>
#include <string>
#include <vector>

#include "atom-selection-container.hh"
#include "heterogeneity-hierarchy.hh"

namespace coot {

   // Forward declaration only: mmcif-document.hh is the one gemmi-aware header.
   struct mmcif_document_t;

   //! The atoms of a model, the document they were read from, and the
   //! model's heterogeneity scheme.
   //
   //! Reading fills all of it, writing takes all of it and copying copies all
   //! of it, so that a caller cannot pass on some parts and silently drop the
   //! rest. A new kind of per-model data belongs here, with its read, write
   //! and copy.
   struct model_t {
      atom_selection_container_t atom_sel;
      //! The source document, never modified; null if the model was not read
      //! from mmCIF.
      std::shared_ptr<const mmcif_document_t> doc;
      heterogeneity::hierarchy_t hierarchy;
      //! Why the file's heterogeneity scheme could not be used, in which case
      //! the hierarchy is a synthesised one; empty otherwise.
      std::vector<std::string> hierarchy_problems;
   };

   //! Read a coordinate file. The read failed unless atom_sel.read_success
   //! is 1.
   model_t read_model(const std::string &file_name,
                      bool allow_duplseqnum,
                      bool verbose,
                      bool convert_to_v2_atom_names);

   //! A model from atoms already read and the document they came from (null
   //! if none). The heterogeneity scheme is taken from \a doc, or synthesised.
   model_t model_from(const atom_selection_container_t &atom_sel,
                      std::shared_ptr<const mmcif_document_t> doc);

   //! The same model with other atoms, for writing a variant of it (a
   //! symmetry mate, a stripped copy). The atoms are not owned.
   model_t with_atoms(const model_t &m, const atom_selection_container_t &atom_sel);

   //! An independent copy: new atoms, carrying their heterogeneity ids, with
   //! the same document and a copy of the scheme.
   model_t copy_model(const model_t &m);
}

#endif // COOT_MODEL_BUNDLE_HH
