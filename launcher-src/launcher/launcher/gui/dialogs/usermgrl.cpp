#define GETTEXT_DOMAIN "launcher-lib"

#include "gui/dialogs/usermgrl.hpp"

#include "gui/widgets/label.hpp"
#include "gui/widgets/button.hpp"
#include "gui/widgets/toggle_button.hpp"
#include "gui/widgets/listbox.hpp"
#include "gui/widgets/report.hpp"
#include "gui/widgets/window.hpp"
#include "gui/dialogs/message.hpp"
#include "gui/dialogs/menu.hpp"
#include "gui/dialogs/edit_box.hpp"
#include "gui/dialogs/new_wkocourse.hpp"
#include "gettext.hpp"
#include "aplt.hpp"
#include "wkoscript.hpp"
#include "font.hpp"
#include "game_config.hpp"
#include "base_instance.hpp"

using namespace std::placeholders;

void sync_users_and_curr_pb(pb2::tusers& users_pb, pb2::tcurr_user& curr_user_pb)
{
	int user_count = users_pb.users_size();
	pb2::tuser* curr_user = curr_user_pb.mutable_user();

	bool day_pb_dirty = false;
	bool curr_pb_dirty = false;

	bool match_found = false;
	int64_t max_last_write_time = 0;
	int max_wkocoach_at = nposm;

	for (int at = 0; at < user_count; at ++) {
		pb2::tuser* day_wkocoach = users_pb.mutable_users(at);
		int64_t day_t = day_wkocoach->last_write_time();
		
		// Validate; if invalid, skip this dirty data.
		// if (!is_valid_wkocoach_time(day_t)) continue;
		VALIDATE(is_valid_pb_user_time(day_t), null_str);

		if (day_wkocoach->uid() == curr_user->uid()) {
			match_found = true;
			int64_t curr_t = curr_user->last_write_time();
			if (day_t > curr_t) {
				curr_user->CopyFrom(*day_wkocoach);
				curr_pb_dirty = true;
			} else if (day_t < curr_t) {
				day_wkocoach->CopyFrom(*curr_user);
				day_pb_dirty = true;
			}

			// Match found; no need to load the latest one.
			break;

		} else if (day_t > max_last_write_time) {
			max_last_write_time = day_t;
			max_wkocoach_at = at;
		}
	}

	// If curr's session_id is not found in day (e.g., a newly created empty draft or orphaned data)
	if (!match_found) {
		if (aplt::is_curr_user_pb_valid(curr_user_pb)) {
			// [Fallback] curr has data but day doesn't, indicating orphaned data.
			// Force-insert it back into day to preserve the coach's hard work.
			pb2::tuser* new_day_course = users_pb.add_users();
			new_day_course->CopyFrom(*curr_user);
			day_pb_dirty = true;

		} else if (max_wkocoach_at != nposm) {
			// If curr is empty, pick the most recently modified item from day and load it into the workspace.
			curr_user->CopyFrom(users_pb.users(max_wkocoach_at));
			curr_pb_dirty = true;
		}
	}

	// save to disk
	if (curr_pb_dirty) {
		write_curr_user_pb(curr_user_pb, false);
	}
	if (day_pb_dirty) {
		instance->write_users_pb(nposm);
	}
}

