#include "AGBLockerTrialDialog.hpp"

#include "GUI_App.hpp"
#include "MsgDialog.hpp"

#include "AGBLockerActivationClient.hpp"

#include "AGBLockerTrial.hpp"
#include "libslic3r/Time.hpp"

#include <boost/algorithm/string/predicate.hpp>

#include <wx/button.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>
#include <wx/utils.h>

namespace Slic3r {
namespace GUI {

namespace {

constexpr const char* k_default_activation_url = "https://t.committeesoft.com/api/trial/activate";

bool is_valid_activation_url(const std::string& value)
{
    return boost::starts_with(value, "http://") || boost::starts_with(value, "https://");
}

wxString format_trial_status(
    const AGBLocker::TrialState& state,
    const AGBLocker::ValidationResult& validation,
    bool has_state)
{
    switch (validation.status) {
    case AGBLocker::TrialStatus::Active:
        if (state.expires_at.empty())
            return wxString::Format(_L("Activation active on machine %s with no expiration."), wxString::FromUTF8(state.machine_tag));
        return wxString::Format(
            _L("Activation active on machine %s until %s."),
            wxString::FromUTF8(state.machine_tag),
            wxString::FromUTF8(state.expires_at));
    case AGBLocker::TrialStatus::Expired:
        return _L("Your activation period has expired. You need to re-activate this application to continue.");
    case AGBLocker::TrialStatus::MachineMismatch:
        return _L("This activation is bound to a single machine. To move to another machine, request a new key.");
    case AGBLocker::TrialStatus::ClockRollback:
        return _L("The local clock appears to have moved backwards too far since the last validation.");
    case AGBLocker::TrialStatus::Invalid:
        return has_state
            ? _L("The stored activation state is unreadable. Re-enter your activation key to repair it.")
            : _L("No activation is stored on this machine yet.");
    case AGBLocker::TrialStatus::Missing:
    default:
        return _L("No activation is stored on this machine yet.");
    }
}

}

AGBLockerTrialDialog::AGBLockerTrialDialog(wxWindow* parent, bool close_on_success)
    : DPIDialog(parent, wxID_ANY, _L("Trial Activation"), wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER)
    , m_close_on_success(close_on_success)
{
    SetMinSize(wxSize(FromDIP(520), FromDIP(320)));

    m_instruction_label = new wxStaticText(
        this,
        wxID_ANY,
        _L("Enter the email address and product key you were sent to activate AGBStudio on this machine."));
    m_instruction_label->Wrap(FromDIP(460));

    m_machine_label = new wxStaticText(this, wxID_ANY, wxEmptyString);
    m_status_label = new wxStaticText(this, wxID_ANY, wxEmptyString);
    m_status_label->Wrap(FromDIP(460));

    auto email_label = new wxStaticText(this, wxID_ANY, _L("Email address"));
    m_email_input = new wxTextCtrl(this, wxID_ANY, wxEmptyString);
    auto key_label = new wxStaticText(this, wxID_ANY, _L("Product key"));
    m_key_input = new wxTextCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxTE_PROCESS_ENTER);
    auto activate_button = new wxButton(this, wxID_OK, _L("Activate"));
    auto close_button = new wxButton(this, wxID_CANCEL, _L("Close"));

    m_key_input->Bind(wxEVT_TEXT_ENTER, &AGBLockerTrialDialog::on_activate, this);
    activate_button->Bind(wxEVT_BUTTON, &AGBLockerTrialDialog::on_activate, this);
    close_button->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { EndModal(wxID_CANCEL); });

    auto top_sizer = new wxBoxSizer(wxVERTICAL);
    top_sizer->Add(m_instruction_label, 0, wxEXPAND | wxALL, FromDIP(12));
    top_sizer->Add(m_machine_label, 0, wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(12));
    top_sizer->Add(m_status_label, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(12));
    top_sizer->Add(email_label, 0, wxLEFT | wxRIGHT, FromDIP(12));
    top_sizer->Add(m_email_input, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, FromDIP(12));
    top_sizer->Add(key_label, 0, wxLEFT | wxRIGHT, FromDIP(12));
    top_sizer->Add(m_key_input, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, FromDIP(12));

