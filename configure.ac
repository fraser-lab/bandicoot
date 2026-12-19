dnl configure.in
dnl 
dnl Copyright 2001, 2002, 2003, 2004, 2005, 2006, 2007 The University of York
dnl Copyright 2008 The University of Oxford
dnl Author: Paul Emsley
dnl 
dnl This program is free software; you can redistribute it and/or modify
dnl it under the terms of the GNU General Public License as published by
dnl the Free Software Foundation; either version 3 of the License, or (at
dnl your option) any later version.
dnl 
dnl This program is distributed in the hope that it will be useful, but
dnl WITHOUT ANY WARRANTY; without even the implied warranty of
dnl MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
dnl General Public License for more details.
dnl 
dnl You should have received a copy of the GNU General Public License
dnl along with this program; if not, write to the Free Software
dnl Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA
dnl 02110-1301, USA
dnl
dnl This program is distributed in the hope that it will be useful, but
dnl WITHOUT ANY WARRANTY, to the extent permitted by law; without even the
dnl implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
dnl
dnl Process this file with autoconf to produce a configure script.


AC_INIT(coot, 0.9.8.95)
AC_CONFIG_SRCDIR(src/main.cc)
dnl `foreign` strictness: Bandicoot is an app fork, not a GNU project, so don't
dnl require the GNU-standard ChangeLog/NEWS/README/AUTHORS files (some were
dnl removed as Coot-0.9 cruft in the cleanup; they live in the Coot source repo).
AM_INIT_AUTOMAKE([foreign])

dnl Pick up the macros.
AM_ACLOCAL_INCLUDE(macros)
AC_CONFIG_MACRO_DIR(macros)

AC_ISC_POSIX
AC_PROG_CC
AC_HEADER_STDC

AC_PROG_CXX
# Enable Objective-C++ for the Bandicoot AppKit shim (.mm files).
AC_PROG_OBJCXX
# AM_PROG_LIBTOOL that's old style. Now we use LT_INIT.
# It is not yet clear to me how AC_LANG_SOURCE should be used
# for LT_INIT
LT_INIT

# AC_PROG_INTLTOOL, no, not today.  Mac compilation problems, no perl/ XML or something.
# BL says Lets do some testing and use old style if needed
AC_MSG_CHECKING([which libtool initialization strategy to adopt])
AC_MSG_RESULT([m4_ifset([LT_INIT],[LT-INIT],[AC-PROG-LIBTOOL])])
m4_ifset([LT_INIT],
[LT_INIT],
[AC_PROG_LIBTOOL])

GNOME_COMPILE_WARNINGS
GNOME_CXX_WARNINGS

m4_define([v_git_revision_count], m4_esyscmd([(git rev-list --count HEAD 2>/dev/null || echo 0) | tr -d '\n']))
m4_define([v_git_commit], m4_esyscmd([git rev-parse HEAD | tr -d '\n']))
#dnl m4_define([vxx_git_revision_count], m4_esyscmd([git rev-list --count HEAD]))
# old gits can't use count with HEAD.
# we need to make the src and pyrogen directories if they do not exist
if test ! -d src     ; then mkdir src     ; fi
if test ! -d pyrogen ; then mkdir pyrogen ; fi
echo 'extern "C" { int git_revision_count() { return v_git_revision_count ; } }' > src/git-revision-count.cc
echo "#include <string>" >> src/git-revision-count.cc
echo 'std::string git_commit() { return "v_git_commit"; }' >> src/git-revision-count.cc
echo 'def revision_count():
      return ' v_git_revision_count > pyrogen/coot_git.py

AC_CHECK_HEADERS([sys/stdtypes.h], [COOT_STDTYPES="-DHAVE_SYS_STDTYPES_H=1"], [COOT_STDTYPES="-DHAVE_SYS_STDTYPES_H=0"])

dnl AC_OPENMP
AX_OPENMP
dnl thanks John Bollinger
AC_SUBST([OPENMP_CFLAGS])
AC_SUBST([OPENMP_CXXFLAGS])

