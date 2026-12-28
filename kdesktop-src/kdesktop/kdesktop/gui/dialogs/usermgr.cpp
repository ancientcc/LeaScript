#define GETTEXT_DOMAIN "kdesktop-lib"

#include "gui/dialogs/usermgr.hpp"

#include "gui/widgets/label.hpp"
#include "gui/widgets/button.hpp"
#include "gui/widgets/toggle_button.hpp"
#include "gui/widgets/listbox.hpp"
#include "gui/widgets/report.hpp"
#include "gui/widgets/stack.hpp"
#include "gui/widgets/window.hpp"
#include "gui/dialogs/message.hpp"
#include "gui/dialogs/messagefs.hpp"
#include "gui/dialogs/menu.hpp"
#include "gui/dialogs/edit_box.hpp"
#include "gettext.hpp"
#include "aplt.hpp"
#include "wkoscript.hpp"
#include "font.hpp"
#include "game_config.hpp"
#include "base_instance.hpp"

using namespace std::placeholders;


namespace gui2 {

REGISTER_DIALOG(kdesktop, usermgr)

tusermgr::tusermgr(std::map<aplt::taplt_key, aplt::tapplet>& applets,
	const aplt::tapplet& working_aplt, pb2::tusers& users_pb, net::tcwuser& cwuser)
	: thelper_usermgr(false, applets, *this, users_pb, cwuser)
	, curr_top_layer_(nposm)
	, top_stack_(nullptr)
	, list_back_widget_(nullptr)
	, detail_title_widget_(nullptr)
	, gender_report_(nullptr)
{
	set_timer_interval(500);

	memset(savers_, 0, sizeof(savers_));

	std::string str = truser::get_field_str(truser::typeid_wkostudent, truser::fid_training_goals);
}

void tusermgr::pre_show()
{
	window_->set_label("misc/bg_ffffff.png");

	thelper_usermgr::pre_show(*window_);

	tlabel* label = find_widget<tlabel>(window_, "status", false, true);
	label->set_label(_("kdesktop's usermgr remark"));

	tstack* stack = find_widget<tstack>(window_, "top_stack", false, true);

	pre_top_list(*stack->layer(TOP_LIST_LAYER));
	pre_top_detail(*stack->layer(TOP_DETAIL_LAYER));
	top_stack_ = stack;

	// refresh_toolbar_ui();

	top_stack_->set_radio_layer(TOP_LIST_LAYER);
	curr_top_layer_ = TOP_LIST_LAYER;
}

void tusermgr::post_show()
{
	thelper_usermgr::post_show2();
	// do_sync_edit_savers();
}

void tusermgr::app_first_drawn()
{
	// SDL_Rect list_rect = day_workout_list_->get_rect();
	/*
		* width >= n * unit_w + (n - 1) * gap_w;
		* width >= n * unit_w + n * gap_w - gap_w;
		* width >= n * (unit_w + gap_w) - gap_w;
		* n < width + gap_w / (unit_w + gap_w);
	*/
}

void tusermgr::app_resize_screen()
{
}

void tusermgr::pre_top_list(tgrid& grid)
{
	tbutton* button = find_widget<tbutton>(&grid, "cancel", false, true);
	button->set_icon("misc/back.png");
	button->set_label(_("home^apps_layer"));

	tlabel* label = find_widget<tlabel>(&grid, "title", false, true);
	label->set_label(aplt::all_fake_applets.find(aplt::builtinid_usermgr)->second.name);

	pre_list(grid);
}

void tusermgr::pre_top_detail(tgrid& grid)
{
	tbutton* button = find_widget<tbutton>(&grid, "back", false, true);
	connect_signal_mouse_left_click(
			*button
		, std::bind(
		&tusermgr::click_detail_back
		, this, std::ref(*button)));
	button->set_icon("misc/back.png");
	button->set_label(aplt::all_fake_applets.find(aplt::builtinid_usermgr)->second.name);

	tlabel* label = find_widget<tlabel>(&grid, "title", false, true);
	detail_title_widget_ = label;

	pre_detail(grid);
}

void tusermgr::app_pre_basic_fields(tgrid& grid)
{
	std::vector<tfield3> field3s = {
		{"nickname", truser::typeid_basic, truser::fid_nickname, true, nposm, true},
		{"gender", truser::typeid_basic, truser::fid_gender, false, nposm, true},
		{"age", truser::typeid_basic, truser::fid_age, false, nposm, true},
		{"height", truser::typeid_basic, truser::fid_height_cm, false, nposm, true},
		{"weight", truser::typeid_basic, truser::fid_weight_kg, false, nposm, true},
		{"training_goals", truser::typeid_wkostudent, truser::fid_training_goals, false, nposm, false},
	};

	tlabel* label_widget = nullptr;
	char buf[64];
	int NUM = field3s.size();
	for (int at = 0; at < NUM; at ++) {
		const tfield3& field3 = field3s[at];
		if (field3.has_label_widget) {
			SDL_snprintf(buf, sizeof(buf), "%s_label", field3.key.c_str());
			label_widget = find_widget<tlabel>(&grid, buf, false, true);
			label_widget->set_label(truser::get_field_str(field3.type, field3.fid));
		}

		SDL_snprintf(buf, sizeof(buf), "%s_val", field3.key.c_str());
		if (field3.fid == truser::fid_gender) {
			treport* report = find_widget<treport>(&grid, "gender_report", false, true);
			int genders[] = {SDL_GenderMale, SDL_GenderFemale};
			int NUM = sizeof(genders) / sizeof(genders[0]);
			for (int at = 0; at < NUM; at ++) {
				int gender = genders[at];
				report->insert_item(null_str, genders_msgstr.find(gender)->second.name).set_cookie(gender);
			}
			report->set_did_item_changed(std::bind(&tusermgr::did_gender_report_changed, this, _1, _2));
			gender_report_ = report;

		} else if (field3.type == truser::typeid_wkostudent && field3.fid == truser::fid_training_goals) {
			tpanel* cg_panel = find_widget<tpanel>(&grid, "cg_training_goals_panel", false, true);
			// cg_panel->set_border("bg_12_ffffff_4caf50");
			cgfield_pre(cgid_training_goals, "_cg_value", "_cg_track", *cg_panel);
			// must call, make toggle_panel's value same as 'field.is_folded'.
			// cgfield_handle_fold(cgid_training_goals, true, false);

			tcgfield& field = cgfields_.find(cgid_training_goals)->second;
			// cgfield_click_cg_fold(*field.fold_widget, cgid_training_goals);
			field.toggle_panel_widget->set_value(true);

		} else {
			ttext_box* text_box = find_widget<ttext_box>(&grid, buf, false, true);
			text_box->set_placeholder(field3.required? required_msgstr_: optional_msgstr_);
			set_did_text_changed(*text_box, field3);
		}
	}

	age3_grid_ = find_widget<tgrid>(&grid, "age3_grid", false, true);
}
/*
void tusermgr::did_fid_text_changed(ttext_box& widget, const tfield3& field3)
{
	const std::string& label = widget.label();

	truser& user = tmp_user_;
	if (field3.type == truser::typeid_basic) {
		if (field3.fid == truser::fid_nickname) {
			user.nickname = label;
		} else if (field3.fid == truser::fid_age) {
			if (!label.empty()) {
				user.age = utils::to_int(label);
			} else {
				user.age = nposm;
			}

		} else if (field3.fid == truser::fid_height_cm) {
			if (!label.empty()) {
				user.height_cm = utils::to_int(label);
			} else {
				user.height_cm = nposm;
			}

		} else if (field3.fid == truser::fid_weight_kg) {
			if (!label.empty()) {
				user.weight_kg = utils::to_int(label);
			} else {
				user.weight_kg = nposm;
			}
		}
	}

	refresh_toolbar_ui();
}

void tusermgr::set_did_text_changed(ttext_box& widget, const tfield3& field3)
{
	widget.set_placeholder(field3.required? required_msgstr_: optional_msgstr_);
	widget.set_maximum_chars(field3.max_chars != nposm? field3.max_chars: 32);
	widget.set_did_text_changed(std::bind(&tusermgr::did_fid_text_changed, this, _1, field3));
}
*/

void tusermgr::enter_top_list_layer()
{
	VALIDATE(curr_top_layer_ == TOP_DETAIL_LAYER, null_str); 
	VALIDATE(is_valid_uid(user_.uid), null_str);

	top_stack_->set_radio_layer(TOP_LIST_LAYER);
	curr_top_layer_ = TOP_LIST_LAYER;

	if (detail_key_.is_insert) {
		if (user_.valid()) {
			reload_person_list();
		}
	} else {
		ttoggle_panel& row = person_list_->row_panel(detail_key_.row_at);
		if (!user_.equal(detail_key_.user)) {
			reload_person_list();
		} else {
			int ii = 0;
		}
	}
	detail_key_.clear();
}

void tusermgr::enter_top_detail_layer(bool add)
{
	VALIDATE(curr_top_layer_ == TOP_LIST_LAYER, null_str); 
	VALIDATE(is_valid_uid(tmp_user_.uid), null_str);

	top_stack_->set_radio_layer(TOP_DETAIL_LAYER);
	curr_top_layer_ = TOP_DETAIL_LAYER;

	detail_title_widget_->set_label(add_or_edit_role_profile_msgstr(add, curr_role_));

	age3_grid_->set_visible(twidget::INVISIBLE);

	tpanel& training_goals_panel = *cgfields_.find(cgid_training_goals)->second.panel_widget;
	training_goals_panel.set_visible(curr_role_ == truser::role_wkostudent? twidget::VISIBLE: twidget::INVISIBLE);
	
	gender_report_->select_item(gender_report_->get_at2(tmp_user_.gender));

	char buf[128];
	tgrid& grid = *top_stack_->layer(TOP_DETAIL_LAYER);
	// tlabel* label_widget;
	std::vector<tfield3> field3s = {
		{"nickname", truser::typeid_basic, truser::fid_nickname, true, nposm, true},
		// {"gender", truser::typeid_basic, truser::fid_gender, false, nposm, true},
		{"age", truser::typeid_basic, truser::fid_age, false, nposm, true},
		{"height", truser::typeid_basic, truser::fid_height_cm, false, nposm, true},
		{"weight", truser::typeid_basic, truser::fid_weight_kg, false, nposm, false},
	};
	int NUM = field3s.size();
	for (int at = 0; at < NUM; at ++) {
		const tfield3& field3 = field3s[at];
/*
		SDL_snprintf(buf, sizeof(buf), "%s_label", field3.key.c_str());
		label_widget = find_widget<tlabel>(&grid, buf, false, true);
		label_widget->set_label(truser::get_field_str(field3.type, field3.fid));
*/
		SDL_snprintf(buf, sizeof(buf), "%s_val", field3.key.c_str());
		if (field3.fid == truser::fid_gender) {

		} else {
			ttext_box* text_box = find_widget<ttext_box>(&grid, buf, false, true);
			std::string val;
			if (field3.fid == truser::fid_nickname) {
				val = tmp_user_.nickname;

			} else if (field3.fid == truser::fid_age) {
				if (tmp_user_.age != nposm) {
					val = str_cast(tmp_user_.age);
				}

			} else if (field3.fid == truser::fid_height_cm) {
				if (tmp_user_.height_cm != nposm) {
					val = str_cast(tmp_user_.height_cm);
				}

			} else if (field3.fid == truser::fid_weight_kg) {
				if (tmp_user_.weight_kg != nposm) {
					val = str_cast(tmp_user_.weight_kg);
				}
			}
			text_box->set_label(val);
		}
		
	}
	cgfield_reload(cgid_training_goals);

	refresh_toolbar_ui();
}

void tusermgr::did_gender_report_changed(treport& report, ttoggle_button& row)
{
	tmp_user_.gender = uint64_2_int(row.cookie());

	refresh_toolbar_ui();
}

void tusermgr::click_detail_back(tbutton& widget)
{
	// save_or_back_can_continue;
	if (user_dirty()) {
		std::string msg = _("Have unsaved changes, and cannot save. Do you want to keep exiting without saving?");
		if (gui2::show_message2(null_str, msg, gui2::tmessage::yes_no_buttons) != gui2::twindow::OK) {
			return;
		}
/*
		if (!save_or_back_can_continue(false)) {
			return;
		}
*/
	}
/*
	if (!save_or_back_can_continue(false)) {
		return;
	}
*/
	enter_top_list_layer();
}

void tusermgr::app_handle_save()
{
	bool write_pb = true;
	if (detail_key_.pb_at != nposm) {
		int size = users_pb_.users_size();
		VALIDATE(detail_key_.pb_at < size, null_str);
		pb2::tuser* pb_user = users_pb_.mutable_users(detail_key_.pb_at);
		instance->ruser_to_pb_user(tmp_user_, *pb_user, write_pb);

	} else {
		VALIDATE(detail_key_.is_insert, null_str);
		instance->add_pb_user_from_ruser(tmp_user_, write_pb);
		detail_key_.pb_at = users_pb_.users_size() - 1;
	}

	if (!detail_key_.user.valid()) {
		VALIDATE(detail_key_.is_insert, null_str);
		detail_key_.user = tmp_user_;
	}
}

void tusermgr::app_did_person_list_row_changed(int row_at, int pb_user_at)
{
	detail_key_.set_edit(row_at, pb_user_at, user_);
	enter_top_detail_layer(false);
}

void tusermgr::app_did_user_inserted(truser& new_user)
{
	VALIDATE(tmp_user_.role_flags == 0, null_str);
	// ensure user_dirty() is true.
	tmp_user_.role_flags |= curr_role_;

	detail_key_.set_insert();
	enter_top_detail_layer(true);
}

void tusermgr::app_timer_handler(uint32_t now)
{
	app_timer_handler2(now);
/*
	int saver_threshold_ms = 3000;
	if ((int)(now - last_write_curr_pb_ticks_) >= saver_threshold_ms) {
		// SDL_Log("%u {dbg_saver}check savers...", SDL_GetTicks());
		do_sync_edit_savers();
	}
*/
}

void tusermgr::app_OnMessage(rtc::Message* msg)
{
	app_OnMessage2(msg);
/*
	switch (msg->message_id) {
	case MSG_LONGPRESS_USER:
		{
			tmsg_data_longpress_user* pdata = static_cast<tmsg_data_longpress_user*>(msg->pdata);
			handle_longpress_user(pdata->row_at);
		}
		break;

	default:
		VALIDATE(false, null_str);
	}
	if (msg->pdata) {
		delete msg->pdata;
		msg->pdata = nullptr;
	}
*/
}

} // namespace gui2

