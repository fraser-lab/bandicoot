/* coot-utils/heterogeneity-hierarchy.cc
 *
 * Bandicoot: reading, checking and writing the hierarchical heterogeneity
 * scheme. All of the scheme's category and tag names are in this file.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or (at
 * your option) any later version.
 */

#include <algorithm>
#include <functional>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <map>
#include <stdexcept>

#include <gemmi/cifdoc.hpp>

#include "heterogeneity-hierarchy.hh"
#include "mmcif-document.hh"

namespace {

   // The scheme's names. The column sets are fixed: a new column is a change
   // to the scheme and needs code here, so an unknown one is reported rather
   // than carried.
   const char *tree_category  = "_pdbx_heterogeneity_hierarchy.";
   const char *logic_category = "_pdbx_state_coexistence.";
   const char *atom_column    = "pdbx_heterogeneity_id";
   const char *udd_name       = "pdbx_heterogeneity_id";

   const std::vector<std::string> tree_columns  = { "id", "name", "parent", "details" };
   const std::vector<std::string> tree_required = { "id", "parent" };
   const std::vector<std::string> logic_columns = { "id", "rule", "heterogeneity_id",
                                                    "heterogeneity_ids", "description" };
   const std::vector<std::string> logic_required = { "rule", "heterogeneity_id",
                                                     "heterogeneity_ids" };

   // The only coexistence rule there is so far.
   const std::string rule_not = "NOT";

   // The root of a synthesised scheme, named as the schemes in deposited
   // files name theirs.
   const std::string flat_root_id   = "Base";
   const std::string flat_root_name = "base_state";

   // Separator in heterogeneity_ids.
   const char id_list_separator = ',';

   bool contains(const std::vector<std::string> &v, const std::string &s) {
      return std::find(v.begin(), v.end(), s) != v.end();
   }

   coot::heterogeneity::cif_value_t value_of(const std::string &raw) {
      coot::heterogeneity::cif_value_t v;
      if (gemmi::cif::is_null(raw))
         v.null_kind = raw[0];
      else
         v.text = gemmi::cif::as_string(raw);
      return v;
   }

   // A value written bare unless CIF syntax needs quotes. gemmi's quote() is
   // more cautious than that (it quotes any '_'), which would change values
   // that were written bare in the file they came from.
   std::string cif_token(const std::string &text) {
      bool bare = ! text.empty() && ! gemmi::cif::is_null(text);
      if (bare) {
         const char c0 = text[0];
         if (c0 == '_' || c0 == '#' || c0 == '$' || c0 == '\'' || c0 == '"' ||
             c0 == '[' || c0 == ']' || c0 == ';')
            bare = false;
      }
      for (char c : text)
         if (c == ' ' || c == '\t' || c == '\n' || c == '\r') bare = false;
      if (bare) {
         std::string lc = text;
         std::transform(lc.begin(), lc.end(), lc.begin(), ::tolower);
         for (const char *w : { "data_", "save_", "loop_", "global_", "stop_" })
            if (lc.compare(0, std::strlen(w), w) == 0) bare = false;
      }
      return bare ? text : gemmi::cif::quote(text);
   }

   std::string token_of(const coot::heterogeneity::cif_value_t &v) {
      if (v.is_null()) return std::string(1, v.null_kind);
      return cif_token(v.text);
   }

   std::string trimmed(const std::string &s) {
      size_t b = s.find_first_not_of(" \t");
      if (b == std::string::npos) return std::string();
      size_t e = s.find_last_not_of(" \t");
      return s.substr(b, e - b + 1);
   }

   std::vector<std::string> split_ids(const std::string &s) {
      std::vector<std::string> r;
      std::string::size_type start = 0;
      while (true) {
         std::string::size_type p = s.find(id_list_separator, start);
         r.push_back(trimmed(s.substr(start, p == std::string::npos ? std::string::npos : p - start)));
         if (p == std::string::npos) break;
         start = p + 1;
      }
      return r;
   }

   // The real (non-TER) atoms of a manager, in model/chain/residue/atom order:
   // the order gemmi's copy_from_mmdb() walks, and so the order of the
   // _atom_site rows written from it.
   std::vector<mmdb::Atom *> atoms_in_order(mmdb::Manager *mol) {
      std::vector<mmdb::Atom *> v;
      if (! mol) return v;
      for (int imod = 1; imod <= mol->GetNumberOfModels(); imod++) {
         mmdb::Model *model = mol->GetModel(imod);
         if (! model) continue;
         for (int ich = 0; ich < model->GetNumberOfChains(); ich++) {
            mmdb::Chain *chain = model->GetChain(ich);
            if (! chain) continue;
            for (int ires = 0; ires < chain->GetNumberOfResidues(); ires++) {
               mmdb::Residue *res = chain->GetResidue(ires);
               if (! res) continue;
               for (int iat = 0; iat < res->GetNumberOfAtoms(); iat++) {
                  mmdb::Atom *at = res->GetAtom(iat);
                  if (at && ! at->isTer())
                     v.push_back(at);
               }
            }
         }
      }
      return v;
   }