AX_CXX_COMPILE_STDCXX_11
AX_CXX_HAVE_THREAD
# AX_CXX_COMPILE_STDCXX_11 sets HAVE_CXX11=1 (hopefully)
# C++20: required by current RDKit headers (enhanced ligand tools / FLEV,
# GitHub #11); gemmi is fine either way (it declares cxx_std_14). Keep in
# sync with CXXFLAGS in scripts/build.sh.
if test $HAVE_CXX11 = 1 ; then
   CXXFLAGS="$CXXFLAGS -std=c++20"
else
   echo we can\'t compile coot then
fi

AC_LIB_PREPARE_MULTILIB

AC_SUBST(COOT_STDTYPES)

eval EXPORT_DYNAMIC_FLAG_SPEC=$export_dynamic_flag_spec
AC_SUBST(EXPORT_DYNAMIC_FLAG_SPEC)


dnl We need to put a PKG_CHECK_MODULES in early so that pkg-config is
dnl setup first (it seems to be a side-effect of using PKG_CHECK_MODULES), 
dnl setting ac_cv_env_PKG_CONFIG and related. This is because the conditional
dnl  use of PKG_CHECK_MODULES for GPP4 causes problems when setting up pkg-config
dnl
dnl So, let's check GLIB here, should be harmless.
dnl
PKG_CHECK_MODULES([GLIB], [glib-2.0])


dnl test for WINDOWS_MINGW
AM_MINGW_WINDOWS
dnl test for LIBPNG (Windows only - maybe shouif here rather than in macro?)
if test "$have_windows_mingw" = yes; then
  AM_PATH_GLOB
  AC_CONFIG_FILES(pyrogen/pyrogen.bat)
fi

# This seems not to be returning the correct value
# AM_PATH_LIBPNG
# so try this:
PKG_CHECK_MODULES([LIBPNG], [libpng >= 1.2])
if test -z "$LIBPNG_LIBS" ; then
   :
else
   LIBPNG_CFLAGS="-DUSE_LIBPNG=1 $LIBPNG_CFLAGS"
fi

# and while we are thinking about images, let's check for Cairo also
PKG_CHECK_MODULES([CAIRO], [cairo >= 1.14])


AM_PATH_SQLITE3

dnl =========================== crystallographic libraries ================================
dnl Check for gpp4

AC_ARG_WITH([gpp4], AS_HELP_STRING([--with-gpp4], [Build with the gpp4 library (default is NO)]))

if test "x$with_gpp4" = "xyes"; then
    PKG_CHECK_MODULES([CCP4], [gpp4])
fi

dnl Set platform-specific compilation flags - derived from clipper's configure
test "${target:+set}" = set || target="$host_os"
case "$target" in
   *linux* ) ;;
   *irix* )
	if test "`basename $CXX`" = CC; then
	   case "$CXXFLAGS" in 
	      *LANG::std* ) ;; 
              * )
		  CXXFLAGS="$CXXFLAGS -LANG:std -ptused"
           esac
           # This patches libtool... This change exists in libtool 1.4d and
           # is required such that -LANG: is not filtered out...
           AC_MSG_NOTICE([Patching libtool for irix CC])
           sed "s:no/\*-\*-irix\*):no/*-*-irix* | /*-*-irix*):" libtool > libtool.tp
           mv libtool.tp libtool
           chmod +x libtool
	fi
    ;;
esac           


dnl Check for MMDB.
AM_PATH_MMDB2(, [echo Error locating necessary mmdb; exit 1],,)

dnl Bandicoot v0.2: gemmi is the mmCIF I/O layer (mmdb remains the model).
dnl MUST come after AM_PATH_MMDB2 -- gemmi/mmdb.hpp includes mmdb2 headers, so
dnl the test needs MMDB_CXXFLAGS in scope. See macros/gemmi.m4.
AM_PATH_GEMMI

AM_WITH_SSM
AM_WITH_CCP4SRS

AM_SINGLE_FFTW2

