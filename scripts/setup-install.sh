#!/bin/bash
# Bandicoot one-time install setup. Run after extracting the tarball:
#
#   cd bandicoot-0.0.0.1
#   ./setup.sh
#
# Does the friendly post-install steps so the user doesn't have to:
#   1. Strips com.apple.quarantine recursively so macOS doesn't gate every
#      binary on first launch.
#   2. Ad-hoc-codesigns the Mach-O files so Gatekeeper sees a (locally)
#      valid signature instead of an unsigned binary.
#   3. (Homebrew is no longer required at runtime: since v0.1.4.10 the whole
#      GTK2-Quartz stack is bundled too, alongside the already-bundled
#      clipper / mmdb2 / ssm / fftw2 / Python. No conda, no Homebrew.)
#   4. Regenerates the gdk-pixbuf loaders.cache for the bundled image
#      loaders so .svg icons (water-drop, etc.) render correctly.
#   5. Installs .desktop / appdata.xml into ~/.local/share/applications/
#      so Spotlight / Launchpad can find Bandicoot.
#   6. Optionally adds the install's bin/ to PATH by writing a tagged
#      `export PATH=...` line to your shell rc (use --add-to-path).
#
# On Linux, steps 1 and 2 do not apply, step 3 checks for the system libraries
# the tarball relies on (offering to install missing ones with apt), and step 5
# registers the app with the desktop's application menu.
#
# Idempotent: re-running is safe. Uses sudo only to install missing system
# libraries on Linux, and only after asking.
#
# Exit code is 0 on success; non-zero if a prerequisite was missing
# (Bandicoot may still launch but some features won't work).

set -u

INSTALL_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ARROW="==>"
WARN="!!"
CHECK="ok"

# ----------------------------------------------------------------------
# argument parsing
# ----------------------------------------------------------------------

ADD_TO_PATH=0
SKIP_SIGN=0
for arg in "$@"; do
    case "$arg" in
        --add-to-path)  ADD_TO_PATH=1 ;;
        --no-codesign)  SKIP_SIGN=1 ;;
        -h|--help)
            sed -n '2,20p' "$0"
            echo "Flags:"
            echo "  --add-to-path   add Bandicoot's bin/ to PATH via your shell rc"
            echo "  --no-codesign   skip the ad-hoc codesign step"
            echo "  -h, --help      this message"
            exit 0
            ;;
        *)
            echo "$WARN unknown argument: $arg (try --help)" >&2
            exit 2
            ;;
    esac
done

PROBLEMS=0
note_problem() { PROBLEMS=$(( PROBLEMS + 1 )); }

# ----------------------------------------------------------------------
# sanity: macOS + arch
# ----------------------------------------------------------------------

OS="$(uname)"
case "$OS" in
    Darwin)
        if [ "$(uname -m)" != "arm64" ]; then
            echo "$WARN this build is for Apple Silicon (arm64). Detected: $(uname -m)." >&2
            note_problem
        fi
        ;;
    Linux)
        if [ "$(uname -m)" != "x86_64" ]; then
            echo "$WARN this build is for x86_64. Detected: $(uname -m)." >&2
            note_problem
        fi
        ;;
    *)
        echo "$WARN this setup script is for macOS and Linux only. Skipping." >&2
        exit 1
        ;;
esac

echo "$ARROW Bandicoot install at: $INSTALL_DIR"

# ----------------------------------------------------------------------
# 1. quarantine
# ----------------------------------------------------------------------

if [ "$OS" = "Darwin" ]; then
echo "$ARROW Stripping com.apple.quarantine (so Gatekeeper doesn't prompt)..."
xattr -dr com.apple.quarantine "$INSTALL_DIR" 2>/dev/null || true
echo "    $CHECK quarantine cleared"
fi

# ----------------------------------------------------------------------
# 2. ad-hoc codesign (local signature; not Apple Developer notarization)
# ----------------------------------------------------------------------

