# get-ebi.py
# Copyright 2005, 2006 by Bernhard Lohkamp
# Copyright 2005, 2006 by Paul Emsley, The University of York
#
#    This program is free software: you can redistribute it and/or modify
#    it under the terms of the GNU General Public License as published by
#    the Free Software Foundation, either version 3 of the License, or
#    (at your option) any later version.
#
#    This program is distributed in the hope that it will be useful,
#    but WITHOUT ANY WARRANTY; without even the implied warranty of
#    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
#    GNU General Public License for more details.
#
#    You should have received a copy of the GNU General Public License
#    along with this program.  If not, see <http://www.gnu.org/licenses/>.


pdbe_server = "https://www.ebi.ac.uk"
pdbe_pdb_file_dir = "pdbe/entry-files/download"

pdbe_file_name_tail = "ent"

# sf example http://www.ebi.ac.uk/pdbe-srv/view/files/r4hrhsf.ent

# 20151126-PE No, we can't have bcoot-download created on coot-startup, it must be
#             made only when we need it.
# global coot_tmp_dir
# coot_tmp_dir = get_directory("bcoot-download")

# e.g. (ebi-get-pdb "1crn")
# 
# no useful return value
#
# Note that that for sf data, we need to construct something like the
# string: http://oca.ebi.ac.uk/oca-bin/send-sf?r2acesf.ent.Z and we
# don't need to strip any html (thank goodness). Also not that the
# accession code now is lower case.
#
# data-type(here string) can be 'pdb' or 'sfs' (structure factors). 
# We might like to use
# 'coordinates rather than 'pdb in the future.
# 
# The optional argument imol-coords-arg-list is necessary for
# outputting sfs, because we need coordinates from which we can
# calculate phases.
#

# helper function to avoid downloading empty files
# returns download filename upon success or False when fail
# should we return the response header too?
#
def coot_urlretrieve(url, file_name, reporthook=None):

    """Helper function to avoid downloading empty files
    returns download filename upon success or False when fail."""

    # Bandicoot Py3 rewrite: the original used urllib.FancyURLopener
    # (Py2 namespace, deprecated in Py3). Replaced with
    # urllib.request.urlretrieve, which gives us the same semantics
    # without the deprecation noise. SSL verification is disabled to
    # match the previous behaviour (some PDB mirrors have stale certs).
    import urllib.request, ssl
    local_filename = False
    ssl_context = ssl._create_unverified_context()
    https_handler = urllib.request.HTTPSHandler(context=ssl_context)
    opener = urllib.request.build_opener(https_handler)
    try:
        urllib.request.install_opener(opener)
        local_filename, header = urllib.request.urlretrieve(
            url, file_name, reporthook)
    except Exception as e:
        print("BL WARNING:: retrieve of url %s failed: %s" % (url, e))
        local_filename = False

    return local_filename

# we dont need something like net-get-url in python 
# since we have build in functions like urlretrieve (in module urllib)

# check the directory and get url url_string.
#
def check_dir_and_get_url(dir, file_name, url_string):
    import os,urllib

    # FIXME logic, can be done better
    if (os.path.isfile(dir) or os.path.isdir(dir)):
       if (os.path.isfile(dir)):
          print(dir, " is atually a file and not a dir, so we can't write to it")
       else:
          if (os.path.isdir(dir)):
              coot_urlretrieve(url_string, file_name)
          else:
              print("ERROR:: Oops - Can't write to ", dir, " directory!")
    else:
       os.makedirs(dir)
       if (os.path.isdir(dir)):
           coot_urlretrieve(url_string, file_name)
       else:
         print("ERROR:: Oops - create-directory ",dir," failed!")

# get url_string for data type (string actually) 'pdb' or 'sfs'
#
def get_url_str(id, url_string, data_type, imol_coords_arg_list):
    import operator

    #print "DEBUG:: in get_url_string:", id, url_string, data_type

    coot_download_dir = get_directory("bcoot-download")
    if (data_type == "pdb"):
       pdb_file_name = coot_download_dir + "/" + id + ".pdb." + pdbe_file_name_tail
       check_dir_and_get_url(coot_download_dir, pdb_file_name, url_string)
       imol_coords = handle_read_draw_molecule(pdb_file_name)
       return imol_coords

    if (data_type == "cif"):
       pdb_file_name = coot_download_dir + "/" + id + ".cif"
       check_dir_and_get_url(coot_download_dir, pdb_file_name, url_string)
       imol_coords = handle_read_draw_molecule(pdb_file_name)
       return imol_coords

    if (data_type == "cif_gz"):
       # Keep the .gz on the saved name. The reader decides how to open a file
       # from its extension (gemmi read_cif_gz / read_structure_gz), so a
       # compressed file saved as plain ".cif" is unreadable.
       pdb_file_name = coot_download_dir + "/" + id + ".cif.gz"
       check_dir_and_get_url(coot_download_dir, pdb_file_name, url_string)
       imol_coords = handle_read_draw_molecule(pdb_file_name)
       return imol_coords

    if (data_type == "sfs"):
       sfs_file_name = coot_download_dir + "/" + id + ".cif"