    auto button_sizer = new wxBoxSizer(wxHORIZONTAL);
    button_sizer->AddStretchSpacer(1);
    button_sizer->Add(activate_button, 0, wxRIGHT, FromDIP(8));
    button_sizer->Add(close_button, 0);
    top_sizer->Add(button_sizer, 0, wxEXPAND | wxALL, FromDIP(12));

    SetSizerAndFit(top_sizer);
    CentreOnParent();

    refresh_state();
    wxGetApp().UpdateDlgDarkUI(this);
}

void AGBLockerTrialDialog::refresh_state()
{
    const AGBLocker::MachineFingerprint fingerprint = AGBLocker::build_machine_fingerprint();
    m_machine_label->SetLabel(wxString::Format(_L("This machine tag: %s"), wxString::FromUTF8(fingerprint.tag)));

    AGBLocker::TrialState state;
    AGBLocker::TrialDraft draft;
    const bool has_state_blob = wxGetApp().app_config->has("trial", "state_blob");
    AGBLocker::ValidationResult validation;

    if (has_state_blob && AGBLocker::load_state(*wxGetApp().app_config, state)) {
        validation = AGBLocker::validate_state(state, fingerprint, Utils::get_current_time_utc());
        if (validation.status == AGBLocker::TrialStatus::Active) {
            AGBLocker::touch_state(state, Utils::get_current_time_utc());
            if (AGBLocker::save_state(*wxGetApp().app_config, state))
                wxGetApp().app_config->save();
            m_has_active_trial = true;
            m_active_until = state.expires_at.empty() ? _L("No expiration") : wxString::FromUTF8(state.expires_at);
        } else {
            m_has_active_trial = false;
        }
    } else {
        validation.status = has_state_blob ? AGBLocker::TrialStatus::Invalid : AGBLocker::TrialStatus::Missing;
        m_has_active_trial = false;
    }

    AGBLocker::load_draft(*wxGetApp().app_config, draft);
    if (m_email_input != nullptr && ! state.email_address.empty())
        m_email_input->ChangeValue(wxString::FromUTF8(state.email_address));
    else if (m_email_input != nullptr && !draft.email_address.empty())
        m_email_input->ChangeValue(wxString::FromUTF8(draft.email_address));
    if (m_key_input != nullptr && !draft.key_text.empty())
        m_key_input->ChangeValue(wxString::FromUTF8(draft.key_text));

    m_status_label->SetLabel(format_trial_status(state, validation, has_state_blob));
    m_status_label->Wrap(FromDIP(460));
    m_email_input->Enable(true);
    m_key_input->Enable(true);
    Layout();
}

std::string AGBLockerTrialDialog::activation_url() const
{
    const std::string configured = wxGetApp().app_config->get("trial", "activation_url");
    return is_valid_activation_url(configured) ? configured : std::string(k_default_activation_url);
}

std::string AGBLockerTrialDialog::build_error_message(const Slic3r::AGBLocker::ActivationResponse& response) const
{
    std::string message = response.errorMessage.empty()
        ? std::string("The activation request failed.")
        : response.errorMessage;

    if (! response.machineTag.empty() && response.errorCode == "BOUND_TO_OTHER_MACHINE")
        message += "\nMachine tag: " + response.machineTag;
    if (response.errorCode == "BOUND_TO_OTHER_MACHINE")
        message += "\nThis activation is bound to a single machine. To move to another machine, request a new key.";
    if (! response.expiresAt.empty() && response.errorCode == "EXPIRED")
        message += "\nExpired at: " + response.expiresAt;
    if (response.errorCode == "EXPIRED")
        message += "\nRequest a new activation key, then enter the same email address and product key again.";

    return message;
}

