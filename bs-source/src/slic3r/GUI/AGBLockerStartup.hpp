#ifndef slic3r_GUI_AGBLockerStartup_hpp_
#define slic3r_GUI_AGBLockerStartup_hpp_

class wxWindow;

namespace Slic3r {
namespace GUI {

bool enforce_agb_locker_startup_activation(wxWindow* parent);
void show_agb_locker_activation_dialog(wxWindow* parent);

} // namespace GUI
} // namespace Slic3r

#endif