dnl Check for Clipper.  we exit if clipper is not found.
#
AM_PATH_CLIPPER(, [echo Error locating Clipper - a CNS-enabled version of Clipper \(2.1-090520-ac or later\) is required now; exit 1],AC_MSG_ERROR([Cannot find Clipper]))

# we set default coot_guile to true
coot_guile=true
AM_WITH_GUILE(, [echo optional guile\?],,)
if test x$coot_guile = xtrue ; then
   GUILE_FLAGS
   AM_GUILE_LIB
   # guile-gui depends on a gui interface being present.  If it is, force check for guile-gui
   if test x$with_guile_gtk != x ; then
      AM_GUILE_GUI
   fi
   GUILE_VERSION=$($ac_cv_path_GUILE_CONFIG --version  2>&1 | awk '{split($NF, arr, "[[.]]");  print arr[[1]] "." arr[[2]]}')
   echo checking GUILE_VERSION: $GUILE_VERSION
   AC_SUBST(GUILE_VERSION)
fi


dnl =========================== GSL ================================

dnl test for GSL
# min_gsl_version=1.3
AM_PATH_GSL(1.3,[COOT_GSL_FLAGS=-DHAVE_GSL], [COOT_GSL_FLAGS=""])
AC_SUBST(COOT_GSL_FLAGS)

dnl =========================== GTK, GNOMECANVAS ===========================

coot_gtk2=TRUE


# AM_PATH_GTK(2.4.14)
PKG_CHECK_MODULES(GTK, gtk+-2.0 >= 2.4.12)

# libgnomecanvas is not provided on new GNU/Linux systems.
# So until all libgnomecanvas-using code is replaced I will have to install that myself
# rather than rely on the system for it
#
AC_ARG_WITH([gnomecanvas],
  [AS_HELP_STRING([--without-gnomecanvas], [Disable libgnomecanvas (disables 2D ligand editor)])],
  [with_gnomecanvas=$withval], [with_gnomecanvas=yes])
if test "x$with_gnomecanvas" != "xno"; then
  PKG_CHECK_MODULES(GNOME_CANVAS, libgnomecanvas-2.0 >= 0.15.0)
  if test -n "$GNOME_CANVAS_CFLAGS" ; then
     GNOME_CANVAS_CFLAGS="-DHAVE_GNOME_CANVAS $GNOME_CANVAS_CFLAGS"
  fi
fi
AC_SUBST(GNOME_CANVAS_CFLAGS)

MAKE_COOTRC_CMD="sed -e 's/\#GTK2 //' "
AC_SUBST(MAKE_COOTRC_CMD)


dnl =========================== UI TOOLKIT SELECTION =======================
dnl
dnl Selects which UI implementation is compiled. Both must stay buildable for
dnl the duration of the toolkit changeover, so that work on the released line
dnl continues while the replacement UI is incomplete.
dnl
dnl The default is gtk, so an unflagged build is unchanged.
dnl
dnl Note: the wx configuration does NOT yet drop the GTK checks above. Engine
dnl and engine-adjacent code still carries GTK references, and those are being
dnl extracted behind toolkit-neutral seams rather than all at once. Until that
dnl is finished a wx build still compiles and links against GTK.

AC_ARG_WITH([ui],
  [AS_HELP_STRING([--with-ui=gtk|wx],
                  [UI toolkit to build (default: gtk)])],
  [with_ui=$withval], [with_ui=gtk])

case "x$with_ui" in
  xgtk|xwx) ;;
  *) AC_MSG_ERROR([--with-ui must be gtk or wx (got '$with_ui')]) ;;
esac

dnl wx-config is resolved by absolute path, never from PATH. Other scientific
dnl software ships a wrapper of the same name earlier in PATH whose behaviour
dnl depends on that package's own configuration, so a bare wx-config can
dnl silently supply the wrong answer or none at all.
AC_ARG_VAR([WX_CONFIG], [full path to wx-config (not searched on PATH)])
if test "x$WX_CONFIG" = "x" && test "$(uname)" = "Darwin" ; then
   WX_CONFIG=/opt/homebrew/opt/wxwidgets/bin/wx-config
fi