namespace gui2 {

REGISTER_DIALOG(launcher, usermgrl)

tusermgrl::tusermgrl(net::trdpd_manager& rdpd_mgr, tpble2& pble, tprivacy& privacy, std::map<aplt::taplt_key, aplt::tapplet>& applets,
	pb2::tusers& users_pb, pb2::tcurr_user& curr_user_pb, net::tcwuser& cwuser)
	: tstatusbar(rdpd_mgr, pble, privacy)
	, thelper_usermgr(true, applets_, *this, users_pb, cwuser)
	, curr_user_pb_(curr_user_pb)
	, save_widget_(nullptr)
	// , role_report_(nullptr)
	// , insert_user_widget_(nullptr)
	// , candidate_workout_list_(nullptr)
	, title_widget_(nullptr)
	// , curr_role_(nposm)
{
	set_timer_interval(500);
}

void tusermgrl::pre_show()
{
	window_->set_label("misc/bg_ffffff.png");
	
	tstatusbar::pre_show(*window_, find_widget<tpanel>(window_, "statusbar", false).grid());

	tbutton* button = find_widget<tbutton>(window_, "back", false, true);
	connect_signal_mouse_left_click(
		*button
		, std::bind(
			&tusermgrl::click_back
			, this
			, std::ref(*button)));

	thelper_usermgr::pre_show(*window_);

	title_widget_ = find_widget<tlabel>(window_, "title", false, true);

	pre_detail(window_->grid());

	pre_list(window_->grid());

	refresh_toolbar_ui();
}

void tusermgrl::post_show()
{
	sync_users_and_curr_pb(users_pb_, curr_user_pb_);
}

void tusermgrl::app_first_drawn()
{
	// SDL_Rect list_rect = day_workout_list_->get_rect();
	/*
		* width >= n * unit_w + (n - 1) * gap_w;
		* width >= n * unit_w + n * gap_w - gap_w;
		* width >= n * (unit_w + gap_w) - gap_w;
		* n < width + gap_w / (unit_w + gap_w);
	*/
}

void tusermgrl::app_resize_screen()
{
}


void tusermgrl::app_pre_basic_fields(tgrid& grid)
{
	const std::vector<tfield3> field3s = {
		{"nickname", truser::typeid_basic, truser::fid_nickname, true, nposm, true},
		{"gender", truser::typeid_basic, truser::fid_gender, false, nposm, true},
		{"cwa_uid", truser::typeid_basic, truser::fid_cwa_uid, false, nposm, true},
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
			tbutton* button = find_widget<tbutton>(&grid, buf, false, true);
			connect_signal_mouse_left_click(
				*button
				, std::bind(
				&tusermgrl::click_field_type
				, this, field3.type, field3.fid, std::ref(*button)));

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
}

void tusermgrl::click_back(tbutton& widget)
{
	if (!can_continue_if_user_dirty(_("Exit"))) {
		return;
	}

	window_->set_retval(twindow::CANCEL);
}

/*
void tusermgrl::did_fid_text_changed(ttext_box& widget, const tfield3& field3)
{
	const std::string& label = widget.label();

	truser& user = tmp_user_;
	if (field3.type == truser::typeid_basic) {
		if (field3.fid == truser::fid_nickname) {
			user.nickname = label;
		}
	}

	refresh_toolbar_ui();
}

void tusermgrl::set_did_text_changed(ttext_box& widget, const tfield3& field3)
{
	widget.set_placeholder(field3.required? required_msgstr_: optional_msgstr_);
	widget.set_maximum_chars(field3.max_chars != nposm? field3.max_chars: 32);
	widget.set_did_text_changed(std::bind(&tusermgrl::did_fid_text_changed, this, _1, field3));
}
*/
/*
void tusermgrl::longpress_widget(bool& halt, const tpoint& coordinate, ttoggle_panel& row)
{
	halt = true;

	const aplt::twkoscript& script = candidate_scripts_[row.at()];

	surface surf = font::get_rendered_text(script.title, INT_MAX, font::SIZE_DEFAULT, font::BLACK_COLOR);

	twindow& window = *window_;
	window.set_drag_surface(surf, false);

	// longpress_shape_ = &shape;

	tpoint new_coordinate(coordinate.x - surf->w / 2, coordinate.y - surf->h / 2);

	SDL_Point custom_xy_formula{- surf->w / 2, - surf->h / 2};
	// longpress_custom_xy_formula_ = custom_xy_formula;
	window.start_drag(&custom_xy_formula, coordinate, std::bind(&tusermgrl::did_drag_mouse_motion, this, _1, _2, std::ref(window), row.at()),
		std::bind(&tusermgrl::did_drag_mouse_leave, this, _1, _2, _3, row.at()));
}
*/
bool tusermgrl::did_drag_mouse_motion(const int x, const int y, gui2::twindow& window, int row_at)
{
/*
	SDL_Rect list_rect = day_workout_list_->get_rect();
	const bool allow = point_in_rect(x, y, list_rect);

	cursor::set(allow? cursor::NORMAL: cursor::ILLEGAL_DRAG);
*/
	return true;
}

void tusermgrl::did_drag_mouse_leave(const int x, const int y, bool up_result, int row_at)
{
/*
	tclear_drag_candidate_lock lock(*this);

	if (up_result) {
		SDL_Rect list_rect = day_workout_list_->get_rect();
		const bool allow = point_in_rect(x, y, list_rect);

		const aplt::twkoscript& script = candidate_scripts_[row_at];
		const std::string candidate_id2 = utils::join_app_prefix_id(working_aplt_.bundleid, script.id);
		if (allow) {
			aplt::twkocourse::tday& day = tmp_course_.days[day_at_];

			bool found = false;
			bool dirty = false;
			for (std::vector<aplt::twkocourse::tworkout>::iterator it = day.workouts.begin(); it != day.workouts.end(); ++ it) {
				aplt::twkocourse::tworkout& workout = *it;
				if (workout.get_id2(working_aplt_.bundleid) != candidate_id2) {
					continue;
				}
				found = true;
				if (workout.rounds >= WKO_MAX_ROUNDS_PER_WORKOUT) {
					continue;
				}
				workout.rounds ++;

				dirty = true;
			}
			if (!found) {
				day.workouts.push_back(aplt::twkocourse::tworkout());
				aplt::twkocourse::tworkout& workout = day.workouts.back();
				workout.id = script.id;
				workout.rounds = 1;

				dirty = true;
			}

			if (dirty) {
				reload_day_workout_list(*day_workout_list_);

				refresh_toolbar_ui();
			}
		}
	}
*/
}

void tusermgrl::update_title_label()
{
	utils::string_map symbols;

	symbols["role"] = truser::get_field_str(truser::role_to_typeid(curr_role_), truser::fid_typeself);

	std::string label = vgettext2("Edit $role Profile", symbols);
	title_widget_->set_label(label);
}

void tusermgrl::update_to_detail()
{
	VALIDATE(tmp_user_.valid(), null_str);
/*
	age3_grid_->set_visible(twidget::INVISIBLE);
*/
	tpanel& training_goals_panel = *cgfields_.find(cgid_training_goals)->second.panel_widget;
	training_goals_panel.set_visible(curr_role_ == truser::role_wkostudent? twidget::VISIBLE: twidget::INVISIBLE);
	
	// gender_report_->select_item(gender_report_->get_at2(tmp_user_.gender));

	char buf[128];
	tgrid& grid = window_->grid();
	// tlabel* label_widget;
	const std::vector<tfield3> field3s = {
		{"nickname", truser::typeid_basic, truser::fid_nickname, true, nposm, true},
		{"gender", truser::typeid_basic, truser::fid_gender, false, nposm, true},
		{"cwa_uid", truser::typeid_basic, truser::fid_cwa_uid, false, nposm, true},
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
			tbutton* button = find_widget<tbutton>(&grid, buf, false, true);
			button->set_label(genders_msgstr.find(tmp_user_.gender)->second.name);

		} else {
			ttext_box* text_box = find_widget<ttext_box>(&grid, buf, false, true);
			std::string val;
			if (field3.fid == truser::fid_nickname) {
				val = tmp_user_.nickname;

			} else if (field3.fid == truser::fid_cwa_uid) {
				if (tmp_user_.cwa_uid != nposm) {
					val = str_cast(tmp_user_.cwa_uid);
				}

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

void tusermgrl::click_field_type(int type, int fid, tbutton& widget)
{
	truser& user = tmp_user_;

	std::vector<gui2::tmenu::titem> items;
	int initial_sel = nposm;

	if (type == truser::typeid_basic) {
		if (fid == truser::fid_gender) {
			for (std::map<int, tcode3>::const_iterator it = genders_msgstr.begin(); it != genders_msgstr.end(); ++ it) {
				const tcode3& code = it->second;
				if (code.code == SDL_GenderUnknown) {
					continue;
				}
				items.push_back(gui2::tmenu::titem(code.name, code.code));
				if (code.code == user.gender) {
					initial_sel = code.code;
				}
			}

		} else {
			VALIDATE(false, null_str);
		}

	} else if (type == truser::typeid_wkostudent) {
		VALIDATE(false, null_str);

	} else if (type == truser::typeid_wkocoach) {
		VALIDATE(false, null_str);

	} else {
		VALIDATE(false, null_str);
	}

	if (items.empty()) {
		return;
	}

	gui2::tmenu dlg(items, initial_sel, nullptr, true);
	dlg.show(widget.get_x(), widget.get_y() + widget.get_height() + 16 * twidget::hdpi_scale);
	if (dlg.get_retval() != gui2::twindow::OK) {
		return;
	}

	const int cursel = dlg.selected_val();

	std::string new_label;
	if (type == truser::typeid_basic) {
		if (fid == truser::fid_gender) {
			user.gender = cursel;
			new_label = genders_msgstr.find(cursel)->second.name;
		}

	} else if (type == truser::typeid_wkostudent) {
		
	}

	widget.set_label(new_label);

	refresh_toolbar_ui();
}

void tusermgrl::app_handle_save()
{
	VALIDATE(user_dirty(), null_str);

	pb2::tuser& curr_pb_user = *curr_user_pb_.mutable_user();
	instance->ruser_to_pb_user(tmp_user_, curr_pb_user, false);

	write_curr_user_pb(curr_user_pb_, false);

	VALIDATE(person_list_->cursel() != nullptr, null_str);
	update_person_row(*person_list_, *person_list_->cursel());
}

void tusermgrl::app_did_role_report_changed(treport& report)
{
	update_title_label();

	if (person_list_->rows() > 0) {
		person_list_->select_row(0);
	}
}

void tusermgrl::update_person_row(tlistbox& list, ttoggle_panel& row)
{
	int pb_user_at = uint64_2_int(row.cookie());

	const pb2::tusers& users_pb = users_pb_;
	const pb2::tuser& pb_user = users_pb.users(pb_user_at);

	const pb2::tuser& curr_pb_user = curr_user_pb_.user();
	VALIDATE(curr_pb_user.uid() == pb_user.uid(), null_str);

	VALIDATE(curr_pb_user.last_write_time() > pb_user.last_write_time(), null_str);

	// must use curr_pb_user. use users_pb is older.
	row.set_child_label("title", curr_pb_user.nickname());
	row.set_child_label("time_desc", get_person_time_desc(tmp_user_, curr_role_));
	row.set_child_label("desc", get_person_desc(tmp_user_, curr_role_));
}

void tusermgrl::switch_curr_user_if_necessary(pb2::tuser& users_user)
{
	int64_t curr_session_id = curr_user_pb_.user().uid();
	if (users_user.uid() != curr_session_id) {
		curr_user_pb_.mutable_user()->CopyFrom(users_user);
		// cgfield_did_wkocoach_changed();

		write_curr_user_pb(curr_user_pb_, false);
	}
}

bool tusermgrl::app_did_person_list_row_pre_change(int row_at, int pb_user_at)
{
	// 'row_at/pb_user_at' is desire enter row. not leave row.

	int64_t curr_uid = curr_user_pb_.user().uid();

	int user_count = users_pb_.users().size();
	for (int at = 0; at < user_count; at ++) {
		const pb2::tuser& users_user = users_pb_.users(at);
		if (users_user.uid() == curr_uid) {
			int64_t curr_t = curr_user_pb_.user().last_write_time();
			int64_t users_t = users_user.last_write_time();
			VALIDATE(curr_t >= users_t, null_str);
			if (curr_t > users_t) {
				users_pb_.mutable_users(at)->CopyFrom(curr_user_pb_.user());
				write_users_pb2(nposm);
			}
			break;
		}
	}
	return true;
}

void tusermgrl::app_did_person_list_row_changed(int row_at, int pb_user_at)
{
	pb2::tuser& users_user = *users_pb_.mutable_users(pb_user_at);
	switch_curr_user_if_necessary(users_user);

	update_to_detail();
}

void tusermgrl::app_did_user_inserted(truser& new_user)
{
	instance->add_pb_user_from_ruser(new_user, true);
	sync_users_and_curr_pb(users_pb_, curr_user_pb_);

	reload_person_list();
	person_list_->select_row(person_list_->rows() - 1);
}

void tusermgrl::app_did_user_deleted(tlistbox& list, int prev_sel_at)
{
	int list_rows = list.rows();

	if (list_rows != 0) {
		int sel_at = prev_sel_at;
		if (list_rows <= sel_at) {
			sel_at = list_rows - 1;
		}
		list.select_row(sel_at);

	} else {
		pb2::tuser& curr_user = *curr_user_pb_.mutable_user();
		aplt::set_curr_user_pb_corrupted(curr_user_pb_);

		write_curr_user_pb(curr_user_pb_, false);
	}
}

void tusermgrl::app_pre_upload_user()
{
	sync_users_and_curr_pb(users_pb_, curr_user_pb_);
}

void tusermgrl::app_timer_handler(uint32_t now)
{
	refresh_statusbar_grid(now);
}

void tusermgrl::app_OnMessage(rtc::Message* msg)
{
	app_OnMessage2(msg);
}

} // namespace gui2