   std::string atom_label(mmdb::Atom *at) {
      std::string s = at->GetChainID();
      s += "/" + std::to_string(at->GetSeqNum());
      std::string ic = at->GetInsCode();
      if (! ic.empty()) s += ic;
      s += "/" + trimmed(at->name);
      std::string alt = at->altLoc;
      if (! alt.empty()) s += "," + alt;
      return s;
   }

   int register_handle(mmdb::Manager *mol) {
      int h = mol->GetUDDHandle(mmdb::UDR_ATOM, udd_name);
      if (h <= 0)
         h = mol->RegisterUDString(mmdb::UDR_ATOM, udd_name);
      return h;
   }

   // The rows of one category, each as raw tokens by column name.
   struct category_rows_t {
      bool present = false;
      bool as_pairs = false;
      std::vector<std::string> tags;                         // short names, file order
      std::vector<std::map<std::string, std::string> > rows;  // raw tokens
   };

   category_rows_t read_category(gemmi::cif::Block &block, const std::string &cat) {
      category_rows_t c;
      gemmi::cif::Table t = block.find_mmcif_category(cat);
      if (! t.ok()) return c;
      c.present = true;
      c.as_pairs = (t.loop_item == nullptr);
      gemmi::cif::Table::Row tags = t.tags();
      for (size_t i = 0; i < tags.size(); i++)
         c.tags.push_back(tags[i].substr(cat.size()));
      for (size_t r = 0; r < t.length(); r++) {
         gemmi::cif::Table::Row row = t[int(r)];
         std::map<std::string, std::string> m;
         for (size_t i = 0; i < c.tags.size(); i++)
            m[c.tags[i]] = row[i];
         c.rows.push_back(m);
      }
      return c;
   }

   void check_columns(const category_rows_t &c, const std::string &cat,
                      const std::vector<std::string> &known,
                      const std::vector<std::string> &required,
                      std::vector<std::string> *problems) {
      if (! problems) return;
      for (const std::string &t : c.tags)
         if (! contains(known, t))
            problems->push_back("unsupported column " + cat + t);
      for (const std::string &t : required)
         if (! contains(c.tags, t))
            problems->push_back("missing column " + cat + t);
   }

   coot::heterogeneity::cif_value_t field(const std::map<std::string, std::string> &row,
                                          const std::string &tag) {
      std::map<std::string, std::string>::const_iterator it = row.find(tag);
      if (it == row.end()) {
         coot::heterogeneity::cif_value_t v;
         v.null_kind = '?';
         return v;
      }
      return value_of(it->second);
   }

   // Write one category from rows of tokens, in place.
   void write_category(gemmi::cif::Block &block, const std::string &cat,
                       const std::vector<std::string> &tags,
                       const std::vector<std::vector<std::string> > &rows,
                       bool as_pairs) {
      if (rows.empty()) {
         gemmi::cif::Table t = block.find_mmcif_category(cat);
         if (t.ok()) t.erase();
         return;
      }
      if (as_pairs && rows.size() == 1) {
         // set_pair replaces each value where it stands
         for (size_t i = 0; i < tags.size(); i++)
            block.set_pair(cat + tags[i], rows[0][i]);
         return;
      }
      // replaces the category where it stands, or adds it at the end
      gemmi::cif::Loop &loop = block.init_mmcif_loop(cat, tags);
      for (const std::vector<std::string> &row : rows)
         loop.values.insert(loop.values.end(), row.begin(), row.end());
   }
}


bool
coot::heterogeneity::hierarchy_t::has_node(const std::string &id) const {
   for (const node_t &n : nodes)
      if (! n.id.is_null() && n.id.text == id)
         return true;
   return false;
}

bool
coot::heterogeneity::is_atom_column(const std::string &short_name) {
   return short_name == atom_column;
}

int
coot::heterogeneity::atom_id_handle(mmdb::Manager *mol) {
   if (! mol) return 0;
   int h = mol->GetUDDHandle(mmdb::UDR_ATOM, udd_name);
   return h > 0 ? h : 0;
}

std::string
coot::heterogeneity::atom_id(mmdb::Atom *at, int handle) {
   if (! at || handle <= 0) return std::string();
   char *s = nullptr;
   std::string r;
   if (at->GetUDData(handle, s) == mmdb::UDDATA_Ok && s)
      r = s;
   delete [] s;
   return r;
}

void
coot::heterogeneity::clear_atom_ids(mmdb::Manager *mol) {
   int h = atom_id_handle(mol);
   if (h <= 0) return;
   for (mmdb::Atom *at : atoms_in_order(mol))
      at->PutUDData(h, "");
}