if [ "$OS" = "Darwin" ] && [ "$SKIP_SIGN" -eq 0 ]; then
    if [ -x "$INSTALL_DIR/codesign-install.sh" ]; then
        # Delegate to the shared signing helper shipped alongside this
        # script -- the single source of truth for the signing policy. See
        # its header for why the tree must be re-signed after the
        # install_name_tool relocation the build performs.
        "$INSTALL_DIR/codesign-install.sh" "$INSTALL_DIR" || note_problem
    elif command -v codesign >/dev/null 2>&1; then
        echo "$ARROW Ad-hoc-codesigning Mach-O files (suppresses repeat Gatekeeper prompts)..."

        # Bandicoot v0.1.0.0: coot-bin embeds Python and dlopens
        # conda-shipped libraries (libpython3.13, etc.). For that to
        # work under macOS's hardened runtime, coot-bin needs three
        # entitlements:
        #   disable-library-validation -- allow loading libs signed
        #     by anyone (not just our ad-hoc signer).
        #   allow-unsigned-executable-memory + allow-jit -- some
        #     Python extensions (ctypes, cffi) generate executable
        #     memory at runtime.
        # Without them, dyld silently SIGKILLs the process. Generated
        # plist is dropped here so we don't depend on ship-time state.
        ENT_PLIST="$INSTALL_DIR/.bandicoot-coot-bin.entitlements"
        cat > "$ENT_PLIST" <<'EOF'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>com.apple.security.cs.disable-library-validation</key><true/>
  <key>com.apple.security.cs.allow-unsigned-executable-memory</key><true/>
  <key>com.apple.security.cs.allow-jit</key><true/>
</dict>
</plist>
EOF

        SIGNED=0
        for d in "$INSTALL_DIR/libexec" "$INSTALL_DIR/lib" "$INSTALL_DIR/bin"; do
            [ -d "$d" ] || continue
            while IFS= read -r f; do
                if file -b "$f" 2>/dev/null | grep -q "Mach-O"; then
                    case "$(basename "$f")" in
                        Bandicoot|coot-bin)
                            # The main executable (installed as "Bandicoot",
                            # formerly "coot-bin"). Both matched for safety.
                            # Apply with hardened runtime + entitlements.
                            codesign --force --sign - \
                                --entitlements "$ENT_PLIST" \
                                --options runtime \
                                "$f" >/dev/null 2>&1 && \
                                SIGNED=$(( SIGNED + 1 )) || true
                            ;;
                        *)
                            # Other Mach-O files (bundled dylibs, helper
                            # binaries): plain ad-hoc, no entitlements.
                            codesign --force --sign - "$f" >/dev/null 2>&1 && \
                                SIGNED=$(( SIGNED + 1 )) || true
                            ;;
                    esac
                fi
            done < <(find "$d" -type f)
        done
        echo "    $CHECK signed $SIGNED Mach-O files (Bandicoot gets Python-enabling entitlements)"
    else
        echo "$WARN codesign not found in PATH; skipping signing step." >&2
    fi
fi

# ----------------------------------------------------------------------
# 3. prerequisite checks
# ----------------------------------------------------------------------

# Homebrew is no longer a runtime requirement. Since v0.1.4.10 the entire
# GTK2-Quartz stack (gtk+, glib, gobject, pango, cairo, gdk-pixbuf, atk,
# harfbuzz, freetype, fontconfig, gsl, ...) is bundled into lib/ alongside the
# already-bundled conda/crystallography libraries and rewritten to @rpath, so
# the install runs on a Mac with no /opt/homebrew at all. freeglut is no longer
# linked either (its calls have native replacements), which also removed the
# vestigial XQuartz launch. See scripts/bundle_homebrew_deps.sh.

# clipper / mmdb2 / ssm / ccp4c / fftw2 / libc++ are now bundled into
# the install tree (lib/), so this script no longer needs to verify
# that the user has them installed via conda. Miniconda is still the
# build environment for those libraries, but end users don't need it.

# ----------------------------------------------------------------------
# 3b. Linux: the system libraries the tarball relies on
# ----------------------------------------------------------------------
# The C library, OpenGL, X11, fontconfig and the like are left to the system,
# since they must match its kernel, drivers and desktop; a minimal install can
# lack some of them. Name what is missing and offer to install it.

# The libraries the bundled programs and libraries need but cannot find.
missing_system_libs() {
    { find "$INSTALL_DIR/bin" "$INSTALL_DIR/libexec" -type f
      # a wheel's libraries carry their own dependencies
      find "$INSTALL_DIR/lib" -type f -name '*.so*' -not -path '*/site-packages/*/*'
    } 2>/dev/null | while IFS= read -r f; do
        [ "$(head -c 4 "$f" 2>/dev/null | od -An -c | tr -d ' ')" = '177ELF' ] || continue
        ldd "$f" 2>/dev/null | awk '/=> not found/ {print $1}'
    done | sort -u
}

