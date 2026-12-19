# Installing a Bandicoot binary tarball

These instructions cover the prebuilt distributions:

- macOS  : `bandicoot-<version>-darwin-arm64.tar.gz`
- Linux  : `bandicoot-<version>-linux-x86_64.tar.gz`
- Windows: `bandicoot-<version>-windows-x86_64-setup.exe`

If you prefer to build Bandicoot from source code instead, see the [build from sources guide](BUILD.md).


## Install (Windows 11)

1. Run the executable `bandicoot-<version>-windows-x86_64-setup.exe`
2. Follow instructions in the installer GUI
3. Launch from the desktop shortcut or the Start menu

## Install (MacOS and Linux)

**NOTE**: Bandicoot has been tested on MacOS 26 Tahoe and Ubuntu 22.04, 24.04 and 26.04. It can be built from sources on Ubuntu 20.04. If you install or build Bandicoot on any other system and experience system-specific problems, we encourage you to submit a bug report through the [Bandicoot GitHub issues page](https://github.com/fraser-lab/bandicoot/issues).

1. Extract the tarball anywhere:

	a. on MacOS:
   ```sh
   tar -xvf bandicoot-<version>-darwin-arm64.tar.gz
   ```
	b. on Linux:
   ```sh
   tar -xvf bandicoot-<version>-linux-x86_64.tar.gz
   ```
   This creates a `bandicoot-<version>/` directory (e.g. `bandicoot_0.3.0.2`) with `bin/`, `lib/`, `libexec/`, `share/`, and a `setup.sh` helper.


2. Run the one-time setup script:
   ```sh
   cd bandicoot-<version>
   ./setup.sh --add-to-path
   ```

  **NOTE:** On Linux, `setup.sh` also adds Bandicoot to the desktop's application menu; on both operating systems, `--add-to-path` adds the path to Bandicoot executable to the RC file (`.bashrc`, `.zshrc` or the like).

  **NOTE:** If you don't want install to add the Bandicoot path to your `PATH`, omit the `--add-to-path` option. You can add the path manually, e.g. for `bash` or `zsh`:
   ```sh
   export PATH="$PWD/bin:$PATH"
   ```

3. Launch

	`./bandicoot-<version>/bin/bcoot`

or, with `PATH` set:

	`bcoot`


## Upgrading from 0.3.1.6 or earlier

Bandicoot no longer shares names with Coot:

- The launch command is `bcoot`; `coot` is gone.
- Preferences live in `~/.bcoot-preferences/`. On first start Bandicoot copies
  the settings it wrote itself from `~/.coot-preferences/`; any other scripts
  kept there (for example `template_key_bindings.py` or `record_sessions.py`)
  need to be copied across by hand. `~/.coot.py` is read only when there is no
  `~/.bcoot.py`.
- Files written in the working directory are `0-bcoot.state.py`,
  `0-bcoot-history.py` and `bcoot-backup/`. An older `0-coot.state.py` is still
  offered when there is no `0-bcoot.state.py`, and backups in `coot-backup/` are
  still offered for recovery.
- Environment variables are named `BCOOT_*` (`BCOOT_HOME`, `BCOOT_BACKUP_DIR`,
  `BCOOT_REFMAC_LIB_DIR`, ...). The `COOT_*` name is used when the `BCOOT_*`
  one is not set.

## Uninstall (MacOS and Linux)

Delete the extracted directory. Bandicoot writes its own runtime files
(`0-bcoot-history.py`, `0-bcoot.state.py`, `bcoot-backup/`) in the working
directory you launch from, and keeps its preferences in `~/.bcoot-preferences/`
— clean those up if you want a fully clean removal.

`setup.sh` also wrote `~/.local/share/applications/bandicoot.desktop` and, with
`--add-to-path`, a line ending in `# bandicoot:path-entry` in your shell
startup file; remove those too.

## Troubleshooting

### MacOS

- **Icons missing on most toolbar buttons** - Bandicoot hasn't been properly set up, usually because `setup.sh` was not run after unpacking the tarball. See [Installation](#Install) for how to run the setup script.
- **`dyld: Library not loaded: @rpath/libclipper-...`** — the bundled
  copy of that library is missing from your extracted tree. Re-extract
  the tarball; do not move individual files out of `lib/`.
- **Spotlight / Launchpad can't find Bandicoot** — rerun `./setup.sh`;
  the `.desktop` file is installed into `~/.local/share/applications/`.


### Linux

- **`version 'GLIBC_2.xx' not found`** — the system is older than the one the
  tarball was built on. Build from source instead (see [BUILD.md](BUILD.md)).
- **The 3D view freezes and the terminal repeats `amdgpu: The CS has been
  cancelled because the context is lost`** (often with the screen blanking for
  a moment) — the graphics driver reset the GPU. To confirm it is the driver,
  run `LIBGL_ALWAYS_SOFTWARE=1 bcoot`: slow, but not affected. Updating the
  graphics driver (Mesa) is the remedy. (**NOTE**: So far this effect has only been seen when using `Ligand -> FLEV This Residue`.)