void
coot::heterogeneity::copy_atom_ids(mmdb::Manager *from, mmdb::Manager *to) {
   int h_from = atom_id_handle(from);
   if (h_from <= 0 || ! to) return;
   mmdb::PPAtom a_from = nullptr, a_to = nullptr;
   int n_from = 0, n_to = 0;
   from->GetAtomTable(a_from, n_from);
   to->GetAtomTable(a_to, n_to);
   if (n_from != n_to) {
      std::cout << "WARNING:: heterogeneity ids not copied: " << n_from
                << " atoms in the source, " << n_to << " in the copy" << std::endl;
      return;
   }
   int h_to = register_handle(to);
   for (int i = 0; i < n_from; i++) {
      if (! a_from[i] || ! a_to[i] || a_from[i]->isTer()) continue;
      std::string id = atom_id(a_from[i], h_from);
      if (! id.empty())
         a_to[i]->PutUDData(h_to, id.c_str());
   }
}

void
coot::heterogeneity::read_atom_ids(gemmi::cif::Block &block, mmdb::Manager *mol) {

   if (! mol) return;
   gemmi::cif::Table t = block.find("_atom_site.", { "id", std::string("?") + atom_column });
   if (! t.ok() || ! t.has_column(1)) return;   // no per-atom column

   // _atom_site.id is the category's key, and gemmi carries it to each mmdb
   // atom as its serial number, so it is what joins a row to its atom.
   std::map<int, std::string> by_id;
   bool usable = true;
   for (size_t r = 0; r < t.length(); r++) {
      gemmi::cif::Table::Row row = t[int(r)];
      int id = 0;
      try {
         size_t used = 0;
         std::string s = gemmi::cif::as_string(row[0]);
         id = std::stoi(s, &used);
         if (used != s.size()) throw std::invalid_argument(s);
      }
      catch (const std::exception &) {
         std::cout << "WARNING:: heterogeneity ids not read: _atom_site.id "
                   << row[0] << " is not an integer" << std::endl;
         usable = false;
         break;
      }
      std::string v = gemmi::cif::is_null(row[1]) ? std::string() : gemmi::cif::as_string(row[1]);
      if (! by_id.insert(std::make_pair(id, v)).second) {
         std::cout << "WARNING:: heterogeneity ids not read: _atom_site.id " << id
                   << " is not unique" << std::endl;
         usable = false;
         break;
      }
   }

   int h = register_handle(mol);   // registered even when unusable: the column was there
   if (! usable) return;

   for (mmdb::Atom *at : atoms_in_order(mol)) {
      std::map<int, std::string>::const_iterator it = by_id.find(at->serNum);
      if (it != by_id.end() && ! it->second.empty())
         at->PutUDData(h, it->second.c_str());
   }
}

coot::heterogeneity::hierarchy_t
coot::heterogeneity::read_hierarchy(gemmi::cif::Block &block,
                                    std::vector<std::string> *problems) {
   hierarchy_t h;

   category_rows_t tree = read_category(block, tree_category);
   if (tree.present) {
      check_columns(tree, tree_category, tree_columns, tree_required, problems);
      h.node_tags = tree.tags;
      h.nodes_as_pairs = tree.as_pairs;
      for (const std::map<std::string, std::string> &row : tree.rows) {
         node_t n;
         n.id      = field(row, "id");
         n.name    = field(row, "name");
         n.parent  = field(row, "parent");
         n.details = field(row, "details");
         h.nodes.push_back(n);
      }
   }

   category_rows_t logic = read_category(block, logic_category);
   if (logic.present) {
      check_columns(logic, logic_category, logic_columns, logic_required, problems);
      h.rule_tags = logic.tags;
      h.rules_as_pairs = logic.as_pairs;
      for (const std::map<std::string, std::string> &row : logic.rows) {
         rule_t r;
         r.id                = field(row, "id");
         r.rule              = field(row, "rule");
         r.heterogeneity_id  = field(row, "heterogeneity_id");
         r.heterogeneity_ids = field(row, "heterogeneity_ids");
         r.description       = field(row, "description");
         if (! r.heterogeneity_ids.is_null())
            r.ids = split_ids(r.heterogeneity_ids.text);
         h.rules.push_back(r);
      }
   }
   return h;
}