# Debian / Ubuntu package names that may provide a library, most likely first.
lib_package_candidates() {   # <soname>
    local so="$1" base ver name
    case "$so" in
        ld-linux*|libc.so.*|libm.so.*|libdl.so.*|libpthread.so.*|librt.so.*|libresolv.so.*|\
        libutil.so.*|libanl.so.*|libmvec.so.*|libBrokenLocale.so.*|libthread_db.so.*)
                            echo libc6; return ;;
        libcrypt.so.1)      echo libcrypt1; return ;;
        libnsl.so.2)        echo libnsl2; return ;;
        libz.so.1)          echo zlib1g; return ;;
        libharfbuzz.so.0)   echo libharfbuzz0b; return ;;
        libGLdispatch.so.0) echo libglvnd0; return ;;
        libGLESv2.so.2)     echo libgles2; return ;;
        libGLESv1_CM.so.1)  echo libgles1; return ;;
        libglapi.so.0)      echo "libglapi0 libglapi-mesa"; return ;;
        libGLU.so.1)        echo libglu1-mesa; return ;;
    esac
    # Debian's rule: the name in lower case with "_" as "-", then the major
    # version, with a "-" between them when the name ends in a digit
    base="${so%%.so*}"
    ver="${so#*.so.}"
    [ "$ver" = "$so" ] && ver="" || ver="${ver%%.*}"
    name="$(printf '%s' "$base" | tr 'A-Z_' 'a-z-')"
    case "$name" in *[0-9]) [ -n "$ver" ] && name="${name}-" ;; esac
    # libraries renamed in the 64-bit time_t transition carry a t64 suffix
    echo "${name}${ver}t64 ${name}${ver}"
}

if [ "$OS" = "Linux" ]; then
    echo "$ARROW Checking the system libraries Bandicoot needs..."
    MISSING_LIBS="$(missing_system_libs)"
    if [ -z "$MISSING_LIBS" ]; then
        echo "    $CHECK all present"
    else
        echo "    $WARN missing from this system:" >&2
        for so in $MISSING_LIBS; do echo "        $so" >&2; done
        if command -v apt-cache >/dev/null 2>&1 && command -v dpkg >/dev/null 2>&1; then
            # an x86_64 build on another architecture needs the amd64 packages
            ARCH_SUFFIX=""
            [ "$(dpkg --print-architecture 2>/dev/null)" = "amd64" ] || ARCH_SUFFIX=":amd64"
            PKGS=""
            UNKNOWN=""
            for so in $MISSING_LIBS; do
                found=""
                for p in $(lib_package_candidates "$so"); do
                    if apt-cache show "$p$ARCH_SUFFIX" >/dev/null 2>&1; then
                        found="$p$ARCH_SUFFIX"
                        break
                    fi
                done
                if [ -n "$found" ]; then
                    case " $PKGS " in *" $found "*) ;; *) PKGS="$PKGS $found" ;; esac
                else
                    UNKNOWN="$UNKNOWN $so"
                fi
            done
            if [ -n "$PKGS" ]; then
                echo "    They are in these packages:$PKGS" >&2
                echo "    To install them:  sudo apt-get install$PKGS" >&2
                answer=""
                if [ -t 0 ] && command -v sudo >/dev/null 2>&1; then
                    read -r -p "    Install them now? [y/N] " answer
                fi
                case "$answer" in
                    y|Y|yes|Yes|YES)
                        # apt shows what else it would install or upgrade, and asks again
                        sudo apt-get install $PKGS
                        MISSING_LIBS="$(missing_system_libs)"
                        if [ -z "$MISSING_LIBS" ]; then
                            echo "    $CHECK all present now"
                            UNKNOWN=""
                        else
                            echo "    $WARN still missing:" $MISSING_LIBS >&2
                            note_problem
                        fi
                        ;;
                    *)
                        note_problem
                        ;;
                esac
            fi
            if [ -n "$UNKNOWN" ]; then
                echo "    $WARN no package found for:$UNKNOWN" >&2
                note_problem
            fi
        else
            echo "    Install them with your distribution's package manager." >&2
            note_problem
        fi
    fi
fi

# ----------------------------------------------------------------------
# 4. regenerate gdk-pixbuf loaders.cache for the bundled loaders
# ----------------------------------------------------------------------
#
# Bandicoot ships its own copy of the gdk-pixbuf loaders (PNG / JPEG /
# SVG / ...) under lib/gdk-pixbuf-2.0/2.10.0/loaders/. The companion
# loaders.cache file lists each loader's absolute path, so it has to be
# (re)generated on the user's machine -- wherever they extracted the
# tarball. bcoot.in points GTK at this cache via GDK_PIXBUF_MODULE_FILE.

