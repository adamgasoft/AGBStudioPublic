#ifndef slic3r_GUI_AGBLockerTrialDialog_hpp_
#define slic3r_GUI_AGBLockerTrialDialog_hpp_

#include "GUI_Utils.hpp"

#include <wx/dialog.h>

class wxStaticText;
class wxTextCtrl;
class wxCommandEvent;

namespace Slic3r {
namespace AGBLocker {
struct ActivationResponse;
}
}

namespace Slic3r {
namespace GUI {

class AGBLockerTrialDialog : public DPIDialog
{
public:
    explicit AGBLockerTrialDialog(wxWindow* parent, bool close_on_success = false);

    bool has_active_trial() const { return m_has_active_trial; }
    wxString active_until() const { return m_active_until; }

    void on_dpi_changed(const wxRect& suggested_rect) override;

private:
    void refresh_state();
    void on_activate(wxCommandEvent& event);
    std::string activation_url() const;
    std::string build_error_message(const Slic3r::AGBLocker::ActivationResponse& response) const;

    bool          m_close_on_success{ false };
    bool          m_has_active_trial{ false };
    wxStaticText* m_instruction_label{ nullptr };
    wxStaticText* m_machine_label{ nullptr };
    wxStaticText* m_status_label{ nullptr };
    wxTextCtrl*   m_email_input{ nullptr };
    wxTextCtrl*   m_key_input{ nullptr };
    wxString      m_active_until;
};

} // namespace GUI
} // namespace Slic3r

#endif