std::vector<std::string>
coot::heterogeneity::validate(const hierarchy_t &h, mmdb::Manager *mol) {

   std::vector<std::string> problems;
   const std::string tree(std::string(tree_category).substr(0, std::string(tree_category).size() - 1));
   const std::string logic(std::string(logic_category).substr(0, std::string(logic_category).size() - 1));

   // the atoms
   int handle = atom_id_handle(mol);
   std::vector<mmdb::Atom *> atoms = atoms_in_order(mol);
   std::size_t n_with = 0, n_without = 0, n_unknown = 0;
   std::string first_without, first_unknown;
   for (mmdb::Atom *at : atoms) {
      std::string id = atom_id(at, handle);
      if (id.empty()) {
         n_without++;
         if (first_without.empty()) first_without = atom_label(at);
      } else {
         n_with++;
         if (! h.has_node(id)) {
            n_unknown++;
            if (first_unknown.empty()) first_unknown = atom_label(at) + " (" + id + ")";
         }
      }
   }

   if (h.empty()) {
      if (n_with > 0)
         problems.push_back(std::to_string(n_with) + " atoms carry heterogeneity ids, but there is no "
                            + tree + " or " + logic);
      return problems;
   }

   // the tree
   if (h.nodes.empty()) {
      problems.push_back("there is no " + tree);
   } else {
      std::map<std::string, std::string> parent_of;
      std::size_t n_roots = 0;
      for (const node_t &n : h.nodes) {
         if (n.id.is_null() || n.id.text.empty()) {
            problems.push_back("a node of " + tree + " has no id");
            continue;
         }
         if (parent_of.find(n.id.text) != parent_of.end())
            problems.push_back("node " + n.id.text + " is defined more than once");
         parent_of[n.id.text] = n.is_root() ? std::string() : n.parent.text;
         if (n.is_root()) n_roots++;
      }
      if (n_roots == 0)
         problems.push_back("the hierarchy has no root (a node whose parent is . or ?)");
      if (n_roots > 1)
         problems.push_back("the hierarchy has " + std::to_string(n_roots) + " roots");
      for (const node_t &n : h.nodes)
         if (! n.is_root() && ! h.has_node(n.parent.text))
            problems.push_back("node " + n.id.text + " names a parent that does not exist ("
                               + n.parent.text + ")");
      // a parent chain longer than the number of nodes goes round in a circle
      for (const node_t &n : h.nodes) {
         if (n.id.is_null()) continue;
         std::string at = n.id.text;
         std::size_t steps = 0;
         while (! at.empty() && steps <= h.nodes.size()) {
            std::map<std::string, std::string>::const_iterator it = parent_of.find(at);
            if (it == parent_of.end()) break;
            at = it->second;
            steps++;
         }
         if (steps > h.nodes.size()) {
            problems.push_back("the parents of node " + n.id.text + " form a cycle");
            break;
         }
      }
   }

   // the logic: needed only where the tree branches, since a tree with no
   // alternatives has nothing to exclude
   bool branches = false;
   {
      std::map<std::string, int> n_children;
      for (const node_t &n : h.nodes)
         if (! n.is_root() && ++n_children[n.parent.text] > 1)
            branches = true;
   }
   if (h.rules.empty()) {
      if (branches)
         problems.push_back("there is no coexistence logic (" + logic + ")");
   } else {
      for (const rule_t &r : h.rules) {
         std::string which = r.id.is_null() ? std::string("a rule") : "rule " + r.id.text;
         if (r.rule.is_null() || r.rule.text != rule_not)
            problems.push_back(which + " is of an unsupported kind ("
                               + (r.rule.is_null() ? std::string(1, r.rule.null_kind) : r.rule.text) + ")");
         if (r.heterogeneity_id.is_null())
            problems.push_back(which + " names no node");
         else if (! h.has_node(r.heterogeneity_id.text))
            problems.push_back(which + " names a node that does not exist ("
                               + r.heterogeneity_id.text + ")");
         if (r.ids.empty())
            problems.push_back(which + " lists no nodes");
         for (const std::string &id : r.ids)
            if (id.empty())
               problems.push_back(which + " has an empty entry in its node list");
            else if (! h.has_node(id))
               problems.push_back(which + " names a node that does not exist (" + id + ")");
      }
   }

   // the atoms against the tree
   if (n_with == 0)
      problems.push_back("no atom carries a heterogeneity id");
   else if (n_without > 0)
      problems.push_back(std::to_string(n_without) + " of " + std::to_string(atoms.size())
                         + " atoms have no heterogeneity id (first: " + first_without + ")");
   if (n_unknown > 0)
      problems.push_back(std::to_string(n_unknown) + " atoms name a node that does not exist (first: "
                         + first_unknown + ")");
   return problems;
}

void
coot::heterogeneity::write_hierarchy(const hierarchy_t *h, gemmi::cif::Block &block) {

   std::vector<std::vector<std::string> > node_rows, rule_rows;
   std::vector<std::string> node_tags, rule_tags;
   if (h && ! h->empty()) {
      node_tags = h->node_tags.empty() ? tree_columns  : h->node_tags;
      rule_tags = h->rule_tags.empty() ? logic_columns : h->rule_tags;
      for (const node_t &n : h->nodes) {
         std::vector<std::string> row;
         for (const std::string &t : node_tags) {
            if      (t == "id")      row.push_back(token_of(n.id));
            else if (t == "name")    row.push_back(token_of(n.name));
            else if (t == "parent")  row.push_back(token_of(n.parent));
            else if (t == "details") row.push_back(token_of(n.details));
            else                     row.push_back("?");
         }
         node_rows.push_back(row);
      }
      for (const rule_t &r : h->rules) {
         std::vector<std::string> row;
         for (const std::string &t : rule_tags) {
            if      (t == "id")                row.push_back(token_of(r.id));
            else if (t == "rule")              row.push_back(token_of(r.rule));
            else if (t == "heterogeneity_id")  row.push_back(token_of(r.heterogeneity_id));
            else if (t == "heterogeneity_ids") row.push_back(token_of(r.heterogeneity_ids));
            else if (t == "description")       row.push_back(token_of(r.description));
            else                               row.push_back("?");
         }
         rule_rows.push_back(row);
      }
   }
   write_category(block, tree_category, node_tags, node_rows, h && h->nodes_as_pairs);
   write_category(block, logic_category, rule_tags, rule_rows, h && h->rules_as_pairs);
}