void AGBLockerTrialDialog::on_activate(wxCommandEvent&)
{
    const std::string email_address = AGBLocker::normalize_email(std::string(m_email_input->GetValue().ToUTF8().data()));
    const std::string key_text = AGBLocker::normalize_key(std::string(m_key_input->GetValue().ToUTF8().data()));
    AGBLocker::save_draft(*wxGetApp().app_config, { email_address, key_text });
    wxGetApp().app_config->save();

    if (email_address.empty() || email_address.find('@') == std::string::npos || email_address.front() == '@' || email_address.back() == '@') {
        MessageDialog dlg(this, _L("Enter the same email address the product key was issued to before activating."), _L("Invalid email address"), wxOK | wxICON_WARNING);
        dlg.ShowModal();
        return;
    }

    if (! AGBLocker::is_key_valid(key_text)) {
        MessageDialog dlg(this, _L("Enter a valid 5x5 product key before activating."), _L("Invalid product key"), wxOK | wxICON_WARNING);
        dlg.ShowModal();
        return;
    }

    const AGBLocker::MachineFingerprint fingerprint = AGBLocker::build_machine_fingerprint();
    if (fingerprint.hash.empty() || fingerprint.tag.empty()) {
        MessageDialog dlg(this, _L("Unable to compute a stable machine fingerprint on this machine."), _L("Activation failed"), wxOK | wxICON_WARNING);
        dlg.ShowModal();
        return;
    }

    wxBusyCursor busy_cursor;
    const AGBLocker::ActivationResponse response = AGBLocker::activate_trial(activation_url(), {
        email_address,
        key_text,
        fingerprint.hash,
        fingerprint.tag,
        SLIC3R_VERSION,
    });

    if (! response.success) {
        MessageDialog dlg(
            this,
            wxString::FromUTF8(build_error_message(response)),
            _L("Activation failed"),
            wxOK | wxICON_WARNING);
        dlg.ShowModal();
        return;
    }

    AGBLocker::TrialState state;
    state.key_id = response.keyId;
    state.email_address = response.emailAddress.empty() ? email_address : AGBLocker::normalize_email(response.emailAddress);
    state.key_text = key_text;
    state.install_code = response.installCode;
    state.machine_fingerprint = fingerprint.hash;
    state.machine_tag = response.machineTag.empty() ? fingerprint.tag : response.machineTag;
    state.activated_at = response.activatedAt;
    state.expires_at = response.expiresAt;
    AGBLocker::touch_state(state, Utils::get_current_time_utc());

    if (! AGBLocker::save_state(*wxGetApp().app_config, state)) {
        MessageDialog dlg(this, _L("The trial was activated, but the local activation state could not be stored."), _L("Activation failed"), wxOK | wxICON_WARNING);
        dlg.ShowModal();
        return;
    }

    wxGetApp().app_config->save();
    AGBLocker::clear_draft(*wxGetApp().app_config);
    wxGetApp().app_config->save();
    const wxString success_message = wxString::Format(
        _L("Activation successful. Activation end date: %s"),
        state.expires_at.empty() ? _L("No expiration") : wxString::FromUTF8(state.expires_at));

    refresh_state();

    if (m_close_on_success) {
        wxTheApp->CallAfter([success_message]() {
            MessageDialog success_dlg(
                nullptr,
                success_message,
                _L("Activation successful"),
                wxOK | wxICON_INFORMATION);
            success_dlg.ShowModal();
        });
        EndModal(wxID_OK);
        return;
    }

    MessageDialog success_dlg(
        this,
        success_message,
        _L("Activation successful"),
        wxOK | wxICON_INFORMATION);
    success_dlg.ShowModal();
}

void AGBLockerTrialDialog::on_dpi_changed(const wxRect&)
{
    wxGetApp().UpdateDlgDarkUI(this);
    Refresh();
}

}
}