#       print "BL DEBUG:: cif output file is: ",sfs_file_name
       imol_coords = imol_coords_arg_list
       if (operator.isNumberType(imol_coords) and imol_coords>=-1):
         check_dir_and_get_url(coot_tmp_dir, sfs_file_name, url_string)
         read_cif_data(sfs_file_name, imol_coords_arg_list)
         # do we need to return something here too?!

# Get the pdb and sfs. @var{id} is the accession code
#
def get_ebi_pdb_and_sfs(id):

    import operator,string

    imol_coords = get_ebi_pdb(id)
    if (not operator.isNumberType(imol_coords)):
       print("Failed at reading coordinates. imol-coords was ",imol_coords)

    if (imol_coords < 0):       # -1 is coot code for failed read.
       print("failed to read coordinates.")
    else:
       down_id = id.lower()
       # Structure factors are indexed by the legacy code, as the coordinates
       # are. get_ebi_pdb() above has already reduced the id for its own fetch;
       # do the same here or the sf request goes out with the extended form.
       legacy = extended_pdb_id_to_legacy(down_id)
       if legacy:
           down_id = legacy
       url_str = pdbe_server + "/" + pdbe_pdb_file_dir + "/" + "r" + down_id + "sf." + pdbe_file_name_tail
       get_url_str(down_id, url_str, "sfs", imol_coords)


# --- wwPDB extended accession codes ----------------------------------------
#
# The archive is moving from 4-character entry ids (5RSH) to 12-character
# extended ones (pdb_00005rsh). Two cases need different handling, because the
# CURRENTLY LIVE servers only know the short form:
#
#   pdb_0000XXXX   the entry also has a legacy 4-character id, XXXX. Reduce to
#                  it and use the existing endpoints, which work today.
#   pdb_????XXXX   the eight characters do not begin with 0000, so there is no
#                  4-character equivalent and no client-side trick invents one.
#                  These exist only in the new archive.
#
# ==========================================================================
#  REVISIT ON OR AFTER 2027-07-21, when the new archive goes live.
#
#  The new-archive host below is the BETA one, and the word "beta" is in the
#  hostname, so the address is expected to change at go-live -- plausibly to
#  files.wwpdb.org. The beta address is documented as redirecting for three
#  years after go-live, so this keeps working until roughly 2030; it should
#  not be left that long.
#
#  Download protocols: https://www.wwpdb.org/ftp/pdb-beta-ftp-sites
# ==========================================================================

wwpdb_new_archive_server = "https://files-beta.wwpdb.org/download"


def is_extended_pdb_id(code):

    """True for a 12-character wwPDB extended accession code, e.g. pdb_00005rsh."""

    c = str(code).strip().lower()
    return len(c) == 12 and c.startswith("pdb_")


def extended_pdb_id_to_legacy(code):

    """pdb_00005rsh -> 5rsh. None when the code has no 4-character equivalent.

    Only ids whose eight characters begin with 0000 carry a legacy code; for
    any other extended id the short form does not exist."""

    c = str(code).strip().lower()
    if is_extended_pdb_id(c) and c.startswith("pdb_0000"):
        return c[8:]
    return None


def get_wwpdb_new_archive_pdb(extended_id):

    """Fetch an extended-id entry from the new wwPDB archive.

    Used only for extended ids with no legacy 4-character equivalent -- those
    exist nowhere else. The archive serves gzipped mmCIF; there is no PDB-format
    equivalent, and for many such entries there could not be one.

    See the REVISIT note by wwpdb_new_archive_server: this currently points at
    the beta host."""

    url = wwpdb_new_archive_server + "/" + extended_id + ".cif.gz"
    print("INFO:: extended accession code", extended_id,
          "has no legacy code; fetching from the new wwPDB archive")
    status = get_url_str(extended_id, url, "cif_gz", None)
    if not valid_model_molecule_qm(status):
        print("WARNING:: could not fetch", extended_id, "from", url)
    return status