if test "x$with_ui" = "xwx" ; then
   if test "x$WX_CONFIG" = "x" ; then
      AC_MSG_ERROR([no default wx-config on this platform; set WX_CONFIG=/path/to/wx-config])
   fi
   AC_MSG_CHECKING([for wx-config at $WX_CONFIG])
   if test -x "$WX_CONFIG" ; then
      AC_MSG_RESULT([yes])
   else
      AC_MSG_RESULT([no])
      AC_MSG_ERROR([wx-config not executable at $WX_CONFIG; set WX_CONFIG=/path/to/wx-config])
   fi

   WX_VERSION=`$WX_CONFIG --version`
   AC_MSG_CHECKING([wxWidgets version])
   AC_MSG_RESULT([$WX_VERSION])

   WX_CFLAGS=`$WX_CONFIG --cxxflags base,core,gl,aui`
   WX_LIBS=`$WX_CONFIG --libs base,core,gl,aui`

   dnl wx-config does not validate the library list it is given: an unknown
   dnl name produces a fabricated -l flag and a zero exit status, so checking
   dnl the exit status proves nothing. Link a real program instead. This also
   dnl catches a wx built for the wrong architecture, which is how a nearby
   dnl bundled copy of wx fails.
   bandicoot_save_CXXFLAGS="$CXXFLAGS"
   bandicoot_save_LIBS="$LIBS"
   CXXFLAGS="$CXXFLAGS $WX_CFLAGS"
   LIBS="$LIBS $WX_LIBS"
   AC_LANG_PUSH([C++])
   AC_MSG_CHECKING([whether a wxWidgets GL program links])
   AC_LINK_IFELSE(
     [AC_LANG_PROGRAM([[#include <wx/wx.h>
#include <wx/glcanvas.h>]],
                      [[wxGLAttributes attrs;
attrs.PlatformDefaults().RGBA().DoubleBuffer().Depth(24).EndList();
return wxGLCanvas::IsDisplaySupported(attrs) ? 0 : 1;]])],
     [AC_MSG_RESULT([yes])],
     [AC_MSG_RESULT([no])
      AC_MSG_ERROR([cannot link a wxWidgets GL program using flags from $WX_CONFIG])])
   AC_LANG_POP([C++])
   CXXFLAGS="$bandicoot_save_CXXFLAGS"
   LIBS="$bandicoot_save_LIBS"

   WX_CFLAGS="-DBANDICOOT_UI_WX $WX_CFLAGS"
   dnl Windows: the resource compiler command for the program's manifest
   if test "$have_windows_mingw" = yes; then
      WX_RESCOMP=`$WX_CONFIG --rescomp`
   fi
else
   WX_CFLAGS=""
   WX_LIBS=""
fi

AC_SUBST(WX_CFLAGS)
AC_SUBST(WX_LIBS)
AC_SUBST(WX_RESCOMP)

dnl GtkGLExt makes the GTK build's GL widget; the wx build draws in a wxGLCanvas
dnl and compiles no GtkGLExt code, so it does not need the library (current
dnl Linux distributions no longer package it).
if test "x$with_ui" = "xgtk" ; then
   AM_PATH_GTKGLEXT_1_0(1.0.0,,[exit 1])
fi

dnl macOS-only sources (Objective-C++) and their Linux counterparts
AM_CONDITIONAL(OS_DARWIN, test "$(uname)" = "Darwin")
AM_CONDITIONAL(UI_WX, test x$with_ui = xwx)


dnl ============================ OPENGL ===================
#
if test "$have_windows_mingw" = yes; then
  AC_CHECK_HEADER([GL/gl.h], [], AC_MSG_ERROR([GL header not found]))
  AC_CHECK_LIB(opengl32, main, COOT_OPENGL_LIBS="-lopengl32", AC_MSG_ERROR([GL lib required]))
  dnl GLU (picking, projection, quadrics) is a separate DLL on Windows
  AC_CHECK_LIB(glu32, main, COOT_OPENGL_LIBS="-lglu32 $COOT_OPENGL_LIBS", AC_MSG_ERROR([GLU lib required]), [-lopengl32])
elif test "$(uname)" = "Darwin"; then
  COOT_OPENGL_LIBS="-framework OpenGL"
else
  AC_CHECK_LIB(GL, glLineWidth, COOT_OPENGL_LIBS="-lGL")
  dnl GLU (picking, projection); the GTK build got it with GtkGLExt
  AC_CHECK_LIB(GLU, gluPerspective, COOT_OPENGL_LIBS="-lGLU $COOT_OPENGL_LIBS", [], [-lGL])
fi
AC_SUBST([COOT_OPENGL_LIBS], [${COOT_OPENGL_LIBS}])

dnl =========================== GLUT ================================

dnl Check for GLUT
#
AM_PATH_GLUT(, [echo You need the GLUT utility library; exit 1], AC_MSG_ERROR([Cannot find proper GLUT version]))

dnl Bandicoot: do NOT link freeglut on macOS. Every freeglut call now has a
dnl native replacement (elapsed-time timer, wire-sphere / solid-torus geometry,
dnl and bitmap text via bandicoot_gl_bitmap_string), so no glut symbol is
dnl referenced in the Apple build. Linking freeglut only dragged in Mesa libGL
dnl plus an X11 stack and forced a pointless XQuartz launch at startup
dnl (glutInit -> XOpenDisplay). GLUT_CFLAGS is kept so the header-only GLUT_*
dnl constants still resolve; only GLUT_LIBS (-lglut -lXmu) is dropped.
if test "$(uname)" = "Darwin"; then
  GLUT_LIBS=""
  AC_SUBST(GLUT_LIBS)
fi


dnl =========================== Python and Guile ======================

AM_WITH_PYTHON
AM_PATH_PYTHON

AM_WITH_GUILE_GTK
AM_PATH_GUILE_GTK

AX_BOOST_BASE(,,[AC_MSG_ERROR([No boost found])])

# Boost-Python is needed for RDKit interface.
# Actually, this should only be tested if enhanced-ligand-tools was passed - not all the time as
# we currently have. And in that case, it should be
# AX_BOOST_PYTHON(,,[AC_MSG_ERROR([No boost-python found])]) because it is required.
# FIXME Later.
AX_BOOST_PYTHON


if test -z "$BOOST_PYTHON_LIB" ; then
   echo BOOST_PYTHON_LIB has not been set - continuing without boost-python \(no RDKit support\)
fi

# So now BOOST_PYTHON_LIB is set (and that is typically "boost_python").
# How do we use that?  At the moment we want to only use 
# -l$(BOOST_PYTHON_LIB) when we have RDKIT_LIBS set

if test -z "$RDKIT_LIBS" ; then
   :
else 
   if test -z "$BOOST_PYTHON_LIB" ; then
      :
   else
      L_BOOST_PYTHON=-l$BOOST_PYTHON_LIB
      if test "$have_windows_mingw" = yes; then
         COOT_WINDOWS_CFLAGS+=" -DBOOST_SYSTEM_NO_DEPRECATED"
      fi
   fi
fi
AC_SUBST(L_BOOST_PYTHON)

dnl =========================== GooCanvas ================================

AM_PATH_GOOCANVAS
# give something for the preprocessor to chew on...
if test "$GOOCANVAS_CFLAGS" != "" ; then
   GOOCANVAS_CFLAGS="-DHAVE_GOOCANVAS $GOOCANVAS_CFLAGS"
fi

AC_ARG_WITH(enhanced-ligand-tools, [  --with-enhanced-ligand-tools with optional ligand-related dependencies ],
 coot_enhanced_ligand_additions="true",
 coot_enhanced_ligand_additions="false")

# but we can't use enhanced-ligand-tools without python:
if $coot_enhanced_ligand_additions = true ; then
   if test -n "$COOT_USE_PYTHON_TRUE" ; then
      echo Configuration error: cant use enhanced-ligand-tools without python
      exit 1
   fi
fi

AC_ARG_WITH(rdkit-prefix, [location of the RDKit package], rdkit_prefix="$withval", rdkit_prefix="")

if test x$rdkit_prefix = x ; then
  :
else
   rdkit_install_dir="$withval"
   # better RDKit linking I hope
   # coordgen and maeparser are not listed: current RDKit uses them as
   # external libraries, which its own dylibs already link.
   RDKIT_CXXFLAGS="-I$rdkit_install_dir/include/rdkit -DRDKIT_HAS_CAIRO_SUPPORT"
   # RDKit's inline functions expand __FILE__ in their assertion macros, which
   # would otherwise embed the RDKit install path in shipped binaries. This is
   # a compiler-only option, so it goes in CXXFLAGS: RDKIT_CXXFLAGS is also
   # handed to swig, which rejects it.
   CXXFLAGS="$CXXFLAGS -fmacro-prefix-map=$rdkit_install_dir/include/rdkit/=rdkit/"
   # Boost.Serialization follows the naming of the Boost.Python found above:
   # some Boost installs (MSYS2) ship only the tagged -mt names.
   case "$BOOST_PYTHON_LIB" in
     *-mt*) boost_serialization_lib=boost_serialization-mt ;;
     *)     boost_serialization_lib=boost_serialization ;;
   esac
   RDKIT_LIBS="-L$rdkit_install_dir/lib -lRDKitMolDraw2D -lRDKitForceFieldHelpers -lRDKitDescriptors -lRDKitForceField -lRDKitSubstructMatch -lRDKitOptimizer -lRDKitDistGeomHelpers -lRDKitDistGeometry -lRDKitChemReactions -lRDKitAlignment -lRDKitEigenSolvers -lRDKitDepictor -lRDKitMolChemicalFeatures -lRDKitSubgraphs -lRDKitPartialCharges -lRDKitFileParsers -lRDKitRDGeometryLib -lRDKitGraphMol -lRDKitShapeHelpers -lRDKitFingerprints -lRDKitMolAlign -lRDKitMolTransforms -lRDKitChemTransforms -lRDKitSmilesParse -lRDKitFilterCatalog -lRDKitCatalogs -lRDKitSubgraphs -lRDKitDataStructs -lRDKitPartialCharges -lRDKitRDGeneral -l$boost_serialization_lib -l$BOOST_PYTHON_LIB $PYTHON_LIBS"