bool
coot::heterogeneity::write_atom_ids(mmdb::Manager *mol, gemmi::cif::Block &block,
                                    std::string *message) {

   gemmi::cif::Table tab = block.find_mmcif_category("_atom_site.");
   if (! tab.ok() || ! tab.loop_item) {
      if (message) *message = "no _atom_site loop to add heterogeneity ids to";
      return false;
   }
   gemmi::cif::Loop &loop = tab.loop_item->loop;
   const std::string tag = std::string("_atom_site.") + atom_column;
   if (loop.has_tag(tag)) return true;

   std::vector<mmdb::Atom *> atoms = atoms_in_order(mol);
   size_t nrows = loop.length(), width = loop.width();
   if (atoms.size() != nrows) {
      if (message) *message = "heterogeneity ids not written: " + std::to_string(nrows)
                              + " _atom_site rows for " + std::to_string(atoms.size()) + " atoms";
      return false;
   }

   // Rows follow the atoms' order; check that every pairing is the same atom.
   int c_name = loop.find_tag("_atom_site.label_atom_id");
   int c_alt  = loop.find_tag("_atom_site.label_alt_id");
   int c_seq  = loop.find_tag("_atom_site.auth_seq_id");
   if (c_name < 0 || c_seq < 0) {
      if (message) *message = "heterogeneity ids not written: _atom_site lacks the columns to match atoms";
      return false;
   }

   int handle = atom_id_handle(mol);
   std::vector<std::string> rebuilt;
   rebuilt.reserve((width + 1) * nrows);
   size_t n_written = 0;
   for (size_t r = 0; r < nrows; r++) {
      mmdb::Atom *at = atoms[r];
      std::string row_alt = c_alt >= 0 ? gemmi::cif::as_string(loop.val(r, (size_t) c_alt)) : "";
      if (gemmi::cif::as_string(loop.val(r, (size_t) c_name)) != trimmed(at->name) ||
          row_alt != std::string(at->altLoc) ||
          gemmi::cif::as_string(loop.val(r, (size_t) c_seq)) != std::to_string(at->GetSeqNum())) {
         if (message) *message = "heterogeneity ids not written: _atom_site row " + std::to_string(r + 1)
                                 + " (" + gemmi::cif::as_string(loop.val(r, (size_t) c_seq)) + "/"
                                 + gemmi::cif::as_string(loop.val(r, (size_t) c_name))
                                 + (row_alt.empty() ? std::string() : "," + row_alt)
                                 + ") does not match atom " + atom_label(at);
         return false;
      }
      for (size_t c = 0; c < width; c++)
         rebuilt.push_back(loop.val(r, c));
      std::string id = atom_id(at, handle);
      if (id.empty()) {
         rebuilt.push_back(".");
      } else {
         rebuilt.push_back(cif_token(id));
         n_written++;
      }
   }
   loop.tags.push_back(tag);
   loop.values.swap(rebuilt);
   std::cout << "INFO:: wrote heterogeneity ids for " << n_written << " of " << nrows
             << " atoms" << std::endl;
   return true;
}

coot::heterogeneity::hierarchy_t
coot::heterogeneity::hierarchy_for_model(const mmcif_document_t *doc, mmdb::Manager *mol,
                                         std::vector<std::string> *problems) {
   std::vector<std::string> found;
   hierarchy_t h;
   const gemmi::cif::Block *block = doc ? doc->coordinate_block() : nullptr;
   if (block)
      // only read: gemmi's lookups are non-const because the tables they
      // return can write, and nothing here writes
      h = read_hierarchy(const_cast<gemmi::cif::Block &>(*block), &found);
   std::vector<std::string> v = validate(h, mol);
   found.insert(found.end(), v.begin(), v.end());
   if (! found.empty()) {
      clear_atom_ids(mol);
      h = hierarchy_t();
   }
   if (problems) *problems = found;
   if (! h.empty())
      h.origin = hierarchy_t::origin_t::from_file;
   return h;
}