PIXBUF_LOADERS_DIR="$INSTALL_DIR/lib/gdk-pixbuf-2.0/2.10.0/loaders"
PIXBUF_CACHE="$INSTALL_DIR/lib/gdk-pixbuf-2.0/2.10.0/loaders.cache"
# Bundled since v0.1.4.10 (scripts/bundle_pixbuf_loaders.sh) so the cache can be
# generated with NO Homebrew -- the install is self-contained. Uses the bundled
# gdk-pixbuf via @rpath; no /opt/homebrew dependency.
QUERY_BIN="$INSTALL_DIR/libexec/gdk-pixbuf-query-loaders"

if [ -d "$PIXBUF_LOADERS_DIR" ]; then
    echo "$ARROW Generating gdk-pixbuf loaders.cache..."
    if [ ! -x "$QUERY_BIN" ]; then
        echo "    $WARN bundled gdk-pixbuf-query-loaders missing ($QUERY_BIN)." >&2
        echo "      SVG/PNG toolbar icons may not render. Re-extract the tarball" >&2
        echo "      cleanly (don't move files out of libexec/ or lib/)." >&2
        note_problem
    else
        # Enumerate the bundled loaders explicitly so the cache lists
        # the install-relative paths and not whatever is on $PATH.
        LOADER_FILES=()
        while IFS= read -r f; do
            LOADER_FILES+=("$f")
        done < <(find "$PIXBUF_LOADERS_DIR" -type f \( -name '*.so' -o -name '*.dylib' \) | sort)
        if [ "${#LOADER_FILES[@]}" -eq 0 ]; then
            echo "    $WARN no loaders found under $PIXBUF_LOADERS_DIR" >&2
            note_problem
        else
            # GDK_PIXBUF_MODULEDIR is informational here -- the explicit
            # file args determine which loaders enter the cache.
            if GDK_PIXBUF_MODULEDIR="$PIXBUF_LOADERS_DIR" \
               "$QUERY_BIN" "${LOADER_FILES[@]}" > "$PIXBUF_CACHE.tmp" 2>/dev/null; then
                mv "$PIXBUF_CACHE.tmp" "$PIXBUF_CACHE"
                echo "    $CHECK wrote $PIXBUF_CACHE (${#LOADER_FILES[@]} loaders)"
            else
                rm -f "$PIXBUF_CACHE.tmp"
                echo "    $WARN gdk-pixbuf-query-loaders failed" >&2
                note_problem
            fi
        fi
    fi
fi

# ----------------------------------------------------------------------
# 4b. regenerate gtk.immodules for the bundled GTK2 input-method modules
# ----------------------------------------------------------------------
# Same shape as the loaders.cache above, and same reason: the cache records
# absolute module paths, so it can only be written where the tree finally lives.
#
# It matters even though input methods are niche. Without this file GTK falls
# back to scanning its COMPILED-IN module directory -- which is Homebrew's, since
# the bundled GTK is Homebrew's build. On a machine that has Homebrew's gtk+2
# that loads a second copy of gtk/gdk/gio into the process ("Class GdkQuartzView
# is implemented in both ..."). bcoot.in exports GTK_IM_MODULE_FILE at this path.
IM_MODULES_DIR="$INSTALL_DIR/lib/gtk-2.0/2.10.0/immodules"
IM_CACHE="$INSTALL_DIR/lib/gtk-2.0/2.10.0/gtk.immodules"
IM_QUERY_BIN="$INSTALL_DIR/libexec/gtk-query-immodules-2.0"

if [ -d "$IM_MODULES_DIR" ]; then
    echo "$ARROW Generating gtk.immodules..."
    if [ ! -x "$IM_QUERY_BIN" ]; then
        echo "    $WARN bundled gtk-query-immodules-2.0 missing ($IM_QUERY_BIN)." >&2
        note_problem
    else
        IM_FILES=()
        while IFS= read -r f; do
            IM_FILES+=("$f")
        done < <(find "$IM_MODULES_DIR" -type f -name '*.so' | sort)
        if [ "${#IM_FILES[@]}" -eq 0 ]; then
            echo "    $WARN no immodules found under $IM_MODULES_DIR" >&2
            note_problem
        elif "$IM_QUERY_BIN" "${IM_FILES[@]}" > "$IM_CACHE.tmp" 2>/dev/null; then
            mv "$IM_CACHE.tmp" "$IM_CACHE"
            echo "    $CHECK wrote $IM_CACHE (${#IM_FILES[@]} modules)"
        else
            rm -f "$IM_CACHE.tmp"
            echo "    $WARN gtk-query-immodules-2.0 failed" >&2
            note_problem
        fi
    fi
fi

# ----------------------------------------------------------------------
# 5. .desktop + appdata.xml in user-local applications dir
# ----------------------------------------------------------------------

