#include "AGBLockerStartup.hpp"

#include "AGBLockerTrialDialog.hpp"
#include "GUI_App.hpp"
#include "MsgDialog.hpp"

#include "AGBLockerTrial.hpp"
#include "libslic3r/Time.hpp"

namespace Slic3r {
namespace GUI {

namespace {

bool has_active_activation()
{
    AGBLocker::TrialState state;
    if (!AGBLocker::load_state(*wxGetApp().app_config, state))
        return false;

    const AGBLocker::MachineFingerprint fingerprint = AGBLocker::build_machine_fingerprint();
    const AGBLocker::ValidationResult validation = AGBLocker::validate_state(state, fingerprint, Utils::get_current_time_utc());
    if (validation.status != AGBLocker::TrialStatus::Active)
        return false;

    AGBLocker::touch_state(state, Utils::get_current_time_utc());
    if (AGBLocker::save_state(*wxGetApp().app_config, state))
        wxGetApp().app_config->save();
    return true;
}

bool has_expired_activation()
{
    AGBLocker::TrialState state;
    if (!AGBLocker::load_state(*wxGetApp().app_config, state))
        return false;

    const AGBLocker::MachineFingerprint fingerprint = AGBLocker::build_machine_fingerprint();
    return AGBLocker::validate_state(state, fingerprint, Utils::get_current_time_utc()).status == AGBLocker::TrialStatus::Expired;
}

} // namespace

bool enforce_agb_locker_startup_activation(wxWindow* parent)
{
    if (has_active_activation())
        return true;

    if (has_expired_activation()) {
        MessageDialog dlg(parent,
            _L("Your activation period has expired. You need to re-activate this application to continue."),
            _L("Activation expired"),
            wxOK | wxICON_WARNING);
        dlg.ShowModal();
    }

    while (true) {
        AGBLockerTrialDialog dlg(parent, true);
        const int result = dlg.ShowModal();
        if (result == wxID_OK && dlg.has_active_trial())
            return true;
        if (result == wxID_CANCEL)
            return false;
    }
}

void show_agb_locker_activation_dialog(wxWindow* parent)
{
    AGBLockerTrialDialog dlg(parent, false);
    dlg.ShowModal();
}

} // namespace GUI
} // namespace Slic3r