coot::heterogeneity::hierarchy_t
coot::heterogeneity::make_flat(mmdb::Manager *mol) {

   hierarchy_t h;
   if (! mol) return h;

   std::vector<mmdb::Atom *> atoms = atoms_in_order(mol);
   std::vector<std::string> alts;
   for (mmdb::Atom *at : atoms) {
      std::string alt = at->altLoc;
      if (! alt.empty() && ! contains(alts, alt))
         alts.push_back(alt);
   }
   std::sort(alts.begin(), alts.end());

   auto value = [] (const std::string &s) { cif_value_t v; v.text = s; return v; };
   auto null  = [] (char kind) { cif_value_t v; v.null_kind = kind; return v; };

   node_t root;
   root.id = value(flat_root_id);
   root.name = value(flat_root_name);
   root.parent = null('.');
   root.details = null('?');
   h.nodes.push_back(root);
   for (const std::string &alt : alts) {
      node_t n;
      n.id = value(alt);
      n.name = value("alt_conf_" + alt);
      n.parent = value(flat_root_id);
      n.details = null('?');
      h.nodes.push_back(n);
   }

   // Exclusion is mutual, so each letter need only name the ones after it.
   for (std::size_t i = 0; i + 1 < alts.size(); i++) {
      rule_t r;
      r.id = value(std::to_string(i + 1));
      r.rule = value(rule_not);
      r.heterogeneity_id = value(alts[i]);
      r.ids.assign(alts.begin() + i + 1, alts.end());
      std::string list;
      for (const std::string &id : r.ids)
         list += (list.empty() ? "" : std::string(1, id_list_separator)) + id;
      r.heterogeneity_ids = value(list);
      r.description = null('?');
      h.rules.push_back(r);
   }

   int handle = register_handle(mol);
   for (mmdb::Atom *at : atoms) {
      std::string alt = at->altLoc;
      at->PutUDData(handle, alt.empty() ? flat_root_id.c_str() : alt.c_str());
   }
   return h;
}

std::vector<std::string>
coot::heterogeneity::node_order(const hierarchy_t &h) {

   std::vector<std::string> order;
   std::set<std::string> placed;
   std::function<void(const std::string &)> visit = [&] (const std::string &id) {
      if (! placed.insert(id).second) return;
      order.push_back(id);
      for (const node_t &n : h.nodes)
         if (! n.is_root() && ! n.id.is_null() && n.parent.text == id)
            visit(n.id.text);
   };
   for (const node_t &n : h.nodes)
      if (n.is_root() && ! n.id.is_null())
         visit(n.id.text);
   for (const node_t &n : h.nodes)
      if (! n.id.is_null() && placed.insert(n.id.text).second)
         order.push_back(n.id.text);
   return order;
}

std::set<std::string>
coot::heterogeneity::visible_nodes(const hierarchy_t &h, const std::string &selected,
                                   bool include_children) {

   std::set<std::string> all;
   for (const node_t &n : h.nodes)
      if (! n.id.is_null()) all.insert(n.id.text);
   if (selected.empty() || all.find(selected) == all.end())
      return all;

   std::map<std::string, std::string> parent_of;
   for (const node_t &n : h.nodes)
      if (! n.id.is_null() && ! n.is_root())
         parent_of[n.id.text] = n.parent.text;

   std::set<std::string> shown;
   // ancestors, guarded against a cycle
   for (std::string at = selected; ! at.empty() && shown.insert(at).second; ) {
      std::map<std::string, std::string>::const_iterator it = parent_of.find(at);
      at = (it == parent_of.end()) ? std::string() : it->second;
   }
   if (include_children) {
      std::vector<std::string> todo(1, selected);
      std::set<std::string> seen(todo.begin(), todo.end());
      while (! todo.empty()) {
         std::string id = todo.back();
         todo.pop_back();
         shown.insert(id);
         for (const auto &pc : parent_of)
            if (pc.second == id && seen.insert(pc.first).second)
               todo.push_back(pc.first);
      }
   }
   return shown;
}

void
coot::heterogeneity::sync_flat(hierarchy_t &h, mmdb::Manager *mol) {
   if (h.origin != hierarchy_t::origin_t::synthesised || h.edited) return;
   h = make_flat(mol);
}

// ---------------------------------------------------------------- editing

namespace {

   coot::heterogeneity::cif_value_t text_value(const std::string &s) {
      coot::heterogeneity::cif_value_t v; v.text = s; return v;
   }
   coot::heterogeneity::cif_value_t null_of(char kind) {
      coot::heterogeneity::cif_value_t v; v.null_kind = kind; return v;
   }

   std::string join_ids(const std::vector<std::string> &ids) {
      std::string list;
      for (const std::string &id : ids)
         list += (list.empty() ? "" : std::string(1, id_list_separator)) + id;
      return list;
   }

   coot::heterogeneity::node_t *find_node(coot::heterogeneity::hierarchy_t &h, const std::string &id) {
      for (coot::heterogeneity::node_t &n : h.nodes)
         if (! n.id.is_null() && n.id.text == id) return &n;
      return nullptr;
   }

   std::string root_id(const coot::heterogeneity::hierarchy_t &h) {
      for (const coot::heterogeneity::node_t &n : h.nodes)
         if (n.is_root() && ! n.id.is_null()) return n.id.text;
      return std::string();
   }
}

std::string
coot::heterogeneity::parent_of(const hierarchy_t &h, const std::string &id) {
   for (const node_t &n : h.nodes)
      if (! n.id.is_null() && n.id.text == id)
         return n.is_root() ? std::string() : n.parent.text;
   return std::string();
}

std::set<std::string>
coot::heterogeneity::subtree(const hierarchy_t &h, const std::string &id) {
   std::set<std::string> s;
   if (! h.has_node(id)) return s;
   std::vector<std::string> todo(1, id);
   while (! todo.empty()) {
      std::string at = todo.back();
      todo.pop_back();
      if (! s.insert(at).second) continue;
      for (const node_t &n : h.nodes)
         if (! n.is_root() && ! n.id.is_null() && n.parent.text == at)
            todo.push_back(n.id.text);
   }
   return s;
}