# Return a molecule number on success
# or not a number (False) or -1 on error.
#
def get_ebi_pdb(id):
    import urllib, string

    # print "======= id:", id
    down_id = id.lower()

    if is_extended_pdb_id(down_id):
        legacy = extended_pdb_id_to_legacy(down_id)
        if legacy:
            # The live servers index by the 4-character code only, so an
            # extended id reaches them as a 404 even though the entry is there.
            print("INFO:: extended accession code", down_id,
                  "reduced to its legacy code", legacy, "for download")
            down_id = legacy
        else:
            # No legacy equivalent: only the new archive has this entry.
            return get_wwpdb_new_archive_pdb(down_id)

    # mmCIF is the format we ask for first. The PDB format has been frozen
    # since 2012 and mmCIF is the archive standard, so the up-to-date file is
    # the one to prefer; PDB remains only as a fallback for the rare entry that
    # has no mmCIF. Anyone wanting the original PDB file can take it from the
    # archive directly.
    #
    # Note the PDB-format file is named "pdb<code>.ent" at PDBe, not
    # "<code>.ent". This used to be built without the prefix, so the PDB
    # request 404'd for every entry and the mmCIF fallback did all the work
    # unnoticed.
    cif_url_str = pdbe_server + "/" + pdbe_pdb_file_dir + "/" + down_id + ".cif"
    pdb_url_str = pdbe_server + "/" + pdbe_pdb_file_dir + "/" + "pdb" + down_id + ".ent"

    cif_url_status = get_url_str(id, cif_url_str, "cif", None)
    if valid_model_molecule_qm(cif_url_status):
        pdb_validate(down_id, cif_url_status)
        return cif_url_status

    print("INFO:: no mmCIF for", down_id, "- falling back to PDB format")
    url_status = get_url_str(id, pdb_url_str, "pdb", None)
    if valid_model_molecule_qm(url_status):
        pdb_validate(down_id, url_status)
        return url_status

    return False