fi

if test x$coot_enhanced_ligand_additions = xtrue ; then
   ENHANCED_LIGAND_TOOLS_CPPFLAGS=-DMAKE_ENHANCED_LIGAND_TOOLS
else
   ENHANCED_LIGAND_TOOLS_CPPFLAGS=""
fi

echo ENHANCED_LIGAND_TOOLS_CPPFLAGS $ENHANCED_LIGAND_TOOLS_CPPFLAGS

AC_ARG_WITH(lidia-only, [  --with-lidia-only build lidia only (not coot) ],
 lidia_only="yes",
 lidia_only="no")
AM_CONDITIONAL([COND_LIDIA_ONLY], [test "$lidia_only" = yes])

AM_CONDITIONAL(MAKE_ENHANCED_LIGAND_TOOLS, test x$coot_enhanced_ligand_additions = xtrue)
AC_SUBST(ENHANCED_LIGAND_TOOLS_CPPFLAGS)

AC_SUBST(RDKIT_CXXFLAGS)
AC_SUBST(RDKIT_LIBS)

AC_SUBST(MOLTRIANGLES_CPPFLAGS)
AC_SUBST(MOLTRIANGLES_LIBS)

AC_SUBST(COOT_BUILD_INFO_STRING)


# #defines for SWIG:
#
# SWIG_FLAGS is something of a misnomer.  It actually defines
# COOT_USE_GTK2_INTERFACE, which is needed to correctly declare the
# correct callbacks in both GTK1 and GTK2 regimes.
#
if test $coot_gtk2 = TRUE ; then
  SWIG_FLAGS="-DCOOT_USE_GTK2_INTERFACE"