void
coot::heterogeneity::set_atom_id(mmdb::Manager *mol, mmdb::Atom *at, const std::string &id) {
   if (! mol || ! at) return;
   at->PutUDData(register_handle(mol), id.c_str());
}

std::map<std::string, int>
coot::heterogeneity::atom_counts(mmdb::Manager *mol) {
   std::map<std::string, int> counts;
   int handle = atom_id_handle(mol);
   if (handle <= 0) return counts;
   for (mmdb::Atom *at : atoms_in_order(mol)) {
      std::string id = atom_id(at, handle);
      if (! id.empty()) counts[id]++;
   }
   return counts;
}

void
coot::heterogeneity::logic_sweep(hierarchy_t &h) {

   std::vector<rule_t> rules;
   std::vector<std::string> order = node_order(h);
   for (const std::string &id : order) {
      std::string parent = parent_of(h, id);
      if (parent.empty()) continue;
      // the siblings after this one, in the order the tree lists them
      std::vector<std::string> excluded;
      bool after = false;
      for (const std::string &other : order) {
         if (other == id) { after = true; continue; }
         if (! after || parent_of(h, other) != parent) continue;
         for (const std::string &s : node_order(h))
            if (subtree(h, other).count(s)) excluded.push_back(s);
      }
      if (excluded.empty()) continue;
      rule_t r;
      r.id = text_value(std::to_string(rules.size() + 1));
      r.rule = text_value(rule_not);
      r.heterogeneity_id = text_value(id);
      r.ids = excluded;
      r.heterogeneity_ids = text_value(join_ids(excluded));
      r.description = null_of('?');
      rules.push_back(r);
   }
   h.rules = rules;
   h.rules_as_pairs = false;
   h.logic_hand_edited = false;
   h.edited = true;
}

std::vector<std::string>
coot::heterogeneity::free_ids(const hierarchy_t &h) {
   std::vector<std::string> v;
   for (char c = 'A'; c <= 'Z'; c++) {
      std::string id(1, c);
      if (! h.has_node(id)) v.push_back(id);
   }
   return v;
}

void
coot::heterogeneity::add_node(hierarchy_t &h, const std::string &id, const std::string &parent) {
   node_t n;
   n.id = text_value(id);
   n.name = text_value("alt_conf_" + id);
   n.parent = parent.empty() ? null_of('.') : text_value(parent);
   n.details = null_of('?');
   h.nodes.push_back(n);
   h.edited = true;
}

std::string
coot::heterogeneity::add_child(hierarchy_t &h, const std::string &parent) {
   if (! h.has_node(parent)) return std::string();
   std::vector<std::string> ids = free_ids(h);
   if (ids.empty()) return std::string();
   add_node(h, ids.front(), parent);
   logic_sweep(h);
   return ids.front();
}

bool
coot::heterogeneity::connect(hierarchy_t &h, const std::string &parent, const std::string &child,
                             std::string *why) {
   node_t *c = find_node(h, child);
   if (! c || ! h.has_node(parent)) {
      if (why) *why = "unknown node";
      return false;
   }
   if (c->is_root()) {
      if (why) *why = "node " + child + " is the root and cannot be moved";
      return false;
   }
   if (subtree(h, child).count(parent)) {
      if (why) *why = "node " + parent + " is " + (parent == child ? "the same node" : "below node " + child);
      return false;
   }
   c->parent = text_value(parent);
   logic_sweep(h);
   return true;
}

bool
coot::heterogeneity::erase(hierarchy_t &h, mmdb::Manager *mol, const std::string &id,
                           bool with_children, std::string *why) {
   node_t *n = find_node(h, id);
   if (! n) { if (why) *why = "unknown node"; return false; }
   if (n->is_root()) { if (why) *why = "node " + id + " is the root"; return false; }
   std::set<std::string> going = with_children ? subtree(h, id) : std::set<std::string>{ id };
   std::map<std::string, int> counts = atom_counts(mol);
   for (const std::string &g : going)
      if (counts[g] > 0) {
         if (why) *why = "node " + g + " has " + std::to_string(counts[g]) + " atoms";
         return false;
      }
   std::string parent = n->parent.text;
   std::vector<node_t> kept;
   for (const node_t &k : h.nodes) {
      if (! k.id.is_null() && going.count(k.id.text)) continue;
      kept.push_back(k);
      if (! kept.back().is_root() && kept.back().parent.text == id)
         kept.back().parent = text_value(parent);
   }
   h.nodes = kept;
   logic_sweep(h);
   return true;
}

