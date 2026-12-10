/* coot-utils/heterogeneity-hierarchy.hh
 *
 * Bandicoot: the hierarchical heterogeneity scheme of a model
 * (_pdbx_heterogeneity_hierarchy, _pdbx_state_coexistence and the per-atom
 * _atom_site.pdbx_heterogeneity_id).
 *
 * The scheme is held on the molecule, parsed, and written back from there: a
 * file's scheme is never passed through unread. A scheme that cannot be
 * interpreted is not attached to the molecule; a flat one stands in for it.
 *
 * Every category and tag name of the scheme lives in the .cc, together with
 * the code that reads and writes them, so that a change to the scheme is a
 * change to that one file plus, at most, a field here.
 *
 * The per-atom id is attached to each mmdb atom as user-defined data (a
 * string), so it travels with the atom through in-place edits. mmdb does NOT
 * copy user-defined data when atoms or managers are copied; any code that
 * builds a new atom from an old one has to carry the id across itself.
 *
 * Portable: mmdb, std and (in the .cc only) gemmi. No molecule_class_info_t,
 * no graphics_info_t. gemmi types are forward-declared, as mmcif-document.hh
 * is the one header allowed to include gemmi.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or (at
 * your option) any later version.
 */

#ifndef COOT_HETEROGENEITY_HIERARCHY_HH
#define COOT_HETEROGENEITY_HIERARCHY_HH

#include <set>
#include <string>
#include <vector>
#include <mmdb2/mmdb_manager.h>

namespace gemmi { namespace cif { struct Block; } }

namespace coot {
   struct mmcif_document_t;
   namespace heterogeneity {

      //! One CIF value: text, or one of the two CIF nulls.
      //
      //! The null is kept as written ('.' or '?') so that writing the value
      //! back gives the same token.
      struct cif_value_t {
         std::string text;
         char null_kind = 0;   //!< 0 for a value, else '.' or '?'
         bool is_null() const { return null_kind != 0; }
      };

      //! A row of the hierarchy tree.
      struct node_t {
         cif_value_t id, name, parent, details;
         bool is_root() const { return parent.is_null(); }
      };

      //! A row of the coexistence logic.
      //
      //! The rule is stored as written; only its node references are checked
      //! here. What a rule means is not interpreted.
      struct rule_t {
         cif_value_t id, rule, heterogeneity_id, heterogeneity_ids, description;
         //! heterogeneity_ids split into node ids
         std::vector<std::string> ids;
      };

      //! The scheme of one model.
      //
      //! A model always has one. When its file supplied none that could be
      //! used, it has a flat one synthesised from the alternate conformations:
      //! a root, and one node per altLoc, the altLocs mutually exclusive.
      //! Only a scheme the file supplied, or one the user has edited, is
      //! written out; a synthesised one is a stand-in, not data.
      struct hierarchy_t {
         enum class origin_t { synthesised, from_file };
         origin_t origin = origin_t::synthesised;
         //! Set by an edit of the scheme itself (not by an edit of the atoms).
         bool edited = false;
         bool should_write() const { return origin == origin_t::from_file || edited; }

         std::vector<node_t> nodes;
         std::vector<rule_t> rules;
         //! Column names as read (the part after the '.'), in file order, so
         //! the categories are written back with the columns they came with.
         std::vector<std::string> node_tags, rule_tags;
         //! A one-row category may be written as key-value pairs, not a loop.
         bool nodes_as_pairs = false;
         bool rules_as_pairs = false;

         bool empty() const { return nodes.empty() && rules.empty(); }
         bool has_node(const std::string &id) const;
      };

      //! Is \a short_name (the part of an _atom_site tag after the '.') the
      //! per-atom heterogeneity column?
      bool is_atom_column(const std::string &short_name);

      //! The per-atom id of \a at, or "" if it has none. \a handle is from
      //! atom_id_handle(); 0 means the manager carries no ids.
      std::string atom_id(mmdb::Atom *at, int handle);
      int atom_id_handle(mmdb::Manager *mol);