else 
  # the creation of coot.py in the src dir (currently) relies on
  # SWIG_FLAGS being blank for the GTK1 version.
  SWIG_FLAGS=""
fi
dnl echo ....... SWIG_FLAGS=$SWIG_FLAGS
AC_SUBST(SWIG_FLAGS)

AM_CONDITIONAL(USING_GTK2_VERSION, test x$coot_gtk2 = xTRUE)



dnl check for guile modules www and gtk here.

dnl check for GSL
dnl AC_CHECK_LIB(m,main)
dnl AC_CHECK_LIB(gslcblas,main)
dnl AC_CHECK_LIB(gsl,main)


AM_WITH_MYSQL_DATABASE

COOT_CURL

# 20090613 We need to be able to determine the build type, and embed
# that value in to coot binary.  We need to do that for the updating
# Coot.  THe build type will be set by COOT_SYS_BUILD_TYPE.  Which is 
# for now one variable.  I may split it into os/os-ver/python/arch etc 
# later.
AM_COOT_SYS_BUILD_TYPE


dnl Fix this another time.
dnl dnl Add the languages which your application supports here.
dnl ALL_LINGUAS="es es_ES"
dnl # AM_GNU_GETTEXT
dnl GETTEXT_PACKAGE=coot
dnl dnl we need to export ALL_LINGUAS here otherwise it is not expanded
dnl dnl for GTk1 on cycle at least, so that we would get:
dnl dnl No rule to make target `@ALL_LINGUAS@.po', needed by `@ALL_LINGUAS@ .gmo'.
dnl AC_SUBST(ALL_LINGUAS)
dnl AC_SUBST(GETTEXT_PACKAGE)
dnl AM_GLIB_GNU_GETTEXT

