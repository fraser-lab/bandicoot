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

#include <map>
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
         //! Set by an edit of the scheme, or of which node an atom belongs to.
         bool edited = false;
         //! The logic was edited by hand since the last logic_sweep(), which
         //! would replace it. Not written.
         bool logic_hand_edited = false;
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

      //! The parent of node \a id, "" for a root or an unknown node.
      std::string parent_of(const hierarchy_t &h, const std::string &id);

      //! \a id and every node below it.
      std::set<std::string> subtree(const hierarchy_t &h, const std::string &id);

      //! Set the per-atom id of \a at (registering the id on \a mol if needed).
      void set_atom_id(mmdb::Manager *mol, mmdb::Atom *at, const std::string &id);

      //! The number of atoms of \a mol in each node.
      std::map<std::string, int> atom_counts(mmdb::Manager *mol);

      // ---- editing. Each marks \a h edited.

      //! Replace the logic with what the tree implies: each node excludes the
      //! siblings listed after it, and everything below them.
      void logic_sweep(hierarchy_t &h);

      //! A new node under \a parent, with the first letter A-Z not in use as
      //! its id. Returns the id, or "" if \a parent is unknown or the letters
      //! are used up. Followed by a logic sweep.
      std::string add_child(hierarchy_t &h, const std::string &parent);

      //! A new node \a id under \a parent (a root if \a parent is ""). No
      //! sweep: the caller decides.
      void add_node(hierarchy_t &h, const std::string &id, const std::string &parent);

      //! Make \a child (and its subtree) a child of \a parent. Refuses (with
      //! the reason in \a why) to move a root or to put a node under itself or
      //! under its own subtree. Followed by a logic sweep.
      bool connect(hierarchy_t &h, const std::string &parent, const std::string &child,
                   std::string *why);

      //! Remove node \a id. With \a with_children its subtree goes too;
      //! otherwise its children move up to its parent. Refuses a root and any
      //! node removed that has atoms. Followed by a logic sweep.
      bool erase(hierarchy_t &h, mmdb::Manager *mol, const std::string &id,
                 bool with_children, std::string *why);

      //! Give node \a from the id \a to, in the tree, the logic and the atoms.
      bool rename(hierarchy_t &h, mmdb::Manager *mol, const std::string &from,
                  const std::string &to, std::string *why);

      //! Letters A-Z not in use as node ids.
      std::vector<std::string> free_ids(const hierarchy_t &h);

      //! Set the name or details ("name", "details") of node \a id.
      void set_node_text(hierarchy_t &h, const std::string &id, const std::string &field,
                         const std::string &value);

      //! Make \a excluded the nodes \a id may not coexist with: \a id is taken
      //! out of every rule and one rule of its own lists them (none when
      //! \a excluded is empty). Marks the logic hand-edited; no sweep.
      void set_node_logic(hierarchy_t &h, const std::string &id,
                          const std::vector<std::string> &excluded);

      // ---- keeping the scheme in step with edits to the atoms

      //! \a atoms are now conformer \a altloc: put them in the node of that
      //! id, creating it under \a parent if there is none. Returns whether a
      //! node was made (the caller then sweeps).
      bool place_conformer(hierarchy_t &h, mmdb::Manager *mol,
                           const std::vector<mmdb::Atom *> &atoms,
                           const std::string &altloc, const std::string &parent);

      //! \a atoms lost their altLoc (alt confs merged): move them to the
      //! parent of their node.
      void merge_conformer(hierarchy_t &h, mmdb::Manager *mol,
                           const std::vector<mmdb::Atom *> &atoms);

      //! Give every atom of \a mol that has no id one: that of an atom of the
      //! same residue and altLoc if there is one, else for an altLoc the node
      //! of that id (made under the root if missing), else the root. Returns
      //! whether a node was made.
      bool assign_missing_ids(hierarchy_t &h, mmdb::Manager *mol);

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
