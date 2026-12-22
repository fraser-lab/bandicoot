// src/wxUI/main/alt-conf-dialog.hh
//
// Draw > Toggle Alt. Conf.: shows one of a model's alternate conformations at
// a time, or all of them, with or without the atoms that have none. The chosen
// model is shown in Colour by Alt. Conf. and the others hidden; leaving a model
// or closing the dialog shows all its atoms in the colouring it had before.

#ifndef BANDICOOT_WXUI_ALT_CONF_DIALOG_HH
#define BANDICOOT_WXUI_ALT_CONF_DIALOG_HH

class wxWindow;

namespace wxui {

// Opens the dialog, or raises it if it is open. Refused, with a message, while
// the Heterogeneity Hierarchy window is open: both choose which atoms are shown.
void show_alt_conf_dialog(wxWindow *parent);
bool alt_conf_dialog_is_open();

} // namespace wxui

#endif // BANDICOOT_WXUI_ALT_CONF_DIALOG_HH