dnl dnl For now: just include the declarations for config.h.in
dnl AH_TEMPLATE([ENABLE_NLS], [Define if NLS support is used])
dnl AH_TEMPLATE([PACKAGE_LOCALE_DIR], [Directory of locales])


dnl Set PACKAGE_LOCALE_DIR in config.h.
# if test "x${prefix}" = "xNONE"; then
  # AC_DEFINE_UNQUOTED(PACKAGE_LOCALE_DIR, "${ac_default_prefix}/${DATADIRNAME}/locale")
# else
  # AC_DEFINE_UNQUOTED(PACKAGE_LOCALE_DIR, "${prefix}/${DATADIRNAME}/locale")
# fi

AC_OUTPUT([
Makefile
macros/Makefile
pdb-templates/Makefile
python/Makefile
compat/Makefile
utils/Makefile
coot-utils/Makefile
protein_db/Makefile
ccp4mg-utils/Makefile
coords/Makefile
db-main/Makefile
density-contour/Makefile
angles/Makefile
mini-mol/Makefile
skeleton/Makefile
ligand/Makefile
geometry/Makefile
ideal/Makefile
build/Makefile
analysis/Makefile
high-res/Makefile
tw/Makefile
cootaneer/Makefile
cootilus/Makefile
greg-tests/Makefile
python-tests/Makefile
lidia-core/Makefile
goograph/Makefile
lbg/Makefile
doc/Makefile
src/Makefile
src/bcoot
python/coot_load_modules.py
data/Makefile
data/rama-coeffs/Makefile
data/metal/Makefile
data/cho-models/Makefile
data/cho-acedrg/Makefile
pixmaps/Makefile
pixmaps/icons/Makefile
rama-data/Makefile
man/Makefile
pli/Makefile
fonts/Makefile
pyrogen/Makefile
pyrogen/pyrogen
auxil/Makefile
auxil/catcheck/Makefile	
auxil/rama/Makefile	
auxil/sec-str/Makefile	
auxil/strand-analysis/Makefile	
auxil/vectors/Makefile
rcrane/Makefile
])
# removed setup/Makefile
# po/Makefile.in
# lbg/Makefile

# GETTEXT related things: When AM_GNU_GETTEXT get enabled, these get enabled.
# po/Makefile
# intl/Makefile - sigh.  Fix this later, not now.


# or maybe:
#],[sed -e "/POTFILES =/r po/POTFILES" po/Makefile.in > po/Makefile])