      //! Remove every atom's id (the hierarchy was not attached).
      void clear_atom_ids(mmdb::Manager *mol);

      //! Copy the ids of \a from onto \a to, atom by atom.
      //
      //! For a manager made with mmdb::Manager::Copy(), whose atom table is in
      //! the same order as its source's. Does nothing if the two differ in
      //! atom count.
      void copy_atom_ids(mmdb::Manager *from, mmdb::Manager *to);

      //! Read the per-atom ids from the _atom_site loop of \a block onto the
      //! atoms of \a mol.
      //
      //! Must run right after gemmi::copy_to_mmdb(), while each mmdb atom's
      //! serial number is still its _atom_site.id. Does nothing if the file
      //! has no such column. If the ids cannot be matched to atoms (for
      //! example _atom_site.id is not unique), no atom gets one, and the
      //! reason is printed.
      void read_atom_ids(gemmi::cif::Block &block, mmdb::Manager *mol);

      //! Read the tree and the logic from \a block.
      //
      //! Returns an empty hierarchy if the block has neither category.
      //! Problems with the shape of the categories themselves (a missing
      //! required column, an unsupported one) are appended to \a problems.
      hierarchy_t read_hierarchy(gemmi::cif::Block &block,
                                 std::vector<std::string> *problems);

      //! The scheme of a model just read, ready to attach to it.
      //
      //! Reads it from \a doc (null for a model not read from mmCIF) and
      //! checks it against the atoms of \a mol. If it cannot be used, the
      //! reasons go to \a problems, the atoms' ids are removed, and an empty
      //! hierarchy is returned: an unusable scheme is never attached.
      hierarchy_t hierarchy_for_model(const mmcif_document_t *doc, mmdb::Manager *mol,
                                      std::vector<std::string> *problems);

      //! The flat scheme of \a mol, and the matching id on every atom.
      //
      //! The root is "Base"; each altLoc letter is a node under it, named
      //! for the letter, and the letters exclude one another. An atom with no
      //! altLoc belongs to the root.
      hierarchy_t make_flat(mmdb::Manager *mol);

      //! Bring a synthesised, unedited scheme up to date with the atoms of
      //! \a mol, whose altLocs may have changed. Any other scheme is left
      //! alone.
      void sync_flat(hierarchy_t &h, mmdb::Manager *mol);

      //! The node ids of \a h in tree order: each root, then its subtrees
      //! depth first, children in the order they are listed. A node that is
      //! not reachable from a root comes after the rest.
      std::vector<std::string> node_order(const hierarchy_t &h);

      //! The nodes shown when the state \a selected is chosen: the node and
      //! its ancestors, and its descendants if \a include_children. Every
      //! node when \a selected is empty or not a node of \a h.
      std::set<std::string> visible_nodes(const hierarchy_t &h, const std::string &selected,
                                          bool include_children);

      //! Everything that makes \a h unusable with the atoms of \a mol.
      //
      //! Empty when the hierarchy can be used. Also reports atoms that carry
      //! ids when \a h is empty.
      std::vector<std::string> validate(const hierarchy_t &h, mmdb::Manager *mol);

      //! Write \a h into \a block, replacing the categories in place, or
      //! remove them if \a h is null or empty.
      void write_hierarchy(const hierarchy_t *h, gemmi::cif::Block &block);

      //! Add the per-atom id column to the _atom_site loop of \a block, which
      //! was just regenerated from \a mol.
      //
      //! Rows are matched to atoms by order, and each match is checked. Returns
      //! false (with \a message) if they do not line up, in which case the
      //! block is left without the column.
      bool write_atom_ids(mmdb::Manager *mol, gemmi::cif::Block &block,
                          std::string *message);
   }
}

#endif // COOT_HETEROGENEITY_HIERARCHY_HH
