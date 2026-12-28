#ifndef GUI_DIALOGS_HELPER_USERMGR_HPP
#define GUI_DIALOGS_HELPER_USERMGR_HPP

#include "gui/dialogs/dialog.hpp"
#include "aplt2.hpp"

#include "ruser.hpp"
#include "users.pb.h"

#include "gui/widgets/chip_group.hpp"

namespace net {
struct tcwuser;
}

namespace gui2 {

class tbutton;
class tlistbox;
class ttoggle_panel;
class treport;
class ttoggle_button;
class ttext_box;
class tgrid;
class tlabel;
class tstack;

class thelper_usermgr
{
public:
	// enum {TOP_LIST_LAYER, TOP_DETAIL_LAYER};
	thelper_usermgr(bool landscape, std::map<aplt::taplt_key, aplt::tapplet>& applets, rtc::MessageHandler& phandler, 
		pb2::tusers& users_pb, net::tcwuser& cwuser);

	virtual ~thelper_usermgr() {}

protected:
	void pre_show(twindow& window);

	void post_show2();

	void pre_list(tgrid& grid);
	void pre_detail(tgrid& grid);

	void write_users_pb2(int pb_at);
	void do_sync_edit_savers();

	struct tfield3 {
		std::string key;
		int type;
		int fid;
		bool required;
		int max_chars;
		bool has_label_widget;
	};
	void did_fid_text_changed(ttext_box& widget, const tfield3& field3);
	void set_did_text_changed(ttext_box& widget, const tfield3& field3);

	bool did_role_report_pre_change(treport& report, ttoggle_button& from, ttoggle_button& to);
	void did_role_report_changed(treport& report, ttoggle_button& row);
	// void enter_top_list_layer();
	// void enter_top_detail_layer(bool add);
	void click_insert_user(tbutton& widget);
	void click_upload_user(tbutton& widget);
	void click_erase_user(tbutton& widget);
	std::string get_person_time_desc(const truser& user, int role) const;
	std::string get_person_desc(const truser& user, int role) const;
	void reload_person_list();
	bool can_continue_if_user_dirty(const std::string& action) const;
	bool did_person_list_row_pre_change(tlistbox& list, ttoggle_panel& row);
	void did_person_list_row_changed(tlistbox& list, ttoggle_panel& row);
	bool did_person_check_pre_changed(ttoggle_button& widget, int row_at);
	void did_person_check_changed(ttoggle_button& widget, int row_at);
	void did_check_changed();
	void handle_longpress_user(int row_at);
	// void did_gender_report_changed(treport& report, ttoggle_button& row); 

	enum {cgid_training_goals = user_cgid_training_goals, cgid_count};
	void cgfield_pre(int cgid, const std::string& val_widget_id, const std::string& cg_widget_id, tpanel& panel);
	void cgfield_reload(int cgid);
	// void cgfield_did_label_clicked(pb2::twkocoach& wkocoach, tchip_group& widget, const std::string& chip_label, int cgid);
	bool verify_new_chip_label(const std::string& label, const std::map<std::string, int>& chip_label_map, int cgid) const;
	void cgfield_did_chip_clicked(tchip_group& widget, const tchip_group::tchip& chip, int chip_at, int cgid);
	void cgfield_did_chip_sel_changed(tchip_group& widget, const tchip_group::tchip& chip, int chip_at, int cgid);
	bool cgfield_did_chip_will_erase(tchip_group& widget, const tchip_group::tchip& chip, int chip_at, int cgid);
	void cgfield_handle_fold(int cgid, bool fold, bool validate_toggle_panel = true);
	void cgfield_click_cg_fold(tbutton& widget, int cgid);
	void cgfield_did_toggle_panel_state_changed(ttoggle_panel& widget, tcgfield& field);
	// std::string cgfield_join_repeated(const truser& user, int cgid) const;

	void saver_set_changed(int saver)
	{
		VALIDATE(saver >= 0 && saver < saver_count, null_str);
		savers_[saver].last_changed_ticks = SDL_GetTicks();
	}

	void longpress_widget(bool& halt, const tpoint& coordinate, ttoggle_panel& row);
	bool did_drag_mouse_motion(const int x, const int y, gui2::twindow& window, int row_at);
	void did_drag_mouse_leave(const int x, const int y, bool up_result, int row_at);

	void update_insert_person_label();
	bool user_dirty() const;
	void refresh_toolbar_ui();
	void upload_user(int64_t receiver_cwa_uid);
	bool save_or_back_can_continue(bool save);
	void click_save();

	void app_timer_handler2(uint32_t now);

	enum {MSG_LONGPRESS_USER = tdialog::POST_MSG_MIN_APP};
	struct tmsg_data_longpress_user: public rtc::MessageData {
		tmsg_data_longpress_user(int row_at)
			: row_at(row_at)
		{
			VALIDATE(row_at >= 0, null_str);
		}

		~tmsg_data_longpress_user() {}

		int row_at;
	};
	void app_OnMessage2(rtc::Message* msg);

private:
	virtual void app_did_role_report_changed(treport& report) {}
	virtual bool app_did_person_list_row_pre_change(int row_at, int pb_user_at) { return true; }
	virtual void app_did_person_list_row_changed(int row_at, int pb_user_at) = 0;
	virtual void app_did_user_inserted(truser& user) = 0;
	virtual void app_pre_basic_fields(tgrid& grid) = 0;
	virtual void app_handle_save() = 0;
	virtual void app_did_user_deleted(tlistbox& list, int prev_sel_at) {}
	virtual void app_pre_upload_user() {}


protected:
	const bool landscape_;
	std::map<aplt::taplt_key, aplt::tapplet>& applets_;
	rtc::MessageHandler& phandler_;
	pb2::tusers& users_pb_;
	net::tcwuser& cwuser_;
	const bool warning_row_change_;
	const std::string required_msgstr_;
	const std::string optional_msgstr_;

	// int curr_top_layer_;

	// tstack* top_stack_;
	// top list layer
	// tbutton* list_back_widget_;
	tbutton* insert_person_widget_;
	treport* role_report_;
	tlistbox* person_list_;
	tgrid* selecged_grid_;
	tlabel* selected_label_;
	tbutton* upload_user_widget_;

	// top detail layer
	// tlabel* detail_title_widget_;
	tbutton* save_widget_;
	// treport* gender_report_;
	// tgrid* age3_grid_;

	int curr_role_;
	truser user_;
	truser tmp_user_;

	std::map<int, tcgfield> cgfields_;

	uint32_t last_write_curr_pb_ticks_;

	struct tsaver_C
	{
		uint32_t last_changed_ticks;
	};

	enum {saver_tags_chip, saver_count};
	tsaver_C savers_[saver_count];

	struct tperson_key
	{
		tperson_key(int pb_at)
			: pb_at(pb_at)
			, checked(false)
		{}

		const int pb_at;
		bool checked;
	};

	std::vector<tperson_key> person_keys_;

	struct tdisable_warning_row_change_lock
	{
		tdisable_warning_row_change_lock(thelper_usermgr& usermgr)
			: usermgr_(usermgr)
		{
			VALIDATE(!usermgr.disable_warning_row_change_, null_str);
			usermgr.disable_warning_row_change_ = true;
		}

		~tdisable_warning_row_change_lock()
		{
			VALIDATE(usermgr_.disable_warning_row_change_, null_str);
			usermgr_.disable_warning_row_change_ = false;
		}

	private:
		thelper_usermgr& usermgr_;
	};

	bool disable_warning_row_change_;

private:
	twindow* window_priv_;
};

} // namespace gui2

#endif