# Return a list of molecules (i.e. the model molecule and the 2 maps).
# or, if it didn't work then return False
#
# @var{id} is the accession code.
#
# returns imol of read pdb or False on error.
#
# 20050725 EDS code
#
# return a list of 3 molecule numbers [imol, map, diff_map] or False
#
#
def get_eds_pdb_and_mtz(id):
    import string
    import urllib

    # Gerard DVD Kleywegt says we can find the coords/mtz thusly:
    #
    # - model = http://eds.bmc.uu.se/eds/sfd/1cbs/pdb1cbs.ent
    # - mtz   = http://eds.bmc.uu.se/eds/sfd/1cbs/1cbs_sigmaa.mtz
    #
    # 20091222
    # - newprefix: http://eds.bmc.uu.se/eds/dfs/cb/1cbs/
    # 
    # URL:: "http://eds.bmc.uu.se/eds/sfd/sa/2sar/pdb2sar.ent"
    # URL:: "http://eds.bmc.uu.se/eds/sfd/sa/2sar/2sar_sigmaa.mtz"
    #
    # 20161010 new prefix
    # http://www.ebi.ac.uk/pdbe/coordinates/
    # http://www.ebi.ac.uk/pdbe/coordinates/files/1cbs_map.mtz

    def get_cached_eds_files(accession_code):
        down_code = accession_code.lower()
        # Reduce here too, or the cache looks for a name the download never
        # writes: the fetch below saves <legacy>.cif while this would look
        # for <extended>.cif, so a cached entry would never be found.
        if is_extended_pdb_id(down_code):
            legacy = extended_pdb_id_to_legacy(down_code)
            if not legacy:
                # No legacy code means EDS has no entry, so nothing was ever
                # cached under any name. Say so here rather than building the
                # nonsense "pdbpdb_0001...ent" and testing for it.
                return False
            down_code = legacy
        dir_name = get_directory("bcoot-download")
        # mmCIF is what the download writes now; the .ent is only still
        # consulted so caches predating that change keep working.
        cif_file_name = os.path.join(dir_name,
                                     down_code + ".cif")
        pdb_file_name = os.path.join(dir_name,
                                     "pdb" + down_code + ".ent")
        mtz_file_name = os.path.join(dir_name,
                                     down_code + "_map.mtz")

        if os.path.isfile(cif_file_name):
            model_file_name = cif_file_name
        elif os.path.isfile(pdb_file_name):
            model_file_name = pdb_file_name
        else:
            return False

        if not os.path.isfile(mtz_file_name):
            return False

        print("INFO:: using cached EDS files:", model_file_name,
              "and", mtz_file_name)
        imol = read_pdb(model_file_name)
        imol_map = make_and_draw_map(mtz_file_name, "FWT", "PHWT", "", 0, 0)
        imol_map_d = make_and_draw_map(mtz_file_name, "DELFWT", "PHDELWT", "", 0, 1)
        if not (valid_model_molecule_qm(imol) and
                valid_map_molecule_qm(imol_map) and
                valid_map_molecule_qm(imol_map_d)):
            close_molecule(imol)
            close_molecule(imol_map)
            close_molecule(imol_map_d)
            return False
        else:
            return [imol, imol_map, imol_map_d]

    eds_site = "https://www.ebi.ac.uk/pdbe/coordinates"
    # https://www.ebi.ac.uk/pdbe/entry/pdb/6tje
    # eds_core = "some://thing" ;; for web pages
    eds_core = "https://www.ebi.ac.uk/pdbe/entry/pdb"
    eds_coords_site = "https://www.ebi.ac.uk/pdbe/entry-files/download"
    # now the map mtz files are like this:
    # https://www.ebi.ac.uk/pdbe/coordinates/files/zz/4zzn/4zzn_map.mtz

    # "1cbds" -> "cb/"
    #
    def mid_chars(id_code):
        if not id_code:  # check for string?
            return "//fail//"
        if not (len(id_code) == 4):
            return "/FAIL/"
        else:
            return id_code[1:3] + "/"

    # main line
    #
    cached_status = get_cached_eds_files(id)
    if isinstance(cached_status, list):
        return cached_status
    else:
        coot_tmp_dir = get_directory("bcoot-download")   
        r = coot_mkdir(coot_tmp_dir)

        if (r):
            down_id = id.lower()

            # EDS indexes by the legacy 4-character code. An extended id passed
            # through verbatim produces "pdbpdb_00005rsh.ent" here, because this
            # path prefixes "pdb" to the code.
            if is_extended_pdb_id(down_id):
                legacy = extended_pdb_id_to_legacy(down_id)
                if not legacy:
                    print("WARNING:: EDS has no entry for", down_id,
                          "- extended accession codes without a legacy",
                          "4-character equivalent are not in this service")
                    return False
                print("INFO:: extended accession code", down_id,
                      "reduced to its legacy code", legacy, "for EDS")
                down_id = legacy

            target_pdb_file = "pdb" + down_id + ".ent"
            target_cif_file = down_id + ".cif"
            dir_target_pdb_file = coot_tmp_dir + "/" + target_pdb_file
            dir_target_cif_file = coot_tmp_dir + "/" + target_cif_file
            model_url = eds_coords_site + "/" + target_pdb_file
            model_cif_url = eds_coords_site + "/" + target_cif_file
            target_mtz_file = down_id + "_map.mtz"
            dir_target_mtz_file = coot_tmp_dir + "/" + target_mtz_file
            # mtz_url = eds_site  + "/files/" + target_mtz_file
            #mtz_url = eds_site + "/files/" + mid_chars(down_id) + "/" + #          down_id + "/" + down_id + "_map.mtz"
            mtz_url = eds_coords_site + "/" + down_id + "_map.mtz"
            eds_info_page = eds_core + "/" + down_id

            print("model_url:", model_url)
            print("  mtz_url:", mtz_url)
            print("eds_info_page:", eds_info_page)

            try:
                pre_download_info = coot_get_url_as_string(eds_info_page)
                # print "INFO:: --------------- pre-download-info:", pre_download_info
                bad_map_status = "No reliable map available" in pre_download_info
                if "There is no structure factor entry" in pre_download_info:
                    print("BL WARNING:: no sfs available for entry %s, so wont download." %id)
                    # no pdb and no mtz
                    return False
            except:
                print("BL ERROR:: could not get pre_download_info from", eds_core)
                # we probably wont get anything else, so bail out.
                return False

            # mmCIF first, for the reason given in get_ebi_pdb(): it is the
            # current archive format and the PDB one is frozen legacy. PDB is
            # tried only if the mmCIF is missing or unreadable.
            s1 = coot_urlretrieve(model_cif_url, dir_target_cif_file)
            s2 = coot_urlretrieve(mtz_url, dir_target_mtz_file)

            if bad_map_status:
                s = "This map (" + down_id + ") is marked by the EDS as \"not a reliable map\""
                info_dialog(s)

            # maybe should then not load the map!?

            print("INFO:: read cif model status: ",s1)
            print("INFO:: read mtz data  status: ",s2)

            if (s1 and os.path.isfile(s1)):
                r_imol = handle_read_draw_molecule(dir_target_cif_file)
                if not valid_model_molecule_qm(r_imol):
                    # No usable mmCIF - try the legacy PDB file. The previous
                    # version of this fallback downloaded one file and then
                    # read the other, so it could never succeed.
                    print("INFO:: no usable mmCIF for", down_id,
                          "- falling back to PDB format")
                    s1_pdb = coot_urlretrieve(model_url, dir_target_pdb_file)
                    print("INFO:: read pdb model status: ",s1_pdb)
                    if (s1_pdb and os.path.isfile(s1_pdb)):
                        r_imol = handle_read_draw_molecule(dir_target_pdb_file)
                        if not valid_model_molecule_qm(r_imol):
                            return False
                        else:
                            return r_imol
                    else:
                        return False
            if s2 and os.path.isfile(s2):
                map_1 = make_and_draw_map(dir_target_mtz_file, "FWT", "PHWT","",0,0)
                map_2 = make_and_draw_map(dir_target_mtz_file, "DELFWT", "PHDELWT",
                              "", 0, 1)
                set_scrollable_map(map_1)
                return [map_1, map_2]  # r_imol not in this scope (at the moment)
            else:
                return False

        else:
            print("Can't make directory ",coot_tmp_dir)

