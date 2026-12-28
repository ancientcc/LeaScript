#ifndef GUI_DIALOGS_USERMGRL_HPP
#define GUI_DIALOGS_USERMGRL_HPP

#include "gui/dialogs/statusbar.hpp"

#include "gui/dialogs/helper_usermgr.hpp"


void write_curr_user_pb(pb2::tcurr_user& pb, bool user_last_write_time);
void sync_users_and_curr_pb(pb2::tusers& users_pb, pb2::tcurr_user& curr_user_pb);

namespace gui2 {

class tbutton;
class tlistbox;
class ttoggle_panel;
class treport;
class ttoggle_button;
class ttext_box;

class tusermgrl: public tdialog, public tstatusbar, public thelper_usermgr
{
public:
	tusermgrl(net::trdpd_manager& rdpd_mgr, tpble2& pble, tprivacy& privacy, std::map<aplt::taplt_key, aplt::tapplet>& applets,
		pb2::tusers& users_pb, pb2::tcurr_user& curr_user_pb, net::tcwuser& cwuser);

private:
	/** Inherited from tdialog. */
	void pre_show() override;

	/** Inherited from tdialog. */
	void post_show() override;

	/** Inherited from tdialog, implemented by REGISTER_DIALOG. */
	virtual const std::string& window_id() const;

	void app_first_drawn() override;
	void app_resize_screen() override;

	void click_back(tbutton& widget);

	// void pre_basic_fields(tgrid& grid);
	// void did_fid_text_changed(ttext_box& widget, const tfield3& field3);
	// void set_did_text_changed(ttext_box& widget, const tfield3& field3);

	// void did_role_report_changed(treport& report, ttoggle_button& row);
	// void click_insert_user(tbutton& widget);
	// void did_candidate_workout_list_row_changed(tlistbox& list, ttoggle_panel& row);
	// void longpress_widget(bool& halt, const tpoint& coordinate, ttoggle_panel& row);
	bool did_drag_mouse_motion(const int x, const int y, gui2::twindow& window, int row_at);
	void did_drag_mouse_leave(const int x, const int y, bool up_result, int row_at);

	void update_title_label();
	// bool user_dirty() const;
	// void refresh_toolbar_ui();
	// bool handle_pre_save();
	// void click_save();

	void update_to_detail();
	void click_field_type(int type, int fid, tbutton& widget);

	void update_person_row(tlistbox& list, ttoggle_panel& row);
	void switch_curr_user_if_necessary(pb2::tuser& users_user);

	void app_handle_save();
	void app_did_role_report_changed(treport& report) override;
	bool app_did_person_list_row_pre_change(int row_at, int pb_user_at) override;
	void app_did_person_list_row_changed(int row_at, int pb_user_at) override;
	void app_did_user_inserted(truser& new_user) override;
	void app_did_user_deleted(tlistbox& list, int prev_sel_at) override;
	void app_pre_upload_user() override;
	void app_pre_basic_fields(tgrid& grid) override;

	void app_timer_handler(uint32_t now) override;
	void app_OnMessage(rtc::Message* msg) override;

private:
	pb2::tcurr_user& curr_user_pb_;
	// std::map<aplt::taplt_key, aplt::tapplet>& applets_;
	// pb2::tusers& users_pb_;
	// const std::string required_msgstr_;
	// const std::string optional_msgstr_;

	tbutton* save_widget_;
	// treport* role_report_;
	// tbutton* insert_user_widget_;
	// tlistbox* candidate_workout_list_;
	tlabel* title_widget_;

	// int curr_role_;
	// truser user_;
	// truser tmp_user_;
};

} // namespace gui2

#endif