bool
coot::heterogeneity::rename(hierarchy_t &h, mmdb::Manager *mol, const std::string &from,
                            const std::string &to, std::string *why) {
   node_t *n = find_node(h, from);
   if (! n) { if (why) *why = "unknown node"; return false; }
   if (n->is_root()) { if (why) *why = "node " + from + " is the root"; return false; }
   if (to.empty() || h.has_node(to)) { if (why) *why = "node " + to + " is in use"; return false; }
   n->id = text_value(to);
   for (node_t &k : h.nodes)
      if (! k.is_root() && k.parent.text == from) k.parent = text_value(to);
   for (rule_t &r : h.rules) {
      if (! r.heterogeneity_id.is_null() && r.heterogeneity_id.text == from)
         r.heterogeneity_id = text_value(to);
      bool changed = false;
      for (std::string &i : r.ids)
         if (i == from) { i = to; changed = true; }
      if (changed) r.heterogeneity_ids = text_value(join_ids(r.ids));
   }
   int handle = atom_id_handle(mol);
   for (mmdb::Atom *at : atoms_in_order(mol))
      if (atom_id(at, handle) == from) at->PutUDData(handle, to.c_str());
   h.edited = true;
   return true;
}

void
coot::heterogeneity::set_node_text(hierarchy_t &h, const std::string &id, const std::string &field,
                                   const std::string &value) {
   node_t *n = find_node(h, id);
   if (! n) return;
   cif_value_t v = value.empty() ? null_of('?') : text_value(value);
   if (field == "name") n->name = v;
   else if (field == "details") n->details = v;
   else return;
   h.edited = true;
}

void
coot::heterogeneity::set_node_logic(hierarchy_t &h, const std::string &id,
                                    const std::vector<std::string> &excluded) {
   // id leaves every rule, then one rule names all it excludes
   std::vector<rule_t> kept;
   int next = 0;
   for (const rule_t &r : h.rules) {
      if (! r.id.is_null()) next = std::max(next, std::atoi(r.id.text.c_str()));
      if (! r.heterogeneity_id.is_null() && r.heterogeneity_id.text == id) continue;
      rule_t k = r;
      std::vector<std::string> ids;
      for (const std::string &i : r.ids)
         if (i != id) ids.push_back(i);
      if (ids.empty()) continue;
      if (ids.size() != r.ids.size()) {
         k.ids = ids;
         k.heterogeneity_ids = text_value(join_ids(ids));
      }
      kept.push_back(k);
   }
   std::vector<std::string> list;
   for (const std::string &e : excluded)
      if (e != id && std::find(list.begin(), list.end(), e) == list.end()) list.push_back(e);
   if (! list.empty()) {
      rule_t r;
      r.id = text_value(std::to_string(next + 1));
      r.rule = text_value(rule_not);
      r.heterogeneity_id = text_value(id);
      r.ids = list;
      r.heterogeneity_ids = text_value(join_ids(list));
      r.description = null_of('?');
      kept.push_back(r);
   }
   h.rules = kept;
   h.rules_as_pairs = false;
   h.logic_hand_edited = true;
   h.edited = true;
}

bool
coot::heterogeneity::place_conformer(hierarchy_t &h, mmdb::Manager *mol,
                                     const std::vector<mmdb::Atom *> &atoms,
                                     const std::string &altloc, const std::string &parent) {
   if (altloc.empty() || atoms.empty()) return false;
   bool made = false;
   if (! h.has_node(altloc)) {
      add_node(h, altloc, h.has_node(parent) ? parent : root_id(h));
      made = true;
   }
   for (mmdb::Atom *at : atoms) set_atom_id(mol, at, altloc);
   h.edited = true;
   return made;
}

void
coot::heterogeneity::merge_conformer(hierarchy_t &h, mmdb::Manager *mol,
                                     const std::vector<mmdb::Atom *> &atoms) {
   int handle = atom_id_handle(mol);
   for (mmdb::Atom *at : atoms) {
      std::string up = parent_of(h, atom_id(at, handle));
      if (! up.empty()) set_atom_id(mol, at, up);
   }
   if (! atoms.empty()) h.edited = true;
}

bool
coot::heterogeneity::assign_missing_ids(hierarchy_t &h, mmdb::Manager *mol) {

   int handle = atom_id_handle(mol);
   std::vector<mmdb::Atom *> missing;
   for (mmdb::Atom *at : atoms_in_order(mol))
      if (atom_id(at, handle).empty()) missing.push_back(at);
   if (missing.empty()) return false;

   bool made = false;
   std::string root = root_id(h);
   for (mmdb::Atom *at : missing) {
      std::string alt = at->altLoc;
      std::string id;
      // the node of a sibling of the same conformer
      mmdb::Residue *res = at->residue;
      mmdb::PPAtom r_atoms = nullptr;
      int n = 0;
      if (res) res->GetAtomTable(r_atoms, n);
      for (int i = 0; i < n && id.empty(); i++)
         if (r_atoms[i] && r_atoms[i] != at && alt == r_atoms[i]->altLoc)
            id = atom_id(r_atoms[i], handle);
      if (id.empty()) {
         if (alt.empty()) {
            id = root;
         } else {
            if (! h.has_node(alt)) { add_node(h, alt, root); made = true; }
            id = alt;
         }
      }
      if (! id.empty()) set_atom_id(mol, at, id);
      handle = atom_id_handle(mol);
   }
   return made;
}