# not sure if coot function is better or python script function coot_urlretrieve
# return 0 on success
def net_get_url(my_url, file_name):
    coot_get_url(my_url, file_name)

def get_pdb_redo(text):

    if not isinstance(text, str):
        print("BL WARNING:: No string. No accession code.")
    else:
        # PDB-REDO is keyed on the legacy 4-character code, so reduce an
        # extended id before the length check rather than rejecting it.
        if is_extended_pdb_id(text):
            legacy = extended_pdb_id_to_legacy(text)
            if legacy:
                print("INFO:: extended accession code", text.strip().lower(),
                      "reduced to its legacy code", legacy, "for PDB-REDO")
                text = legacy
            else:
                print("WARNING:: PDB-REDO has no entry for", text.strip().lower(),
                      "- extended accession codes without a legacy",
                      "4-character equivalent are not in this service")
                return

        if not (len(text) == 4):
            print("BL WARNING:: Accession code not 4 chars.")
        else:
            text = text.lower()
            stub = "https://pdb-redo.eu/db/" + text + "/" + text + "_final"
            pdb_file_name = text + "_final.pdb"
            mtz_file_name = text + "_final.mtz"
            py_file_name = text + ".py"
            url_pdb = stub + ".pdb"
            url_mtz = stub + ".mtz"
            url_py = stub + ".py"

            print("getting", url_pdb)
            status = net_get_url(url_pdb, pdb_file_name)
            if not status == 0:
                print("Failed to get %s %s status %s" % (url_pdb, pdb_file_name, status))
            print("getting", url_mtz)
            status = net_get_url(url_mtz, mtz_file_name)
            if not status == 0:
                print("Failed to get %s %s status %s" % (url_mtz, mtz_file_name, status))
            print("getting", url_py)
            status = net_get_url(url_py, py_file_name)
            if not status == 0:
                print("Failed to get %s %s status %s" % (url_py, py_file_name, status))

            status_imol = read_pdb(pdb_file_name)
            if status_imol < 0:
                print("BL INFO:: problem opening pdb file. Most likely something went wrong in the download")
            else:
                print("make-and-draw-map with", mtz_file_name)
                make_and_draw_map(mtz_file_name, "FWT", "PHWT", "", 0, 0)
                make_and_draw_map(mtz_file_name, "DELFWT", "PHDELWT", "", 0, 1)
                anom_map = make_and_draw_map(mtz_file_name, "FAN", "PHAN", "", 0, 1)
                if anom_map > -1:
                    set_map_colour(anom_map, 0.5, 0.5, 0)
                exec(open(py_file_name).read(), globals())
            

# BL says: to test, some examples

#id = "2BSX"
#get_ebi_pdb_and_sfs(id)
#get_eds_pdb_and_mtz(id)