if [ "$OS" = "Darwin" ]; then
    echo "$ARROW Registering app metadata for Spotlight / Launchpad..."
else
    echo "$ARROW Adding Bandicoot to the desktop's application menu..."
fi
USER_APPS="$HOME/.local/share/applications"
USER_APPDATA="$HOME/.local/share/appdata"
mkdir -p "$USER_APPS" "$USER_APPDATA"
if [ -f "$INSTALL_DIR/share/applications/coot.desktop" ]; then
    cp -f "$INSTALL_DIR/share/applications/coot.desktop" "$USER_APPS/bandicoot.desktop"
    # Patch Exec= to absolute path of bcoot so users don't need PATH set
    if [ -x "$INSTALL_DIR/bin/bcoot" ]; then
        sed -i.bak "s|^Exec=.*|Exec=$INSTALL_DIR/bin/bcoot|" "$USER_APPS/bandicoot.desktop" && \
            rm -f "$USER_APPS/bandicoot.desktop.bak"
    fi
    # the menu shows this name and icon
    sed -i.bak "s|^Name=.*|Name=Bandicoot|" "$USER_APPS/bandicoot.desktop" && \
        rm -f "$USER_APPS/bandicoot.desktop.bak"
    if [ -f "$INSTALL_DIR/share/coot/pixmaps/bandicoot.png" ]; then
        sed -i.bak "s|^Icon=.*|Icon=$INSTALL_DIR/share/coot/pixmaps/bandicoot.png|" "$USER_APPS/bandicoot.desktop" && \
            rm -f "$USER_APPS/bandicoot.desktop.bak"
    fi
    echo "    $CHECK $USER_APPS/bandicoot.desktop"
fi
if [ -f "$INSTALL_DIR/share/appdata/coot.appdata.xml" ]; then
    cp -f "$INSTALL_DIR/share/appdata/coot.appdata.xml" "$USER_APPDATA/bandicoot.appdata.xml"
    echo "    $CHECK $USER_APPDATA/bandicoot.appdata.xml"
fi

# ----------------------------------------------------------------------
# 6. optional PATH-via-shell-rc
# ----------------------------------------------------------------------

if [ "$ADD_TO_PATH" -eq 1 ]; then
    # Pick the right rc file from the user's login shell. On macOS the
    # bash login shell reads ~/.bash_profile (not ~/.bashrc); zsh reads
    # ~/.zshrc since macOS Catalina made zsh the default.
    case "$(basename "${SHELL:-/bin/bash}")" in
        zsh)  RC_FILE="$HOME/.zshrc" ;;
        bash) if [ "$OS" = "Darwin" ]; then RC_FILE="$HOME/.bash_profile"
              else RC_FILE="$HOME/.bashrc"; fi ;;
        *)    RC_FILE="" ;;
    esac

    # Tagged line -- grep target for idempotent re-runs and a hint for
    # users grepping their rc later to understand what added this.
    PATH_TAG="# bandicoot:path-entry"
    PATH_LINE="export PATH=\"$INSTALL_DIR/bin:\$PATH\"  $PATH_TAG"

    if [ -z "$RC_FILE" ]; then
        echo "$WARN Couldn't auto-detect your shell ($SHELL). Add this line to your" >&2
        echo "       shell rc manually:" >&2
        echo "         $PATH_LINE" >&2
        note_problem
    else
        # Remove any prior tagged line (handles re-runs after a move/reinstall).
        if [ -f "$RC_FILE" ] && grep -q "$PATH_TAG" "$RC_FILE"; then
            tmp="$RC_FILE.bandicoot-tmp"
            grep -v "$PATH_TAG" "$RC_FILE" > "$tmp" && mv "$tmp" "$RC_FILE"
            echo "$ARROW Replacing prior bandicoot PATH entry in $RC_FILE"
        else
            echo "$ARROW Adding Bandicoot to PATH via $RC_FILE"
        fi
        printf '\n%s\n' "$PATH_LINE" >> "$RC_FILE"
        echo "    $CHECK appended: $PATH_LINE"
        echo "    Open a new terminal, or run:  source $RC_FILE"
    fi
fi

# ----------------------------------------------------------------------
# summary
# ----------------------------------------------------------------------

echo ""
if [ "$PROBLEMS" -eq 0 ]; then
    echo "Setup complete. Launch with:"
    echo "    $INSTALL_DIR/bin/bcoot"
    exit 0
else
    echo "Setup finished with $PROBLEMS problem(s) above. Bandicoot may still launch,"
    echo "but please resolve the warnings before reporting issues."
    exit 1
fi
