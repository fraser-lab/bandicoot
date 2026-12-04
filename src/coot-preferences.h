
#define COOT_GENERAL_PREFERENCES           0
#define COOT_BOND_PREFERENCES              1
#define COOT_MAP_PREFERENCES               2
#define COOT_GEOMETRY_PREFERENCES          3
#define COOT_COLOUR_PREFERENCES            4
#define COOT_OTHER_PREFERENCES             5

#define PREFERENCES_FILE_CHOOSER                   0
#define PREFERENCES_FILE_OVERWRITE                 1
#define PREFERENCES_FILE_FILTER                    2
#define PREFERENCES_FILE_SORT_DATE                 3
#define PREFERENCES_ACCEPT_DIALOG_DOCKED           4
#define PREFERENCES_IMMEDIATE_REPLACEMENT          5
#define PREFERENCES_VT_SURFACE                     6
#define PREFERENCES_RECENTRE_PDB                   7
#define PREFERENCES_BONDS_THICKNESS                8
#define PREFERENCES_BOND_COLOUR_ROTATION_C_ONLY    9 
#define PREFERENCES_MAP_RADIUS                    10
#define PREFERENCES_MAP_ISOLEVEL_INCREMENT        11
#define PREFERENCES_DIFF_MAP_ISOLEVEL_INCREMENT   12
#define PREFERENCES_MAP_SAMPLING_RATE             13
#define PREFERENCES_DYNAMIC_MAP_SAMPLING          14
#define PREFERENCES_DYNAMIC_MAP_SIZE_DISPLAY      15
#define PREFERENCES_SWAP_DIFF_MAP_COLOURS         16
#define PREFERENCES_SMOOTH_SCROLL                 17
#define PREFERENCES_SMOOTH_SCROLL_STEPS           18
#define PREFERENCES_SMOOTH_SCROLL_LIMIT           19
#define PREFERENCES_MAP_DRAG                      20
#define PREFERENCES_MARK_CIS_BAD                  21
#define PREFERENCES_BG_COLOUR                     22
#define PREFERENCES_ANTIALIAS                     23
#define PREFERENCES_CONSOLE_COMMANDS              24
#define PREFERENCES_REFINEMENT_SPEED              25
#define PREFERENCES_SPIN_SPEED                    26
#define PREFERENCES_BOND_COLOURS_MAP_ROTATION     27
#define PREFERENCES_FONT_SIZE                     28
#define PREFERENCES_FONT_COLOUR                   29
#define PREFERENCES_PINK_POINTER                  30
#define PREFERENCES_TIPS                          31
#define PREFERENCES_MODEL_TOOLBAR_SHOW            32
#define PREFERENCES_MODEL_TOOLBAR_POSITION        33
#define PREFERENCES_MODEL_TOOLBAR_STYLE           34
#define PREFERENCES_MODEL_TOOLBAR_ICONS           35
#define PREFERENCES_MAIN_TOOLBAR_SHOW             36
#define PREFERENCES_MAIN_TOOLBAR_POSITION         37
#define PREFERENCES_MAIN_TOOLBAR_STYLE            38
#define PREFERENCES_MAIN_TOOLBAR_ICONS            39
#define PREFERENCES_ACCEPT_DIALOG_DOCKED_SHOW     40
#define PREFERENCES_MAP_COLOURS_MAP_ROTATION      41
#define PREFERENCES_FONT_OWN_COLOUR_FLAG          42 // values -1: unset
                                                     //         0: no
                                                     //         1: yes
// BANDICOOT: "Alt. Conf. Colour Scheme" (Preferences > Bond Colours), both in degrees
#define PREFERENCES_ALTLOC_CONF_A_COLOUR_OFFSET   43
#define PREFERENCES_ALTLOC_COLOUR_DIFFERENCE      44
// BANDICOOT: "Default Bond Display Scheme" (Preferences > Bond Colours) -- the
// representation every newly-read molecule comes up in. Value is a
// bonds_box_type (the coot:: enum in molecule-class-info.h), not a menu index.
#define PREFERENCES_DEFAULT_BOND_DISPLAY_SCHEME   45
// BANDICOOT: "Scale Bond Width to Occupancy" (Preferences > Bond Parameters)
#define PREFERENCES_SCALE_BOND_WIDTH_TO_OCCUPANCY 46
// BANDICOOT: view settings Coot kept only for the session (Preferences > Others)
#define PREFERENCES_CLIPPING                      47
#define PREFERENCES_CROSSHAIRS                    48
#define PREFERENCES_LABEL_ON_RECENTRE             49
// BANDICOOT: "Symmetry Labels" colour (Preferences > Colours > Other)
#define PREFERENCES_SYMM_LABEL_COLOUR             50
// BANDICOOT: "Load Saved State" (Preferences > General > Dialogs): whether the
// auto-saved state is loaded at startup. 0 never, 1 ask, 2 auto -- the values
// of run_state_file_status.
#define PREFERENCES_LOAD_SAVED_STATE              51
// BANDICOOT: "Clear All Labels on Double-Click" (Preferences > Others > Atom Labels)
#define PREFERENCES_CLEAR_LABELS_DOUBLE_CLICK     52
// BANDICOOT: "Scale Bond Widths on Zoom", "Scale Atom Balls on Zoom" and
// "Ball-Stick Ratio" (Preferences > Bonds > Bond Parameters)
#define PREFERENCES_SCALE_BOND_WIDTH_ON_ZOOM      53
#define PREFERENCES_SCALE_ATOM_BALLS_ON_ZOOM      54
#define PREFERENCES_BALL_STICK_RATIO              55
// BANDICOOT: "Nomenclature Errors" (Preferences > Others > User Interface): how
// nomenclature errors are handled when coordinates are read. Value is a
// coot::nomenclature_error_handle_type.
#define PREFERENCES_NOMENCLATURE_ERRORS           56
// BANDICOOT: "Ball-and-Stick Representation", "Scale Waters" and "Water Ball
// Diameter" (Preferences > Bonds > Bond Parameters)
#define PREFERENCES_BALL_AND_STICK                57
#define PREFERENCES_SCALE_WATERS                  58
#define PREFERENCES_WATER_BALL_RATIO              59
// BANDICOOT: "File Dialogs Path" (Preferences > General > Dialogs): 1 when file
// dialogs always open in the folder Bandicoot was started from
#define PREFERENCES_FILE_DIALOGS_LAUNCH_FOLDER     60
// BANDICOOT: "Apply Hydrogen State Globally" and "Set State To" (Preferences >
// Bonds > Hydrogens): whether newly read models follow the Toggle Hydrogens
// state, and the state each session starts with
#define PREFERENCES_HYDROGENS_GLOBAL              61
#define PREFERENCES_HYDROGENS_GLOBAL_STATE        62
// BANDICOOT: "Heterogeneity Errors" (Preferences > Others > User Interface):
// what happens when a model's heterogeneity hierarchy cannot be used. 0 ask,
// 1 load without it.
#define PREFERENCES_HETEROGENEITY_ERRORS          63

#define MODEL_TOOLBAR                              0
#define MAIN_TOOLBAR                               1

