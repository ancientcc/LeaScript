#define GETTEXT_DOMAIN "kdesktop-lib"

#include "gui/dialogs/kcoach.hpp"

#include "gui/widgets/label.hpp"
#include "gui/widgets/button.hpp"
#include "gui/widgets/toggle_button.hpp"
#include "gui/widgets/text_box.hpp"
#include "gui/widgets/listbox.hpp"
#include "gui/widgets/report.hpp"
#include "gui/widgets/stack.hpp"
#include "gui/widgets/chip_group.hpp"
#include "gui/widgets/scroll_text_box.hpp"
#include "gui/widgets/image.hpp"
#include "gui/widgets/toast.hpp"
#include "gui/widgets/window.hpp"
#include "gui/dialogs/menu.hpp"
#include "gui/dialogs/message.hpp"
#include "gui/dialogs/edit_box.hpp"
#include "gui/dialogs/messagefs.hpp"
#include "gettext.hpp"
#include "rose_version.hpp"

#include "game_config.hpp"
#include "sound.hpp"
// #include "net.hpp"
#include "health_pb.hpp"
#include "font.hpp"
#include "base_instance.hpp"
#include <inttypes.h>


using namespace std::placeholders;


extern void SDL_NotifyMediaFileAdded2(const surface& bg_surf, const std::string& filename, const std::string& file_type);

std::map<int, tcode3> kcoach_modes;

int kcoach_mode_from_str(const std::string& str)
{
	for (std::map<int, tcode3>::const_iterator it = kcoach_modes.begin(); it != kcoach_modes.end(); ++ it) {
		const std::string& that = it->second.id;
		if (that == str) {
			return it->first;
		}
	}
	return nposm;
}

void sync_day_and_curr_pb(pb2::tday_wkocoaches& day_wkocoaches_pb, pb2::tcurr_wkocoach& curr_wkocoach_pb)
{
	int wkocoach_count = day_wkocoaches_pb.wkocoaches_size();
	pb2::twkocoach* curr_wkocoach = curr_wkocoach_pb.mutable_wkocoach();

	bool day_pb_dirty = false;
	bool curr_pb_dirty = false;

	bool match_found = false;
	int64_t max_last_write_time = 0;
	int max_wkocoach_at = nposm;

	for (int at = 0; at < wkocoach_count; at ++) {
		pb2::twkocoach* day_wkocoach = day_wkocoaches_pb.mutable_wkocoaches(at);
		int64_t day_t = day_wkocoach->last_write_time();
		
		// Validate; if invalid, skip this dirty data.
		// if (!is_valid_wkocoach_time(day_t)) continue;
		VALIDATE(is_valid_wkocoach_time(day_t), null_str);

		if (day_wkocoach->session_id() == curr_wkocoach->session_id()) {
			match_found = true;
			int64_t curr_t = curr_wkocoach->last_write_time();
			if (day_t > curr_t) {
				curr_wkocoach->CopyFrom(*day_wkocoach);
				curr_pb_dirty = true;
			} else if (day_t < curr_t) {
				day_wkocoach->CopyFrom(*curr_wkocoach);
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
		if (aplt::is_curr_wkocoach_pb_valid(curr_wkocoach_pb)) {
			// [Fallback] curr has data but day doesn't, indicating orphaned data.
			// Force-insert it back into day to preserve the coach's hard work.
			pb2::twkocoach* new_day_course = day_wkocoaches_pb.add_wkocoaches();
			new_day_course->CopyFrom(*curr_wkocoach);
			day_pb_dirty = true;

		} else if (max_wkocoach_at != nposm) {
			// If curr is empty, pick the most recently modified item from day and load it into the workspace.
			curr_wkocoach->CopyFrom(day_wkocoaches_pb.wkocoaches(max_wkocoach_at));
			curr_pb_dirty = true;
		}
	}

	// save to disk
	if (curr_pb_dirty) {
		write_curr_wkocoach_pb(curr_wkocoach_pb, false);
	}
	if (day_pb_dirty) {
		write_day_wkocoaches_pb(day_wkocoaches_pb);
	}
}

void new_draft_wkocoach_to_day_wkocoaches_pb(pb2::tday_wkocoaches& day_pb)
{
	pb2::twkocoach* wkocoach = day_pb.add_wkocoaches();
	aplt::set_wkocoach_to_status(*wkocoach, aplt::wkocoach_draft);

	write_day_wkocoaches_pb(day_pb);
}

std::string get_metric_step_msgstr(const aplt::texercise_tpl& tpl, const pb2::texercise_set& set, int metric)
{
	utils::string_map symbols;
	std::string val_str;
	if (metric == gui2::tkcoach::metric_weight) {
		symbols["weight"] = utils::from_double(tpl.weight_step);
		val_str = vgettext2("$weight kg", symbols);

	} else if (metric == gui2::tkcoach::metric_duration) {
		val_str = utils::format_elapse_hms(tpl.duration_step);
	}
	std::string result;
	if (!val_str.empty()) {
		symbols["val"] = val_str;
		result = vgettext2("Step: $val", symbols);
	}
	return result;
}

namespace gui2 {

void tkcoach::tundo::set(tbutton& _widget, const std::string& confirm_msgstr)
{
	VALIDATE(widget == nullptr, null_str);
	VALIDATE(start_ticks == 0 && expire_ticks == 0, null_str);

	widget = &_widget;
	start_ticks = SDL_GetTicks();
	expire_ticks = start_ticks + threshold_ms;

	original_label = widget->label();
	widget->set_label(ht::generate_format(confirm_msgstr, font::BAD_COLOR));
	widget->set_border("red_textbox");

	if (widget->id() == "ex_name") {
		widget->set_icon(null_str);
	}
}

void tkcoach::tundo::clear()
{
	if (widget != nullptr) {
		widget->set_border("default");
		widget->set_label(original_label);

		if (widget->id() == "ex_name") {
			widget->set_icon("misc/erase_red.png");
		}
	}
	widget = nullptr;
	start_ticks = 0;
	expire_ticks = 0;
}

tkcoach::tkcoach(int mode, std::map<aplt::taplt_key, aplt::tapplet>& applets,
	aplt::thealth_pb& health_pb, pb2::tusers& users_pb, 
	pb2::tday_wkocoaches& day_wkocoaches_pb, pb2::tcurr_wkocoach& curr_wkocoach_pb)
	: mode_(mode)
	, is_coach_(mode == kcoach_mode_coach)
	, applets_(applets)
	, health_pb_(health_pb)
	, users_pb_(users_pb)
	, day_wkocoaches_pb_(day_wkocoaches_pb)
	, curr_wkocoach_pb_(curr_wkocoach_pb)
	, PLAN_LAYER(mode == kcoach_mode_plan? 0: nposm)
	, STATUS_LAYER(mode == kcoach_mode_coach? 0: nposm)
	, min_workout3_layer_(1)
	, confirm_undo_msgstr_(_("Confirm undo?"))
	, confirm_delete_msgstr_(_("Confirm delete?"))
	, manager_chips_msgstr_(_("Manage chips"))
	, finish_editing_msgstr_(_("Finish editing"))
	, manual_save_set_msgstr_(_("kcoach^Save"))
	, auto_save_set_msgstr_(_("Changes will auto-save"))
	// , conj_status_msgstr_(_("summary note conj, status"))
	// , conj_performance_msgstr_(_("summary note conj, performance"))
	// , conj_homework_msgstr_(_("summary note conj, homework"))
	, curr_layer_(nposm)
	, curr_ex_at_(nposm)
	, curr_set_at_(nposm)
	, fold_set_list_(is_coach_? true: false)
	, last_write_curr_pb_ticks_(0)
	, exs_titles_{
		{phase_prep, _("Warm-up & Activation")},
		{phase_workout, _("wko^exs_title, workout")},
		{phase_summary, _("Cardio & Stretch")},
	}
	, max_sets_when_fold_(1) // 2
	, kcoach_tpls_lock_(game_config::preferences_dir + "/cert/kcoach_tpls.cfg", true)
	, cgfields_{
		{cgid_sleep_quality, {cgid_sleep_quality, _("Sleep Quality"), MAX_CHARS_PAIN_MISC}},
		{cgid_pain, {cgid_pain, _("Muscle/Joint Pain"), MAX_CHARS_PAIN_MISC}},
		{cgid_body_parts, {cgid_body_parts, _("Body part"), nposm}},
		{cgid_target_muscles, {cgid_target_muscles, _("Muscles"), nposm}},
		{cgid_ex_note, {cgid_ex_note, _("Exercise Notes"), MAX_CHARS_EX_NOTE}},
		{cgid_summary_note, {cgid_summary_note, _("Summary Notes"), MAX_CHARS_SUMMARY_NOTE}},
		{cgid_status, {cgid_status, _("summary_note, status"), MAX_CHARS_SUMMARY_NOTE}},
		{cgid_performance, {cgid_performance, _("summary_note, performance"), MAX_CHARS_SUMMARY_NOTE}},
		{cgid_homework, {cgid_homework, _("summary_note, homework"), MAX_CHARS_SUMMARY_NOTE}},
	}
	// , lesson_widget_(nullptr)
	, student_desc_widget_(nullptr)
	, caoch_desc_widget_(nullptr)
	, body_widget_(nullptr)
	, navigation_report_(nullptr)
/*
	, sleep_quality_report_(nullptr)
	, pain_report_(nullptr)
	, target_muscle_widget_(nullptr)
	, target_stretch_areas_widget_(nullptr)
	, start_workout_widget_(nullptr)
*/
	, started_workout_label_widget_(nullptr)
	, exercises_panel_(nullptr)
	, ex_report_(nullptr)
	// , insert_ex_widget_(nullptr)
	, exs_title_widget_(nullptr)
	, ex_name_grid_(nullptr)
	, left_ex_widget_(nullptr)
	, right_ex_widget_(nullptr)
	, ex_name_widget_(nullptr)
	, no_ex_invisible_grid_(nullptr)
	, finished_0_set_label_(nullptr)
	, fold_set_list_widget_(nullptr)
	, set_list_(nullptr)
	, progress_widget_(nullptr)
	, metric_list_(nullptr)
	, insert_set_widget_(nullptr)
	, workout_finish_set_(nullptr)
	, workout_save_set_(nullptr)
	, workout_sets_finished_grid_(nullptr)
	, workout_sets_finished_label_(nullptr)
/*
	, workout_ex_note_chips_(nullptr)
	, workout_ex_note_label_(nullptr)
	, workout_ex_note_scroll_(nullptr)
	, summary_summary_chips_(nullptr)
	, summary_summary_scroll_(nullptr)
	, finish_workout_widget_(nullptr)
*/
	// , toast_(nullptr)
	, finish_set_cooldown_threshold_ms_(2000) // 2000
	, next_finish_set_active_ticks_(0)
	, undo_(*this)
	, disable_set_snote_val_(false)
	, disable_warning_save_set_(false)
	, window_priv_(nullptr)
{
	VALIDATE(cgid_count == kcoach_cgid_count, null_str);
	VALIDATE(is_valid_kcoach_mode(mode_), null_str);
	VALIDATE((int)cgfields_.size() == cgid_count, null_str);

	memset(savers_, 0, sizeof(savers_));

	VALIDATE(aplt::is_curr_wkocoach_pb_valid(curr_wkocoach_pb_), null_str);
/*
	const pb2::twkocoach& curr_wkocoach = curr_wkocoach_pb_.wkocoach();
	if (aplt::is_curr_wkocoach_pb_valid(curr_wkocoach_pb_)) {
		int match_at = aplt::find_at_by_session_id(day_wkocoaches_pb_, curr_wkocoach.session_id());
		VALIDATE(match_at != nposm, null_str);

	} else {
		VALIDATE(mode_ != kcoach_mode_coach, null_str);
	}
*/
	// load <user_data>/kocach_tpls.cfg
	const config& top_cfg = kcoach_tpls_lock_.top_cfg;

	std::map<std::string, aplt::texercise_tpl>& exercise_tpls = aplt::exercise_tpls;
	const config& exercises_cfg = top_cfg.child("exercises");
	if (exercises_cfg) {
		std::set<std::string> existed_ids;
		existed_ids.clear();

		aplt::texercise_tpl tmp_ex_tpl;
		BOOST_FOREACH (const config &ex_cfg, exercises_cfg.child_range("exercise")) {
			bool retbool = tmp_ex_tpl.from_cfg(ex_cfg);
			if (!retbool) {
				continue;
			}

			if (tmp_ex_tpl.id.empty() || existed_ids.count(tmp_ex_tpl.id) != 0) {
				continue;
			}
			existed_ids.insert(tmp_ex_tpl.id);

			if (exercise_tpls.count(tmp_ex_tpl.id) != 0) {
				exercise_tpls.find(tmp_ex_tpl.id)->second = tmp_ex_tpl;
			} else {
				exercise_tpls.insert(std::make_pair(tmp_ex_tpl.id, tmp_ex_tpl));
			}
		}
	} else {
		int ii = 0;
	}
}

tkcoach::~tkcoach()
{
/*
	if (toast_ != nullptr) {
		delete toast_;
	}
*/
}

std::string nickname_for_ui(const std::string& nickname)
{
	VALIDATE(!nickname.empty(), null_str);
	return utils::truncate_to_max_chars2(nickname, 6, true);
}

std::string get_student_desc_str(const std::string& nickname, const std::string& goal)
{
	VALIDATE(!nickname.empty(), null_str);
	VALIDATE(!goal.empty(), null_str);

	std::string result = nickname_for_ui(nickname) + "\n";
	result += ht::generate_format(goal, font::GRAY_COLOR, font::SIZE_SMALL);

	return result;
}

std::string get_coach_desc_str(const std::string& nickname, int lesson)
{
	VALIDATE(lesson == nposm || is_valid_wkocoach_lesson(lesson), null_str);

	std::string result = aplt::get_wkocoach_lesson_str(lesson);
	if (lesson == nposm) {
		// result = ht::generate_format(result, font::WARN_COLOR);
	}

	result += "\n" + nickname_for_ui(nickname);

	return result;
}

void tkcoach::pre_show(twindow& window)
{
	window_priv_ = &window;

	// toast_ = new ttoast(window);
/*
	window_->set_escape_disabled(true);
	window_->set_label("misc/bg_ffffff.png");
*/

	update_user_grid(true); // student
	update_user_grid(false); // coach

	// lesson_widget_ = find_widget<tbutton>(&window, "lesson", false, true);
	// update_lesson_label();

	tbutton* button = find_widget<tbutton>(&window, "file", false, true);
	connect_signal_mouse_left_click(
			*button
		, std::bind(
		&tkcoach::click_file
		, this, std::ref(*button)));

	tlabel* label = find_widget<tlabel>(&window, "mode", false, true);
	label->set_exclusive_text_font_color(color_to_uint32(font::PRIMARY_COLOR));
	label->set_border("bg_12_e8f5e9");
	label->set_label(kcoach_modes.find(mode_)->second.name);

	body_widget_ = find_widget<tstack>(&window, "body", false, true);
/*
	pre_prep(*body_widget_->layer(PREP_LAYER));
	pre_workout(*body_widget_->layer(WORKOUT_LAYER));
	pre_summary(*body_widget_->layer(SUMMARY_LAYER));
*/
	treport* report = find_widget<treport>(&window, "navigation", false, true);
	// tcontrol* item = &report->insert_item(null_str, _("Remote desktop"));
	tcontrol* item;
	// const bool english_error = false;
	if (PLAN_LAYER != nposm) {
		item = &report->insert_item(null_str, _("kcoach^plan_layer"));
		item->set_icon("misc/applet.png");
	}
	if (STATUS_LAYER != nposm) {
		item = &report->insert_item(null_str, _("kcoach^status_layer"));
		item->set_icon("misc/applet.png");
	}

	item = &report->insert_item(null_str, _("kcoach^prep_layer"));

	item = &report->insert_item(null_str, _("kcoach^workout_layer"));

	item = &report->insert_item(null_str, _("kcoach^summary_layer"));

	report->set_did_item_pre_change(std::bind(&tkcoach::did_navigation_pre_change, this, _1, _2, _3));
	report->set_did_item_changed(std::bind(&tkcoach::did_navigation_changed, this, _1, _2));
	navigation_report_ = report;
/*
	int startup_layer = 0;
	report->select_item(startup_layer);
*/
}

void tkcoach::post_show2()
{
	// if (!instance->terminating()) {
	if (true) {
		do_sync_edit_savers();
		sync_day_and_curr_pb(day_wkocoaches_pb_, curr_wkocoach_pb_);

	} else {
		SDL_Log("{dbg-terminating}tkcoach::post_show2, terminating is true.");
	}
}

/*
void tkcoachc::app_first_drawn()
{
	// event_list in in event_layer, place it here is no effect.
}
*/
void tkcoach::pre_exercise_panel(tgrid& grid2)
{
	exercises_panel_ = find_widget<tpanel>(&grid2, "exercises_panel", false, true);
	exercises_panel_->set_border("bg_12_f2f2f7_4caf50");

	tgrid& grid = exercises_panel_->grid();

	const pb2::twkocoach& curr_wkocoach = curr_wkocoach_pb_.wkocoach();

	exs_title_widget_ = find_widget<tlabel>(&grid, "exs_title", false, true);

	ex_name_grid_ = find_widget<tgrid>(&grid, "ex_name_grid", false, true);

	tbutton* button = find_widget<tbutton>(&grid, "left_ex", false, true);
	connect_signal_mouse_left_click(
			  *button
			, std::bind(
			&tkcoach::click_move_left_or_right_ex
			, this, std::ref(*button), true));
	left_ex_widget_ = button;

	button = find_widget<tbutton>(&grid, "right_ex", false, true);
	connect_signal_mouse_left_click(
			  *button
			, std::bind(
			&tkcoach::click_move_left_or_right_ex
			, this, std::ref(*button), false));
	right_ex_widget_ = button;

	button = find_widget<tbutton>(&grid, "ex_name", false, true);
	button->set_icon("misc/erase_red.png");
	connect_signal_mouse_left_click(
			  *button
			, std::bind(
			&tkcoach::click_erase_ex
			, this, std::ref(*button)));
	ex_name_widget_ = button;

	no_ex_invisible_grid_ = find_widget<tgrid>(&grid, "no_ex_invisible_grid", false, true);

	tlabel* label = find_widget<tlabel>(&grid, "finished_0_set_label", false, true);
	label->set_label(_("No completed sets"));
	finished_0_set_label_ = label;

	button = find_widget<tbutton>(&grid, "fold_set_list", false, true);
	connect_signal_mouse_left_click(
		*button
		, std::bind(&tkcoach::click_fold_set_list, this, std::ref(*button)));
	button->set_text_font_size(font::SIZE_SMALL);
	fold_set_list_widget_ = button;

	find_widget<tpanel>(&grid, "set_list_panel", false, true)->set_border("bg_12_ffffff");

	tlistbox* list = find_widget<tlistbox>(&grid, "set_list", false, true);
	list->enable_select(true);
	list->set_did_row_pre_change(std::bind(&tkcoach::did_set_list_pre_changed, this, _1, _2));
	list->set_did_row_changed(std::bind(&tkcoach::did_set_list_changed, this, _1, _2));
	
	set_list_ = list;

	find_widget<tpanel>(&grid, "ing_panel", false, true)->set_border("bg_12_e8f5e9");
	label = find_widget<tlabel>(&grid, "progress_label", false, true);
	label->set_exclusive_text_font_color(color_to_uint32(font::PRIMARY_COLOR));
	progress_widget_ = label;

	list = find_widget<tlistbox>(&grid, "metric_list", false, true);
	list->enable_select(false);
	metric_list_ = list;

	button = find_widget<tbutton>(&grid, "insert_set", false, true);
	connect_signal_mouse_left_click(
			  *button
			, std::bind(
			&tkcoach::click_insert_set
			, this, std::ref(*button)));
	button->set_border("bg_12_3498db");
	button->set_label(is_coach_? _("+ Add 1 Set (Exceeds Plan)"): _("+ Add 1 Set"));
	insert_set_widget_ = button;

	bool show_add_chip_always = true;
	bool show_mgr_chip = false;
	tchip_group* chip_group = new tchip_group(*window_priv_, *find_widget<ttrack>(&grid, "ex_report", false, true), tchip_group::mode_report, 
		show_add_chip_always, show_mgr_chip);
	chip_group->set_misc_vars(18);

	chip_group->report_set_did_item_changed(std::bind(&tkcoach::did_ex_report_changed, this, _1, _2, _3));
	chip_group->set_did_chip_clicked(std::bind(&tkcoach::did_ex_report_item_clicked, this, _1, _2, _3));
	chip_group->set_did_chip_will_erase(std::bind(&tkcoach::did_ex_report_item_can_erase, this, _1, _2, _3));
	ex_report_ = chip_group;
}

void tkcoach::write_curr_wkocoach_pb2(bool wkocoach_last_write_time)
{
	write_curr_wkocoach_pb(curr_wkocoach_pb_, wkocoach_last_write_time);
	last_write_curr_pb_ticks_ = SDL_GetTicks();
}

void tkcoach::write_day_wkocoaches_pb2()
{
	write_day_wkocoaches_pb(day_wkocoaches_pb_);
}

void tkcoach::do_sync_edit_savers()
{
	bool dirty = false;
	pb2::twkocoach* curr_wkocoach = curr_wkocoach_pb_.mutable_wkocoach();
	// pb2::texercise* ex = nullptr;
	// pb2::texercise_set* ex_set = nullptr;
	if (curr_ex_at_ != nposm) {
		// ex = aplt::mutable_ex_from_ex_at(*curr_wkocoach, curr_layer_, curr_ex_at_);
		// ex_set = ex->mutable_planned_sets(curr_set_at_);
	}

	for (int at = 0; at < saver_count; at ++) {
		const tsaver_C& saver = savers_[at];
		if (saver.last_changed_ticks > last_write_curr_pb_ticks_) {
			dirty = true;
		}
	}

	if (dirty) {
		// SDL_Log("%u {dbg_saver}is dirty, write curr pb2", SDL_GetTicks());
		write_curr_wkocoach_pb3();
	}
}

bool tkcoach::did_navigation_pre_change(treport& report, ttoggle_button& from, ttoggle_button& to)
{
	VALIDATE(aplt::is_curr_wkocoach_pb_valid(curr_wkocoach_pb_), null_str);
/*
	if (!aplt::is_curr_wkocoach_pb_valid(curr_wkocoach_pb_)) {
		VALIDATE(mode_ != kcoach_mode_coach, null_str);
	}
*/
	if (curr_layer_ == phase_workout) {
		// saver_ex_not require it.
		// do_sync_edit_savers();
	}
	return app_did_navigation_pre_change(report, from, to);
}

void tkcoach::did_navigation_changed(treport& report, ttoggle_button& row)
{
	window_priv_->toast().stop2();

	int new_layer = row.at();
	if (new_layer != PLAN_LAYER && new_layer != STATUS_LAYER) {
		curr_layer_ = new_layer - min_workout3_layer_;
		body_widget_->set_radio_layer(curr_layer_);
	}

	app_did_navigation_changed(report, row);
}

void increment_s(int this_w, int this_h, SDL_Size& s)
{
	if (this_w > s.w) {
		s.w = this_w;
	}
	s.h += this_h;
}

void draw_line_surf(bool with_save, const surface& line_surf, int indentation_w, SDL_Size& s, surface& bg_surf)
{
	VALIDATE(line_surf.get() != nullptr, null_str);
	VALIDATE(indentation_w >= 0, null_str);

	if (with_save) {
		SDL_Rect dst_rect = ::create_rect(indentation_w, s.h, line_surf->w, line_surf->h);
		sdl_blit(line_surf, nullptr, bg_surf, &dst_rect);
	}
	increment_s(indentation_w + line_surf->w, line_surf->h, s);
}

void save_ex(int mode, const pb2::twkocoach& wkocoach, int phase, bool with_save, SDL_Size& s, surface& bg_surf)
{
	std::string line_str;
	surface tmp_surf;
	utils::string_map symbols;

	int ex_size = aplt::ex_size_from_phase(wkocoach, phase);
	for (int at = 0; at < ex_size; at ++) {
		const pb2::texercise& ex = aplt::ex_from_ex_at(wkocoach, phase, at);

		// line1: name(3set)
		int actual_size = ex.actual_sets_size();
		int planned_size = ex.planned_sets_size();
		VALIDATE(actual_size <= planned_size, null_str);

		line_str = ex.exercise_name();
		symbols["count"] = str_cast(ex.actual_sets_size()) + "/" + str_cast(ex.planned_sets_size());
		line_str += " (" + vgettext2("wko^$count sets", symbols) + ")";

		// line_str += "(" + str_cast(planned_size) + ")";
		tmp_surf = font::get_rendered_text(line_str, INT_MAX, font::SIZE_DEFAULT, font::BLACK_COLOR);
		draw_line_surf(with_save, tmp_surf, 0, s, bg_surf);

		const int gap_y_between_workouts = 8; // 4
		const int offset_x_actions = 8;

		line_str.clear();
		// line2: action1(max_count) - action2(max_count)...
		int set_size = planned_size;
		for (int set_at = 0; set_at < set_size; set_at ++) {
			const pb2::texercise_set* actual_set = nullptr;
			if (set_at < actual_size) {
				actual_set = &ex.actual_sets(set_at);
			}
			const pb2::texercise_set& planned_set = ex.planned_sets(set_at);
			if (!line_str.empty()) {
				line_str.append("  ");
			}
			line_str.append("[" + str_cast(set_at + 1) + "/" + str_cast(set_size) + "]");
			if (actual_set != nullptr) {
				VALIDATE(actual_set->record_time() != nposm, null_str);
				std::string actual_ex_str = "(" + utils::format_elapse_hms2(utils::calculate_hour24_time(actual_set->record_time())) + ")";
				actual_ex_str += aplt::get_set_metrics_str_by_set(*actual_set);
				line_str.append(ht::generate_format(actual_ex_str, font::SUCCESS_COLOR));
			} else {
				line_str.append(ht::generate_format("---", font::SUCCESS_COLOR));
			}
			line_str += "/";
			{
				const pb2::texercise_set& set = planned_set;
				VALIDATE(set.record_time() == DFLT_EX_SET_RECORD_TIME, null_str);
				// line_str.append("(" + utils::format_elapse_hms2(utils::calculate_hour24_time(set.record_time())) + ")");
				line_str.append(aplt::get_set_metrics_str_by_set(set));
			}
		}
		if (set_size != 0) {
			tmp_surf = font::get_rendered_text(line_str, INT_MAX, font::SIZE_SMALL, font::GRAY_COLOR);
			draw_line_surf(with_save, tmp_surf, offset_x_actions, s, bg_surf);
		}

		if (phase == tkcoach::phase_workout) {
			// ex_note
			line_str = _("Exercise Notes");

			tmp_surf = font::get_rendered_text(line_str, INT_MAX, font::SIZE_DEFAULT, font::BLUE_COLOR);
			draw_line_surf(with_save, tmp_surf, 0, s, bg_surf);

			const std::string ex_note = ex.ex_note();
			if (!ex_note.empty()) {
				line_str = ex_note;

				tmp_surf = font::get_rendered_text(line_str, s.w, font::SIZE_SMALL, font::BAD_COLOR);
				draw_line_surf(with_save, tmp_surf, 0, s, bg_surf);
			}

		} else if (phase == tkcoach::phase_summary) {
		} 

		s.h += gap_y_between_workouts;
	}
}

SDL_Size tkcoach::do_save_image(int mode, bool todo, int header_tail_truncate_days, surface* p_surf) const
{
	// const bool is_plan = mode == kcoach_mode_plan;
	bool with_save = false;
	surface bg_surf;
	if (p_surf != nullptr) {
		bg_surf = *p_surf;
		with_save = true;
	}

	std::string line_str;
	SDL_Size s = {0};
	surface tmp_surf;
	utils::string_map symbols;
	// SDL_Rect dst_rect;

	// surface split_line_surf = image::get_image("misc/split_line.png");
	// VALIDATE(split_line_surf.get() != nullptr, null_str);

	const int gap_y_between_sessions = 8;
	const int split_line_h = 1;
	int gap_y_line = 2;

	const pb2::twkocoach& wkocoach = curr_wkocoach_pb_.wkocoach();
	int start_time2 = nposm;
	if (wkocoach.start_time() != nposm) {
		start_time2 = utils::calculate_hour24_time(wkocoach.start_time());
	}
	int end_time2 = nposm;
	if (wkocoach.end_time() != nposm) {
		end_time2 = utils::calculate_hour24_time(wkocoach.end_time());
	}

	line_str = _("Course");
	line_str.append(": " + wkocoach.course_title());
	line_str.append("(" + wkocoach.course_id() + ")");
	line_str.append(utils::format_elapse_hms2(start_time2) + " - ");
	line_str.append(utils::format_elapse_hms2(end_time2));
	tmp_surf = font::get_rendered_text(line_str, INT_MAX, font::SIZE_DEFAULT, font::BLACK_COLOR);
	draw_line_surf(with_save, tmp_surf, 0, s, bg_surf);

	// lesson
	symbols["lesson"] = str_cast(wkocoach.lesson());
	line_str = vgettext2("wko^Lesson $lesson", symbols);
	tmp_surf = font::get_rendered_text(line_str, INT_MAX, font::SIZE_SMALL, font::GRAY_COLOR);
	draw_line_surf(with_save, tmp_surf, 0, s, bg_surf);

	// Sleep Quality
	line_str = _("Sleep Quality");
	line_str.append(": " + wkocoach.sleep_quality());
	tmp_surf = font::get_rendered_text(line_str, INT_MAX, font::SIZE_SMALL, font::GRAY_COLOR);
	draw_line_surf(with_save, tmp_surf, 0, s, bg_surf);

	// Muscle/Joint Pain
	line_str = _("Muscle/Joint Pain");
	line_str.append(": " + wkocoach.pain());
	tmp_surf = font::get_rendered_text(line_str, INT_MAX, font::SIZE_SMALL, font::GRAY_COLOR);
	draw_line_surf(with_save, tmp_surf, 0, s, bg_surf);

	// body parts
	line_str = cgfields_.find(cgid_body_parts)->second.name;
	line_str.append(": " + aplt::wkocoach_join_repeated(wkocoach, cgid_body_parts));
	tmp_surf = font::get_rendered_text(line_str, INT_MAX, font::SIZE_SMALL, font::GRAY_COLOR);
	draw_line_surf(with_save, tmp_surf, 0, s, bg_surf);

	// target muscles
	line_str = cgfields_.find(cgid_target_muscles)->second.name;
	line_str.append(": " + aplt::wkocoach_join_repeated(wkocoach, cgid_target_muscles));
	tmp_surf = font::get_rendered_text(line_str, INT_MAX, font::SIZE_SMALL, font::GRAY_COLOR);
	draw_line_surf(with_save, tmp_surf, 0, s, bg_surf);

	s.h += gap_y_between_sessions;

	//
	// workouts
	//
	for (int phase_at = 0; phase_at < phase_count; phase_at ++) {
		if (phase_at == phase_prep) {
			line_str = _("Warm-up & Activation");

		} else if (phase_at == phase_workout) {
			line_str = _("exercise^Workout");

		} else if (phase_at == phase_summary) {
			line_str = _("Cardio & Stretch");

		} else {
			VALIDATE(false, null_str);
		}
		tmp_surf = font::get_rendered_text(line_str, INT_MAX, font::SIZE_LARGE, font::GRAY_COLOR);
		draw_line_surf(with_save, tmp_surf, 0, s, bg_surf);

		s.h += gap_y_line;
		if (with_save) {
			draw_rectangle(0, s.h, bg_surf->w, split_line_h, 0x80808080, bg_surf);
		}
		s.h += split_line_h;
		s.h += gap_y_line;

		save_ex(mode_, wkocoach, phase_at, with_save, s, bg_surf);
	}

	// summary
	line_str = _("Overall Summary");
	tmp_surf = font::get_rendered_text(line_str, INT_MAX, font::SIZE_DEFAULT, font::BLACK_COLOR);
	draw_line_surf(with_save, tmp_surf, 0, s, bg_surf);
	

	s.h += gap_y_line;
	if (with_save) {
		draw_rectangle(0, s.h, bg_surf->w, split_line_h, 0x80808080, bg_surf);
	}
	s.h += split_line_h;
	s.h += gap_y_line;

	const std::string summary_note = health_pb_.get_wkocoach_summary_note2(wkocoach);
	if (!summary_note.empty()) {
		line_str = summary_note;

		tmp_surf = font::get_rendered_text(line_str, s.w, font::SIZE_SMALL, font::BAD_COLOR);
		draw_line_surf(with_save, tmp_surf, 0, s, bg_surf);
	}

	return s;
}

void tkcoach::click_share()
{
	int mode = mode_; 
	const bool is_plan = mode == kcoach_mode_plan;

	std::string filename_prfix = "share_kcoach-";
	std::string full_filename;
	std::string course_title = "posture_fix_30days";

	bool todo = false; // true
	int header_tail_truncate_days = nposm; // nposm, 4

	SDL_Size size = do_save_image(mode, todo, header_tail_truncate_days, nullptr);

	surface content_surf = create_neutral_surface(size.w, size.h);
	fill_surface(content_surf, 0xffffffff);

	SDL_Size size2 = do_save_image(mode, todo, header_tail_truncate_days, &content_surf);
	VALIDATE(size.w == size2.w && size.h == size2.h, null_str);

	const std::string filename = filename_prfix + course_title + "-" + utils::format_time_ymdhms2(time(nullptr)) + ".png";
	// full_filename = game_config::preferences_dir + "/saves/" + filename;

	SDL_Size margin{12, 12};
	surface result = create_neutral_surface(size.w + margin.w * 2, size.h + margin.h * 2);
	fill_surface(result, 0xffffffff);
	SDL_Rect dst_rect{margin.w, margin.h, content_surf->w, content_surf->h};
	sdl_blit(content_surf, nullptr, result, &dst_rect);

	SDL_NotifyMediaFileAdded2(result, filename, _("Data snapshot"));
}

void tkcoach::click_file(tbutton& widget)
{
	utils::string_map symbols;
	SDL_Point res;

	std::string title;

	enum {return_app_layer, goto_plan_mode, share_coach};
	symbols["apps_layer"] = _("home^apps_layer");
	std::string extra_str = vgettext2("Return \"$apps_layer\"", symbols);

	int desire_mode = is_coach_? kcoach_mode_plan: kcoach_mode_coach;
	std::string goto_mode_str = kcoach_modes.find(desire_mode)->second.name;
	std::string share_str = _("Save data snapshot");

	std::vector<gui2::tmessagefs::titem> items;
	if (is_coach_) {
		items.push_back(gui2::tmessagefs::titem(goto_mode_str, goto_plan_mode));
	}
	items.push_back(gui2::tmessagefs::titem(share_str, share_coach));
	items.push_back(gui2::tmessagefs::titem(extra_str, return_app_layer, null_str, true));

	res = gui2::show_messagefs(title, items, null_str, halign_center);

	if (res.x == gui2::twindow::CANCEL) {
		return;

	}
	int cursel = res.y;
	if (cursel == return_app_layer) {
		window_priv_->set_retval(twindow::CANCEL);
		return;
		
	} else if (cursel == goto_plan_mode) {
		VALIDATE(is_coach_, null_str);

		preferences::set_kcoach_mode(kcoach_modes.find(desire_mode)->second.id);
		window_priv_->set_retval(KCOACH);

	} else if (cursel == share_coach) {
		click_share();
	}
}

void tkcoach::update_user_grid(bool is_student)
{
	const pb2::twkocoach& wkocoach = curr_wkocoach_pb_.wkocoach();
	
	const pb2::tuser* curr_pb_user = nullptr;
	int64_t curr_uid = is_student? wkocoach.student_uid(): wkocoach.coach_uid();
	if (is_valid_uid(curr_uid)) {
		int user_size = users_pb_.users_size();
		for (int user_at = 0; user_at < user_size; user_at ++) {
			const pb2::tuser& pb_user = users_pb_.users(user_at);
			uint32_t rose_flags = pb_user.role_flags();
			if (is_student) {
				if ((rose_flags & truser::role_wkostudent) == 0) {
					continue;
				}
			} else {
				if ((rose_flags & truser::role_wkocoach) == 0) {
					continue;
				}
			}
			
			if (pb_user.uid() == curr_uid) {
				curr_pb_user = &pb_user;
				break;
			}
		}
	}

	std::string nickname_label;
	std::string goal_label;

	if (curr_pb_user == nullptr) {
		utils::string_map symbols;
		if (is_student) {
			symbols["role"] = truser::role_name_from_role(truser::role_wkostudent);
		} else {
			symbols["role"] = truser::role_name_from_role(truser::role_wkocoach);
		}
		nickname_label = vgettext2("No $role selected", symbols);
		goal_label = vgettext2("wko^Tap to select a $role", symbols);

	} else {
		const pb2::tuser& pb_user = *curr_pb_user;
		nickname_label = pb_user.nickname();
		goal_label = aplt::get_pb_user_training_goals_str(pb_user, nposm);
	}

	tbutton* widget = is_student? student_desc_widget_: caoch_desc_widget_;
	if (widget == nullptr) {
		std::string widget_id = is_student? "student_desc": "coach_desc";
		tbutton* button = find_widget<tbutton>(window_priv_, widget_id, false, true);
		connect_signal_mouse_left_click(
				*button
			, std::bind(
			&tkcoach::click_student_or_coach_desc
			, this, std::ref(*button), is_student));
		if (is_student) {
			student_desc_widget_ = button;
		} else {
			button->set_exclusive_text_font_color(color_to_uint32(font::GRAY_COLOR));
			caoch_desc_widget_ = button;
		}
		widget = button;
	}
	std::string desc_label;
	if (is_student) {
		desc_label = get_student_desc_str(nickname_label, goal_label);

	} else {
		desc_label = get_coach_desc_str(nickname_label, wkocoach.lesson());
	}
	widget->set_label(desc_label);
}

void tkcoach::click_student_or_coach_desc(tbutton& widget, bool is_student)
{
/*
	if (!is_coach_ && curr_layer_ == nposm) {
		SDL_Point cilck_point = calc_rect_center(widget.get_rect());
		std::string msg = _("wko^modify student or coach cannot in plan_layer");
		window_priv_->toast().start(cilck_point, nposm, msg);
		return;
	}
*/
	std::vector<gui2::tmenu::titem> items;
	int initial_sel = nposm;

	pb2::twkocoach* wkocoach = curr_wkocoach_pb_.mutable_wkocoach();
	int64_t curr_xx_uid = is_student? wkocoach->student_uid(): wkocoach->coach_uid();

	int user_size = users_pb_.users_size();
	for (int user_at = 0; user_at < user_size; user_at ++) {
		const pb2::tuser& pb_user = users_pb_.users(user_at);
		uint32_t rose_flags = pb_user.role_flags();
		if (is_student) {
			if ((rose_flags & truser::role_wkostudent) == 0) {
				continue;
			}
		} else {
			if ((rose_flags & truser::role_wkocoach) == 0) {
				continue;
			}
		}

		std::string desc = pb_user.nickname();
		if (is_student) {
			std::string goal_label = aplt::get_pb_user_training_goals_str(pb_user, nposm);
			desc += "\n" + goal_label;
		}
		// desc += ht::generate_format(goal_label, font::GRAY_COLOR, font::SIZE_SMALL);

		if (!items.empty()) {
			items.back().separator = true;
		}
		items.push_back(gui2::tmenu::titem(desc, user_at));
		if (pb_user.uid() == curr_xx_uid) {
			initial_sel = items.back().val;
		}
	}

	if (items.empty()) {
		utils::string_map symbols;

		int role = is_student? truser::role_wkostudent: truser::role_wkocoach;
		symbols["role"] = truser::role_name_from_role(role);
		std::string msg = vgettext2("No $role available. Please add a $role or enable the $role role in Profiles.", symbols);
		gui2::show_message(null_str, msg);
		return;
	}

	gui2::tmenu dlg(items, initial_sel, nullptr, true);
	dlg.show(widget.get_x(), widget.get_y() + widget.get_height() + 16 * gui2::twidget::hdpi_scale);
	if (dlg.get_retval() != gui2::twindow::OK) {
		return;
	}

	int cursel = dlg.selected_val();

	const pb2::tuser& pb_user = users_pb_.users(cursel);
	if (is_student) {
		wkocoach->set_student_uid(pb_user.uid());
		wkocoach->set_student_nickname(pb_user.nickname());

		wkocoach->mutable_training_goals()->CopyFrom(pb_user.student().training_goals());

	} else {
		wkocoach->set_coach_uid(pb_user.uid());
		wkocoach->set_coach_nickname(pb_user.nickname());
	}

	write_curr_wkocoach_pb3();

	std::string new_label;
	if (is_student) {
		new_label = get_student_desc_str(pb_user.nickname(), aplt::get_pb_user_training_goals_str(pb_user, nposm));
	} else {
		new_label = get_coach_desc_str(pb_user.nickname(), wkocoach->lesson());
	}
	widget.set_label(new_label);

	app_did_student_or_coach_changed(is_student);
}

std::string tkcoach::get_set_metrics_str_by_set2(bool is_pending_set, int set_at, const pb2::texercise_set& set, utils::string_map symbols) const
{
	symbols["NO"] = str_cast(set_at + 1);
	std::string desc = aplt::get_set_metrics_str_by_set(set);

	symbols["desc"] = desc;
	if (!is_pending_set) {
		return vgettext2("Set $NO: $desc", symbols);
	}
	return vgettext2("Wait finish: Set $NO $desc", symbols);
}

void tkcoach::cgfield_pre(int cgid, const std::string& val_widget_id, const std::string& cg_widget_id, tpanel& panel)
{
	VALIDATE(cgfields_.count(cgid) != 0, null_str);
	tcgfield& field = cgfields_.find(cgid)->second;

	VALIDATE(field.cg_widget == nullptr, null_str);

	tgrid& grid = panel.grid();
	twindow& window = *window_priv_;
	tbutton* button = nullptr;

	int cg_mode = tchip_group::mode_button;
	if (cgid == cgid_body_parts || cgid == cgid_target_muscles) {
		cg_mode = tchip_group::mode_toggle;
	}

	panel.set_border("bg_12_ffffff_4caf50");
	field.panel_widget = &panel;
	if (mode_ == kcoach_mode_plan) {
		VALIDATE(val_widget_id.empty(), null_str);

	} else if (mode_ == kcoach_mode_coach) {
		VALIDATE(!val_widget_id.empty(), null_str);

		// How does the toggle_panel widget value correspond to the collapsed state of the tag group? 
		// Reference: https://www.cswamp.com/post/138
		ttoggle_panel* toggle_panel = find_widget<ttoggle_panel>(&grid, "_cg_toggle_panel", false, true);
		toggle_panel->set_did_state_changed(std::bind(&tkcoach::cgfield_did_toggle_panel_state_changed, this, _1, std::ref(field)));
		toggle_panel->set_border(null_str);
		field.toggle_panel_widget = toggle_panel;

		tlabel* label = find_widget<tlabel>(&grid, val_widget_id, false, true);
		label->set_border("textbox");
		label->set_exclusive_text_font_color(color_to_uint32(font::PRIMARY_COLOR));
		// label->set_border("bg_12_f2f2f7");
		// label->set_border("bg_12_ffffff");
		field.val_widget = label;

		label = find_widget<tlabel>(&grid, "_cg_field_name", false, true);
		field.field_name_widget = label;

		field.toolbar_grid = find_widget<tgrid>(&grid, "_cg_toolbar_grid", false, true);
		if (cg_mode == tchip_group::mode_button) {
			field.val_widget->set_did_label_changed(std::bind(&tkcoach::cgfield_did_val_changed, this, std::ref(field)));

			button = find_widget<tbutton>(&grid, "_cg_undo", false, true);
			connect_signal_mouse_left_click(
					*button
				, std::bind(
				&tkcoach::cgfield_click_cg_undo
				, this, std::ref(*button), cgid));
			field.undo_widget = button;
			field.undo_widget->set_icon("misc/undo.png");

			button = find_widget<tbutton>(&grid, "_cg_edit", false, true);
			connect_signal_mouse_left_click(
					*button
				, std::bind(
				&tkcoach::cgfield_click_cg_edit
				, this, std::ref(*button), cgid));
			field.edit_widget = button;
			field.edit_widget->set_icon("misc/edit.png");

			button = find_widget<tbutton>(&grid, "_cg_paste", false, true);
			connect_signal_mouse_left_click(
					*button
				, std::bind(
				&tkcoach::cgfield_click_cg_paste
				, this, std::ref(*button), cgid));
			field.paste_widget = button;
			field.paste_widget->set_icon("misc/paste.png");

			button = find_widget<tbutton>(&grid, "_cg_copy", false, true);
			connect_signal_mouse_left_click(
					*button
				, std::bind(
				&tkcoach::cgfield_click_cg_copy
				, this, std::ref(*button), cgid));
			button->set_active(false);
			field.copy_widget = button;
			field.copy_widget->set_icon("misc/copy.png");

		} else {
			field.toolbar_grid->set_visible(twidget::INVISIBLE);
		}

		button = find_widget<tbutton>(&grid, "_cg_fold", false, true);
		connect_signal_mouse_left_click(
				*button
			, std::bind(
			&tkcoach::cgfield_click_cg_fold
			, this, std::ref(*button), cgid));
		// button->set_label(_("Tap blank area to collapse"));
		// button->set_icon("misc/fold_expand.png");
		button->set_border(null_str);
		button->set_exclusive_text_font_color(color_to_uint32(font::LOBBY_COLOR));
		// button->set_visible(twidget::INVISIBLE);
		field.fold_widget = button;

		timage* image = find_widget<timage>(&grid, "_cg_folded_flag", false, true);
		field.folded_flag_widget = image;
	}

	bool show_add_chip_always = false;
	bool show_mgr_chip = (mode_ == kcoach_mode_coach) && (cgid != cgid_summary_note);
	tchip_group* chip_group = new tchip_group(window, *find_widget<ttrack>(&grid, cg_widget_id, false, true), cg_mode, 
		show_add_chip_always, show_mgr_chip);

	bool curr_pb_dirty = false;
	pb2::twkocoach& wkocoach = *curr_wkocoach_pb_.mutable_wkocoach();

	int size = 0;
	std::string field_name_label;
	if (cgid == cgid_sleep_quality) {
		field_name_label = _("Sleep Quality");
		if (field.val_widget != nullptr) {
			field.val_widget->set_label(wkocoach.sleep_quality());
		}

		curr_pb_dirty = cgfield_prep_cg_widget(field, chip_group);

	} else if (cgid == cgid_pain) {
		field_name_label = _("Muscle/Joint Pain");
		if (field.val_widget != nullptr) {
			field.val_widget->set_label(wkocoach.pain());
		}

		curr_pb_dirty = cgfield_prep_cg_widget(field, chip_group);

	} else if (cgid == cgid_body_parts) {
		field_name_label = _("Body parts (Multi-select)");
		if (field.val_widget != nullptr) {
			field.val_widget->set_label(aplt::wkocoach_join_repeated(wkocoach, cgid));
		}

		curr_pb_dirty = cgfield_prep_cg_widget(field, chip_group);

	} else if (cgid == cgid_target_muscles) {
		field_name_label = _("Target Muscle Groups (Multi-select)");
		if (field.val_widget != nullptr) {
			field.val_widget->set_label(aplt::wkocoach_join_repeated(wkocoach, cgid));
		}

		curr_pb_dirty = cgfield_prep_cg_widget(field, chip_group);

	} else if (cgid == cgid_summary_note) {
		VALIDATE(false, null_str);

	} else if (cgid == cgid_status) {
		field_name_label = ht::generate_format("[1/3]", font::GRAY_COLOR);
		field_name_label.append(field.name);
		if (field.val_widget != nullptr) {
			field.val_widget->set_label(wkocoach.summary_status());
		}

		curr_pb_dirty = cgfield_prep_cg_widget(field, chip_group);

	} else if (cgid == cgid_performance) {
		field_name_label = ht::generate_format("[2/3]", font::GRAY_COLOR);
		field_name_label.append(field.name);
		if (field.val_widget != nullptr) {
			field.val_widget->set_label(wkocoach.summary_performance());
		}

		curr_pb_dirty = cgfield_prep_cg_widget(field, chip_group);

	} else if (cgid == cgid_homework) {
		field_name_label = ht::generate_format("[3/3]", font::GRAY_COLOR);
		field_name_label.append(field.name);
		if (field.val_widget != nullptr) {
			field.val_widget->set_label(wkocoach.summary_homework());
		}

		curr_pb_dirty = cgfield_prep_cg_widget(field, chip_group);

	} else if (cgid == cgid_ex_note) {
		field_name_label = _("Exercise Notes");
		// see: cgfield_reload_ex_note()

	} else {
		VALIDATE(false, null_str);
	}

	if (field.field_name_widget != nullptr) {
		field.field_name_widget->set_label(field_name_label);
	}

	chip_group->set_did_chip_clicked(std::bind(&tkcoach::cgfield_did_chip_clicked, this, _1, _2, _3, cgid));
	chip_group->set_did_chip_sel_changed(std::bind(&tkcoach::cgfield_did_chip_sel_changed, this, _1, _2, _3, cgid));
	chip_group->set_did_chip_will_erase(std::bind(&tkcoach::cgfield_did_chip_will_erase, this, _1, _2, _3, cgid));
	field.cg_widget = chip_group;

	if (mode_ == kcoach_mode_plan) {
		VALIDATE(val_widget_id.empty(), null_str);

		field.cg_widget->enter_or_exit_editable(true);
	}

	if (curr_pb_dirty) {
		saver_set_changed(saver_chip);
	}

	if (is_coach_) {
		VALIDATE(cgid != cgid_summary_note, null_str);
		cgfield_handle_fold(cgid, true, false);
	}
}

void get_freq_chip_names_vec(bool inc_common, int freq_chip_id, std::vector<std::string>& result)
{
	result.clear();
	if (inc_common) {
		const aplt::tchip_tpl& tpl = aplt::freq_chip_tpls.find(aplt::chip_common)->second;
		result = tpl.vec;
	}
	VALIDATE(aplt::freq_chip_tpls.count(freq_chip_id) != 0, null_str);
	const aplt::tchip_tpl& tpl = aplt::freq_chip_tpls.find(freq_chip_id)->second;
	result.insert(result.end(), tpl.vec.begin(), tpl.vec.end());
}

void tkcoach::cgfield_reload_ex_note()
{
	VALIDATE(curr_layer_ == phase_workout, null_str);

	tcgfield& field = cgfields_.find(cgid_ex_note)->second;
	field.validate_valid();

	bool curr_pb_dirty = false;
	pb2::twkocoach& wkocoach = *curr_wkocoach_pb_.mutable_wkocoach();

	// ex_note()
	pb2::texercise* ex = aplt::mutable_ex_from_ex_at(wkocoach, curr_layer_, curr_ex_at_);
	if (field.val_widget != nullptr) {
		field.val_widget->set_label(ex->ex_note());
	}

	// ex_note_tags()
	tchip_group* chip_group = field.cg_widget;
	chip_group->clear(false);

	std::vector<std::string> chip_names;
	int size = ex->ex_note_tags_size();
	if (size != 0) {
		for (int at = 0; at < size; at ++) {
			chip_group->insert_chip(ex->ex_note_tags(at), false);
		}

	} else {
		get_freq_chip_names_vec(true, aplt::chip_ex_note, chip_names);
		for (std::vector<std::string>::const_iterator it = chip_names.begin(); it != chip_names.end(); ++ it) {

			const std::string& name = *it;
			chip_group->insert_chip(name, false);
			ex->add_ex_note_tags(name);
		}
/*
		// + body parts
		for (std::vector<std::string>::const_iterator it = aplt::body_parts_vec.begin(); it != aplt::body_parts_vec.end(); ++ it) {
			const std::string& id = *it;
			const std::string& name = aplt::body_parts.find(id)->second.name;
			chip_group->insert_chip(name, false);
			ex->add_ex_note_tags(name);
		}
*/
		curr_pb_dirty = true;
	}
	VALIDATE(ex->ex_note_tags_size() == chip_group->chip_size(), null_str);

	cgfield_clear_undo_labels(field);

	if (curr_pb_dirty) {
		saver_set_changed(saver_chip);
	}
}

bool tkcoach::cgfield_prep_cg_widget(tcgfield& field, tchip_group* chip_group) const
{
	int cgid = field.id;

	// VALIDATE(field.cg_widget != nullptr, null_str);
	// tchip_group* chip_group = field.cg_widget;
	chip_group->clear(false);

	bool curr_pb_dirty = false;
	pb2::twkocoach& wkocoach = *curr_wkocoach_pb_.mutable_wkocoach();

	std::vector<std::string> chip_names;
	int size = 0;
	std::string field_name_label;
	if (cgid == cgid_sleep_quality) {
		size = wkocoach.sleep_quality_tags_size();
		if (size != 0) {
			for (int at = 0; at < size; at ++) {
				chip_group->insert_chip(wkocoach.sleep_quality_tags(at), false);
			}

		} else {
			// auto* sleep_quality_tags = curr_mutable_wkocoach.mutable_sleep_quality_tags();
			get_freq_chip_names_vec(true, aplt::chip_sleep_quality, chip_names);
			for (std::vector<std::string>::const_iterator it = chip_names.begin(); it != chip_names.end(); ++ it) {
				const std::string& name = *it;
				chip_group->insert_chip(name, false);
				wkocoach.add_sleep_quality_tags(name);
			}
			curr_pb_dirty = true;
		}
		VALIDATE(wkocoach.sleep_quality_tags_size() == chip_group->chip_size(), null_str);

	} else if (cgid == cgid_pain) {
		size = wkocoach.pain_tags_size();
		if (size != 0) {
			for (int at = 0; at < size; at ++) {
				chip_group->insert_chip(wkocoach.pain_tags(at), false);
			}

		} else {
			get_freq_chip_names_vec(true, aplt::chip_pain, chip_names);
			for (std::vector<std::string>::const_iterator it = chip_names.begin(); it != chip_names.end(); ++ it) {
				const std::string& name = *it;
				chip_group->insert_chip(name, false);
				wkocoach.add_pain_tags(name);
			}
/*
			// + body parts
			for (std::vector<std::string>::const_iterator it = aplt::body_parts_vec.begin(); it != aplt::body_parts_vec.end(); ++ it) {
				const std::string& id = *it;
				const std::string& name = aplt::body_parts.find(id)->second.name;
				chip_group->insert_chip(name, false);
				wkocoach.add_pain_tags(name);
			}
*/
			curr_pb_dirty = true;
		}
		VALIDATE(wkocoach.pain_tags_size() == chip_group->chip_size(), null_str);

	} else if (cgid == cgid_body_parts) {
		size = wkocoach.body_parts_tags_size();
		if (size != 0) {
			for (int at = 0; at < size; at ++) {
				chip_group->insert_chip(wkocoach.body_parts_tags(at), false);
			}

		} else {
			for (std::vector<std::string>::const_iterator it = aplt::body_parts_vec.begin(); it != aplt::body_parts_vec.end(); ++ it) {
				const std::string& id = *it;
				const std::string& name = aplt::body_parts.find(id)->second.name;
				chip_group->insert_chip(name, false);
				wkocoach.add_body_parts_tags(name);
			}
			curr_pb_dirty = true;
		}
		VALIDATE(wkocoach.body_parts_tags_size() == chip_group->chip_size(), null_str);

		if (is_coach_) {
			// sel body_parts-chip in current value.
			size = wkocoach.body_parts_size();
			const std::map<std::string, int>& chip_label_map = chip_group->chip_label_map();
			for (int at = 0; at < size; at ++) {
				std::string part = wkocoach.body_parts(at);
				if (chip_label_map.count(part) != 0) {
					chip_group->set_chip_sel(chip_label_map.find(part)->second, true);
				}
			}
		}

	} else if (cgid == cgid_target_muscles) {
		size = wkocoach.target_muscles_tags_size();
		if (size != 0) {
			for (int at = 0; at < size; at ++) {
				chip_group->insert_chip(wkocoach.target_muscles_tags(at), false);
			}

		} else {
			for (std::vector<std::string>::const_iterator it = aplt::target_muscles_vec.begin(); it != aplt::target_muscles_vec.end(); ++ it) {
				const std::string& id = *it;
				const std::string& name = aplt::target_muscles.find(id)->second.name;
				chip_group->insert_chip(name, false);
				wkocoach.add_target_muscles_tags(name);
			}
			curr_pb_dirty = true;
		}
		VALIDATE(wkocoach.target_muscles_tags_size() == chip_group->chip_size(), null_str);

		if (is_coach_) {
			// sel body_parts-chip in current value.
			size = wkocoach.target_muscles_size();
			const std::map<std::string, int>& chip_label_map = chip_group->chip_label_map();
			for (int at = 0; at < size; at ++) {
				std::string part = wkocoach.target_muscles(at);
				if (chip_label_map.count(part) != 0) {
					chip_group->set_chip_sel(chip_label_map.find(part)->second, true);
				}
			}
		}

	} else if (cgid == cgid_summary_note) {
		VALIDATE(false, null_str);

	} else if (cgid == cgid_status) {
		size = wkocoach.status_tags_size();
		if (size != 0) {
			for (int at = 0; at < size; at ++) {
				chip_group->insert_chip(wkocoach.status_tags(at), false);
			}

		} else {
			get_freq_chip_names_vec(true, aplt::chip_status, chip_names);
			for (std::vector<std::string>::const_iterator it = chip_names.begin(); it != chip_names.end(); ++ it) {
				const std::string& name = *it;
				chip_group->insert_chip(name, false);
				wkocoach.add_status_tags(name);
			}
			curr_pb_dirty = true;
		}
		VALIDATE(wkocoach.status_tags_size() == chip_group->chip_size(), null_str);

	} else if (cgid == cgid_performance) {
		size = wkocoach.performance_tags_size();
		if (size != 0) {
			for (int at = 0; at < size; at ++) {
				chip_group->insert_chip(wkocoach.performance_tags(at), false);
			}

		} else {
			get_freq_chip_names_vec(true, aplt::chip_performance, chip_names);
			for (std::vector<std::string>::const_iterator it = chip_names.begin(); it != chip_names.end(); ++ it) {
				const std::string& name = *it;
				chip_group->insert_chip(name, false);
				wkocoach.add_performance_tags(name);
			}
			curr_pb_dirty = true;
		}
		VALIDATE(wkocoach.performance_tags_size() == chip_group->chip_size(), null_str);

	} else if (cgid == cgid_homework) {
		size = wkocoach.homework_tags_size();
		if (size != 0) {
			for (int at = 0; at < size; at ++) {
				chip_group->insert_chip(wkocoach.homework_tags(at), false);
			}

		} else {
			get_freq_chip_names_vec(true, aplt::chip_homework, chip_names);
			for (std::vector<std::string>::const_iterator it = chip_names.begin(); it != chip_names.end(); ++ it) {
				const std::string& name = *it;
				chip_group->insert_chip(name, false);
				wkocoach.add_homework_tags(name);
			}
			curr_pb_dirty = true;
		}
		VALIDATE(wkocoach.homework_tags_size() == chip_group->chip_size(), null_str);

	} else if (cgid == cgid_ex_note) {
		field_name_label = _("Exercise Notes");
		// see: cgfield_reload_ex_note()

	} else {
		VALIDATE(false, null_str);
	}

	cgfield_clear_undo_labels(field);

	return curr_pb_dirty;
}

void tkcoach::cgfield_clear_undo_labels(tcgfield& field) const
{
	if (is_active_cg_toolbar_grid(field.id)) {
		field.clear_undo_labels();

	} else {
		VALIDATE(field.undo_widget == nullptr, null_str);
		VALIDATE(field.undo_labels.empty(), null_str);
	}
}

void tkcoach::cgfield_did_wkocoach_changed()
{
	bool curr_pb_dirty = false;
	for (std::map<int, tcgfield>::iterator it = cgfields_.begin(); it != cgfields_.end(); ++ it) {
		tcgfield& field = it->second;
		if (field.id == cgid_ex_note || field.id == cgid_summary_note) {
			continue;
		}
		if (cgfield_prep_cg_widget(field, field.cg_widget)) {
			curr_pb_dirty = true;
		}
	}

	if (curr_pb_dirty) {
		saver_set_changed(saver_chip);
	}
}

void tkcoach::cgfield_did_label_clicked(pb2::twkocoach& wkocoach, tchip_group& widget, const std::string& chip_label, int cgid)
{
	VALIDATE(mode_ == kcoach_mode_coach, null_str);

	VALIDATE(cgfields_.count(cgid) != 0, null_str);
	tcgfield& field = cgfields_.find(cgid)->second;
	field.validate_valid();
	VALIDATE(field.max_chars > 0, null_str);

	const int chip_label_chars = utils::utf8str_len(chip_label);
	const std::string label = field.val_widget->label();
	std::string value;
	bool overflow = false;
	if (cgid == cgid_sleep_quality) {
		value = wkocoach.sleep_quality();
		VALIDATE(label == value, null_str);
		if (utils::utf8str_len(value) + chip_label_chars <= field.max_chars) {
			value.append(chip_label);
			wkocoach.set_sleep_quality(value);
		} else {
			overflow = true;
		}

	} else if (cgid == cgid_pain) {
		value = wkocoach.pain();
		VALIDATE(label == value, null_str);
		if (utils::utf8str_len(value) + chip_label_chars <= field.max_chars) {
			value.append(chip_label);
			wkocoach.set_pain(value);
		} else {
			overflow = true;
		}

	} else if (cgid == cgid_summary_note) {
		VALIDATE(false, null_str);

	} else if (cgid == cgid_status) {
		value = wkocoach.summary_status();
		VALIDATE(label == value, null_str);
		if (utils::utf8str_len(value) + chip_label_chars <= field.max_chars) {
			value.append(chip_label);
			wkocoach.set_summary_status(value);
		} else {
			overflow = true;
		}

	} else if (cgid == cgid_performance) {
		value = wkocoach.summary_performance();
		VALIDATE(label == value, null_str);
		if (utils::utf8str_len(value) + chip_label_chars <= field.max_chars) {
			value.append(chip_label);
			wkocoach.set_summary_performance(value);
		} else {
			overflow = true;
		}

	} else if (cgid == cgid_homework) {
		value = wkocoach.summary_homework();
		VALIDATE(label == value, null_str);
		if (utils::utf8str_len(value) + chip_label_chars <= field.max_chars) {
			value.append(chip_label);
			wkocoach.set_summary_homework(value);
		} else {
			overflow = true;
		}

	} else if (cgid == cgid_ex_note) {
		pb2::texercise* ex = aplt::mutable_ex_from_ex_at(wkocoach, curr_layer_, curr_ex_at_);
		value = ex->ex_note();
		VALIDATE(label == value, null_str);
		if (utils::utf8str_len(value) + chip_label_chars <= field.max_chars) {
			value.append(chip_label);
			ex->set_ex_note(value);
		} else {
			overflow = true;
		}

	} else {
		VALIDATE(false, null_str);
	}

	if (!overflow) {
		field.push_undo_label(chip_label);

		field.val_widget->set_label(value);
		saver_set_changed(saver_chip);
	} else {
		window_priv_->toast().start(calc_rect_center(field.cg_widget->track().get_rect()), ttoast::ts_type_auto,
			_("Adding this tag will exceed the character limit."));
	}
}

bool tkcoach::verify_new_chip_label(const std::string& label, const std::map<std::string, int>& chip_label_map, int cgid) const
{
	if (label.empty()) {
		return false;
	}
	if (chip_label_map.count(label) != 0) {
		return false;
	}
	return true;
}

void tkcoach::cgfield_did_chip_clicked(tchip_group& widget, const tchip_group::tchip& chip, int chip_at, int cgid)
{
	pb2::twkocoach& wkocoach = *curr_wkocoach_pb_.mutable_wkocoach();
	if (chip_at != tchip_group::add_chip_at) {
		cgfield_did_label_clicked(wkocoach, widget, chip.label, cgid);
		return;
	}

	VALIDATE(cgfields_.count(cgid) != 0, null_str);
	tcgfield& field = cgfields_.find(cgid)->second;
	field.validate_valid();

	utils::string_map symbols;

	symbols["name"] = field.name;
	std::string title = vgettext2("wko^Add $name chip", symbols);
	std::string prefix;

	std::string placeholder;
	const std::string initial;
#define MAX_ADD_CHIP_LABEL_CHARS	16
	int max_chars = MAX_ADD_CHIP_LABEL_CHARS;
	std::string remark;

	std::vector<std::pair<std::string, std::string> > freq_vals;

	const std::map<std::string, int>& chip_label_map = widget.chip_label_map();

	bool inc_common = true;
	int freq_chip_id = nposm;

	if (cgid == cgid_sleep_quality) {
		freq_chip_id = aplt::chip_sleep_quality;

	} else if (cgid == cgid_pain) {
		freq_chip_id = aplt::chip_pain;

	} else if (cgid == cgid_body_parts) {
		for (std::vector<std::string>::const_iterator it = aplt::body_parts_vec.begin(); it != aplt::body_parts_vec.end(); ++ it) {
			const std::string& id = *it;
			const std::string& name = aplt::body_parts.find(id)->second.name;
			if (chip_label_map.count(name) != 0) {
				continue;
			}
			freq_vals.push_back(std::make_pair(name, null_str));
		}

	} else if (cgid == cgid_target_muscles) {
		for (std::vector<std::string>::const_iterator it = aplt::target_muscles_vec.begin(); it != aplt::target_muscles_vec.end(); ++ it) {
			const std::string& id = *it;
			const std::string& name = aplt::target_muscles.find(id)->second.name;
			if (chip_label_map.count(name) != 0) {
				continue;
			}
			freq_vals.push_back(std::make_pair(name, null_str));
		}

	} else if (cgid == cgid_summary_note) {
		VALIDATE(false, null_str);

	} else if (cgid == cgid_status) {
		freq_chip_id = aplt::chip_status;

	} else if (cgid == cgid_performance) {
		freq_chip_id = aplt::chip_performance;

	} else if (cgid == cgid_homework) {
		freq_chip_id = aplt::chip_homework;

	} else if (cgid == cgid_ex_note) {
		freq_chip_id = aplt::chip_ex_note;

	} else {
		VALIDATE(false, null_str);
	}

	std::vector<std::string> chip_names;
	if (freq_chip_id != nposm) {
		get_freq_chip_names_vec(inc_common, freq_chip_id, chip_names);

		for (std::vector<std::string>::const_iterator it = chip_names.begin(); it != chip_names.end(); ++ it) {
			const std::string& name = *it;
			if (chip_label_map.count(name) != 0) {
				continue;
			}
			freq_vals.push_back(std::make_pair(name, null_str));
		}
/*
		if (cgid == cgid_pain || cgid == cgid_ex_note) {
			for (std::vector<std::string>::const_iterator it = aplt::body_parts_vec.begin(); it != aplt::body_parts_vec.end(); ++ it) {
				const std::string& id = *it;
				const std::string& name = aplt::body_parts.find(id)->second.name;
				if (chip_label_map.count(name) != 0) {
					continue;
				}
				freq_vals.push_back(std::make_pair(name, null_str));
			}
		}
*/
	}

	std::string new_label;
	{
		gui2::tedit_box_param param(title, prefix, placeholder, initial, remark, null_str, _("OK"), max_chars, gui2::tedit_box_param::show_cancel);
		param.freq_vals = freq_vals;
		param.did_text_changed = std::bind(&tkcoach::verify_new_chip_label, this, _1, std::ref(chip_label_map), cgid);
		{
			gui2::tedit_box dlg(param);
			// it is in landscape, on android/ios, soft-keyboard is almost height.
			dlg.show(nposm, window_priv_->get_height() / 5); // / 5
			if (dlg.get_retval() != gui2::twindow::OK) {
				return;
			}
		}
		new_label = param.result;
	}

	VALIDATE(chip_label_map.count(new_label) == 0, null_str);

	widget.insert_chip(new_label, false);
	if (cgid == cgid_sleep_quality) {
		wkocoach.add_sleep_quality_tags(new_label);
		VALIDATE(widget.chip_size() == wkocoach.sleep_quality_tags_size(), null_str);

	} else if (cgid == cgid_pain) {
		wkocoach.add_pain_tags(new_label);
		VALIDATE(widget.chip_size() == wkocoach.pain_tags_size(), null_str);

	} else if (cgid == cgid_body_parts) {
		wkocoach.add_body_parts_tags(new_label);
		VALIDATE(widget.chip_size() == wkocoach.body_parts_tags_size(), null_str);

	} else if (cgid == cgid_target_muscles) {
		wkocoach.add_target_muscles_tags(new_label);
		VALIDATE(widget.chip_size() == wkocoach.target_muscles_tags_size(), null_str);

	} else if (cgid == cgid_status) {
		wkocoach.add_status_tags(new_label);
		VALIDATE(widget.chip_size() == wkocoach.status_tags_size(), null_str);

	} else if (cgid == cgid_performance) {
		wkocoach.add_performance_tags(new_label);
		VALIDATE(widget.chip_size() == wkocoach.performance_tags_size(), null_str);

	} else if (cgid == cgid_homework) {
		wkocoach.add_homework_tags(new_label);
		VALIDATE(widget.chip_size() == wkocoach.homework_tags_size(), null_str);

	} else if (cgid == cgid_ex_note) {
		VALIDATE(curr_layer_ == phase_workout, null_str);

		pb2::texercise* ex = aplt::mutable_ex_from_ex_at(wkocoach, curr_layer_, curr_ex_at_);
		ex->add_ex_note_tags(new_label);
		VALIDATE(widget.chip_size() == ex->ex_note_tags_size(), null_str);

	} else {
		VALIDATE(false, null_str);
	}

	saver_set_changed(saver_chip);
}

void tkcoach::cgfield_did_chip_sel_changed(tchip_group& widget, const tchip_group::tchip& chip, int chip_at, int cgid)
{
	VALIDATE(mode_ == kcoach_mode_coach, null_str);

	pb2::twkocoach& wkocoach = *curr_wkocoach_pb_.mutable_wkocoach();

	VALIDATE(cgfields_.count(cgid) != 0, null_str);
	tcgfield& field = cgfields_.find(cgid)->second;
	field.validate_valid();

	{
		const std::string label = field.val_widget->label();
		if (game_config::os == os_windows) {
			VALIDATE(label == aplt::wkocoach_join_repeated(wkocoach, cgid), null_str);
		}
	}

	bool erased = false;
	bool inserted = chip.sel();
	int size = 0;
	std::string value;
	if (cgid == cgid_body_parts) {
		size = wkocoach.body_parts_size();
		for (int at = 0; at < size; ++ at) {
			if (wkocoach.body_parts(at) == chip.label) {
				if (!chip.sel()) {
					wkocoach.mutable_body_parts()->DeleteSubrange(at, 1);
					erased = true;
				} else {
					inserted = false;
				}
				break;
			}
		}
		if (inserted) {
			VALIDATE(chip.sel(), null_str);
			wkocoach.add_body_parts(chip.label);
		}

	} else if (cgid == cgid_target_muscles) {
		size = wkocoach.target_muscles_size();
		for (int at = 0; at < size; ++ at) {
			if (wkocoach.target_muscles(at) == chip.label) {
				if (!chip.sel()) {
					wkocoach.mutable_target_muscles()->DeleteSubrange(at, 1);
					erased = true;
				} else {
					inserted = false;
				}
				break;
			}
		}
		if (inserted) {
			VALIDATE(chip.sel(), null_str);
			wkocoach.add_target_muscles(chip.label);
		}

	} else {
		VALIDATE(false, null_str);
	}

	if (game_config::os == os_windows) {
		if (chip.sel()) {
			VALIDATE(inserted, null_str);
		} else {
			VALIDATE(erased, null_str);
		}
	}

	if (inserted || erased) {
		value = aplt::wkocoach_join_repeated(wkocoach, cgid);
		field.val_widget->set_label(value);
		saver_set_changed(saver_chip);
	}
}

bool tkcoach::cgfield_did_chip_will_erase(tchip_group& widget, const tchip_group::tchip& chip, int chip_at, int cgid)
{
	VALIDATE(cgfields_.count(cgid) != 0, null_str);
	tcgfield& field = cgfields_.find(cgid)->second;
	field.validate_valid();

	utils::string_map symbols;
	const std::string& label = chip.label;
	pb2::twkocoach& wkocoach = *curr_wkocoach_pb_.mutable_wkocoach();

	bool val_label_dirty = false;
	int size = 0;
	bool erased = false;
	if (cgid == cgid_sleep_quality) {
		size = wkocoach.sleep_quality_tags_size();
		for (int at = 0; at < size; ++ at) {
			if (wkocoach.sleep_quality_tags(at) == label) {
				wkocoach.mutable_sleep_quality_tags()->DeleteSubrange(at, 1);
				erased = true;
				break;
			}
		}
		VALIDATE(wkocoach.sleep_quality_tags_size() == widget.chip_size() - 1, null_str);

	} else if (cgid == cgid_pain) {
		size = wkocoach.pain_tags_size();
		for (int at = 0; at < size; ++ at) {
			if (wkocoach.pain_tags(at) == label) {
				wkocoach.mutable_pain_tags()->DeleteSubrange(at, 1);
				erased = true;
				break;
			}
		}
		VALIDATE(wkocoach.pain_tags_size() == widget.chip_size() - 1, null_str);

	} else if (cgid == cgid_body_parts) {
		// 1/2: body_parts
		size = wkocoach.body_parts_size();
		for (int at = 0; at < size; ++ at) {
			if (wkocoach.body_parts(at) == label) {
				symbols["label"] = label;
				std::string msg = vgettext2("erase a chip, do erase $label in val?", symbols);
				if (gui2::show_message2(null_str, msg, gui2::tmessage::yes_no_buttons) != gui2::twindow::OK) {
					return false;
				} else {
					wkocoach.mutable_body_parts()->DeleteSubrange(at, 1);
					val_label_dirty = true;
				}
				break;
			}
		}

		// 2/2: body_parts_tags
		size = wkocoach.body_parts_tags_size();
		for (int at = 0; at < size; ++ at) {
			if (wkocoach.body_parts_tags(at) == label) {
				wkocoach.mutable_body_parts_tags()->DeleteSubrange(at, 1);
				erased = true;
				break;
			}
		}
		VALIDATE(wkocoach.body_parts_tags_size() == widget.chip_size() - 1, null_str);

	} else if (cgid == cgid_target_muscles) {
		// 1/2: target_muscles
		size = wkocoach.target_muscles_size();
		for (int at = 0; at < size; ++ at) {
			if (wkocoach.target_muscles(at) == label) {
				symbols["label"] = label;
				std::string msg = vgettext2("erase a chip, do erase $label in val?", symbols);
				if (gui2::show_message2(null_str, msg, gui2::tmessage::yes_no_buttons) != gui2::twindow::OK) {
					return false;
				} else {
					wkocoach.mutable_target_muscles()->DeleteSubrange(at, 1);
					val_label_dirty = true;
				}
				break;
			}
		}

		// 1/2: target_muscles_tags
		size = wkocoach.target_muscles_tags_size();
		for (int at = 0; at < size; ++ at) {
			if (wkocoach.target_muscles_tags(at) == label) {
				wkocoach.mutable_target_muscles_tags()->DeleteSubrange(at, 1);
				erased = true;
				break;
			}
		}
		VALIDATE(wkocoach.target_muscles_tags_size() == widget.chip_size() - 1, null_str);

	} else if (cgid == cgid_summary_note) {
		VALIDATE(false, null_str);

	} else if (cgid == cgid_status) {
		size = wkocoach.status_tags_size();
		for (int at = 0; at < size; ++ at) {
			if (wkocoach.status_tags(at) == label) {
				wkocoach.mutable_status_tags()->DeleteSubrange(at, 1);
				erased = true;
				break;
			}
		}
		VALIDATE(wkocoach.status_tags_size() == widget.chip_size() - 1, null_str);

	} else if (cgid == cgid_performance) {
		size = wkocoach.performance_tags_size();
		for (int at = 0; at < size; ++ at) {
			if (wkocoach.performance_tags(at) == label) {
				wkocoach.mutable_performance_tags()->DeleteSubrange(at, 1);
				erased = true;
				break;
			}
		}
		VALIDATE(wkocoach.performance_tags_size() == widget.chip_size() - 1, null_str);

	} else if (cgid == cgid_homework) {
		size = wkocoach.homework_tags_size();
		for (int at = 0; at < size; ++ at) {
			if (wkocoach.homework_tags(at) == label) {
				wkocoach.mutable_homework_tags()->DeleteSubrange(at, 1);
				erased = true;
				break;
			}
		}
		VALIDATE(wkocoach.homework_tags_size() == widget.chip_size() - 1, null_str);

	} else if (cgid == cgid_ex_note) {
		VALIDATE(curr_layer_ == phase_workout, null_str);

		pb2::texercise* ex = aplt::mutable_ex_from_ex_at(wkocoach, curr_layer_, curr_ex_at_);
		size = ex->ex_note_tags_size();
		for (int at = 0; at < size; ++ at) {
			if (ex->ex_note_tags(at) == label) {
				ex->mutable_ex_note_tags()->DeleteSubrange(at, 1);
				erased = true;
				break;
			}
		}
		VALIDATE(ex->ex_note_tags_size() == widget.chip_size() - 1, null_str);

	} else {
		VALIDATE(false, null_str);
	}
	VALIDATE(erased, null_str);

	if (val_label_dirty) {
		std::string value = aplt::wkocoach_join_repeated(wkocoach, cgid);
		field.val_widget->set_label(value);
	}

	saver_set_changed(saver_chip);
	return true;
}

void tkcoach::cgfield_click_cg_undo(tbutton& widget, int cgid)
{
	VALIDATE(cgfields_.count(cgid) != 0, null_str);
	tcgfield& field = cgfields_.find(cgid)->second;
	field.validate_valid(cgid == cgid_summary_note);
	VALIDATE(field.val_widget != nullptr, null_str);

	pb2::twkocoach& wkocoach = *curr_wkocoach_pb_.mutable_wkocoach();

	VALIDATE(!field.undo_labels.empty(), null_str);

	const std::string& label = field.val_widget->label();
	const std::string& hit_tag = field.undo_labels.back();
	size_t pos = label.rfind(hit_tag);
	VALIDATE(label.size() == pos + hit_tag.size(), null_str);

	cgfield_set_new_label(wkocoach, field, label.substr(0, pos));
	// field.val_widget->set_label(label.substr(0, pos));

	field.undo_labels.pop_back();
	if (!field.undo_labels.empty()) {
		field.update_not_empty_undo_label();

	} else {
		field.clear_undo_labels();
	}

	saver_set_changed(saver_chip);
}

bool tkcoach::cgfield_verify_cg_value(const std::string& label, int cgid, const std::string& initial) const
{
	if (label.empty()) {
/*
		if (cgid == cgid_summary_note) {
			return false;
		}
*/
	}

	if (label == initial) {
		return false;
	}
	return true;
}

void tkcoach::cgfield_click_cg_edit(tbutton& widget, int cgid)
{
	VALIDATE(cgfields_.count(cgid) != 0, null_str);
	tcgfield& field = cgfields_.find(cgid)->second;
	field.validate_valid(cgid == cgid_summary_note);
	VALIDATE(field.val_widget != nullptr, null_str);

	pb2::twkocoach& wkocoach = *curr_wkocoach_pb_.mutable_wkocoach();

	utils::string_map symbols;

	symbols["name"] = field.name;
	std::string title = vgettext2("wko^Edit $name value", symbols);
	std::string prefix;

	std::string placeholder;
	const std::string initial = field.val_widget->label();

	VALIDATE(field.max_chars > 0, null_str);
	int max_chars = field.max_chars;
	std::string remark;

	std::vector<std::pair<std::string, std::string> > freq_vals;


	std::string new_label;
	{
		gui2::tedit_box_param param(title, prefix, placeholder, initial, remark, null_str, _("OK"), max_chars, gui2::tedit_box_param::show_cancel, true);
		param.freq_vals = freq_vals;
		param.did_text_changed = std::bind(&tkcoach::cgfield_verify_cg_value, this, _1, cgid, std::ref(initial));
		{
			gui2::tedit_box dlg(param);
			// it is in landscape, on android/ios, soft-keyboard is almost height.
			dlg.show(nposm, window_priv_->get_height() / 30); // / 5
			if (dlg.get_retval() != gui2::twindow::OK) {
				return;
			}
		}
		new_label = param.result;
	}

	cgfield_set_new_label(wkocoach, field, new_label);
	cgfield_clear_undo_labels(field);

	saver_set_changed(saver_chip);
}

void tkcoach::cgfield_set_new_label(pb2::twkocoach& wkocoach, tcgfield& field, const std::string& new_label)
{
	VALIDATE(field.val_widget->label() != new_label, null_str);

	int cgid = field.id;
	if (cgid == cgid_sleep_quality) {
		wkocoach.set_sleep_quality(new_label);

	} else if (cgid == cgid_pain) {
		wkocoach.set_pain(new_label);

	} else if (cgid == cgid_body_parts) {
		VALIDATE(false, null_str);

	} else if (cgid == cgid_target_muscles) {
		VALIDATE(false, null_str);

	} else if (cgid == cgid_summary_note) {
		VALIDATE(wkocoach.use_single_summary(), null_str);
		wkocoach.set_summary_note(new_label);

	} else if (cgid == cgid_status) {
		wkocoach.set_summary_status(new_label);

	} else if (cgid == cgid_performance) {
		wkocoach.set_summary_performance(new_label);

	} else if (cgid == cgid_homework) {
		wkocoach.set_summary_homework(new_label);

	} else if (cgid == cgid_ex_note) {
		VALIDATE(curr_layer_ == phase_workout, null_str);

		pb2::texercise* ex = aplt::mutable_ex_from_ex_at(wkocoach, curr_layer_, curr_ex_at_);
		ex->set_ex_note(new_label);

	} else {
		VALIDATE(false, null_str);
	}

	// must first modify wkocoach, then field.val_widget.
	// -- in tkcoach::cgfield_did_val_changed(...), call
	//     cgfields_.find(cgid_summary_note)->second.val_widget->set_label(health_pb_.get_wkocoach_summary_note2(wkocoach));
	//    require wkocoach's 3summary_note are right.
	field.val_widget->set_label(new_label);
}

void tkcoach::cgfield_click_cg_paste(tbutton& widget, int cgid)
{
	// if (SDL_HasClipboardText()) {

	VALIDATE(cgfields_.count(cgid) != 0, null_str);
	tcgfield& field = cgfields_.find(cgid)->second;
	field.validate_valid(cgid == cgid_summary_note);
	VALIDATE(field.val_widget != nullptr, null_str);

	pb2::twkocoach& wkocoach = *curr_wkocoach_pb_.mutable_wkocoach();

	char* text = SDL_GetClipboardText();
	std::string toast_msg;
	if (text == nullptr) {
		toast_msg = _("Clipboard is empty");
		toast_msg.append("[1]");
	}

	std::string new_label;
	
	if (toast_msg.empty()) {
		new_label = text;
		if (new_label.empty()) {
			toast_msg = _("Clipboard is empty, nothing to paste");

		} else if (field.val_widget->label() == new_label) {
			toast_msg = _("The content is the same, do not paste.");
		}
	}

	SDL_free(text);
	if (!toast_msg.empty()) {
		window_priv_->toast().start(calc_rect_center(widget.get_rect()), ttoast::ts_type_auto, toast_msg);
		return;
	}

	if (gui2::show_message2(field.name, _("Overwrite current content?"), gui2::tmessage::yes_no_buttons) != gui2::twindow::OK) {
		return;
	}

	VALIDATE(!new_label.empty(), null_str);
	VALIDATE(field.max_chars > 0, null_str);
	new_label = utils::truncate_to_max_chars(new_label.c_str(), new_label.size(), field.max_chars);

	cgfield_set_new_label(wkocoach, field, new_label);
	cgfield_clear_undo_labels(field);

	toast_msg = _("Pasted and overwritten");
	window_priv_->toast().start(calc_rect_center(widget.get_rect()), ttoast::ts_type_auto, toast_msg);

	saver_set_changed(saver_chip);

	// write_file(game_config::preferences_dir + "/saves/clipboard.data", text, SDL_strlen(text));
}

void tkcoach::cgfield_click_cg_copy(tbutton& widget, int cgid)
{
	VALIDATE(cgfields_.count(cgid) != 0, null_str);
	tcgfield& field = cgfields_.find(cgid)->second;
	field.validate_valid(cgid == cgid_summary_note);
	VALIDATE(field.val_widget != nullptr, null_str);

	pb2::twkocoach& wkocoach = *curr_wkocoach_pb_.mutable_wkocoach();

	std::string label;

	if (cgid == cgid_sleep_quality) {
		label = wkocoach.sleep_quality();

	} else if (cgid == cgid_pain) {
		label = wkocoach.pain();

	} else if (cgid == cgid_body_parts) {
		// label = wkocoach.body_parts_size();

	} else if (cgid == cgid_target_muscles) {
		// VALIDATE(false, null_str);

	} else if (cgid == cgid_summary_note) {
		// label = wkocoach.summary_note();
		label = health_pb_.get_wkocoach_summary_note2(wkocoach);

	} else if (cgid == cgid_status) {
		label = wkocoach.summary_status();

	} else if (cgid == cgid_performance) {
		label = wkocoach.summary_performance();

	} else if (cgid == cgid_homework) {
		label = wkocoach.summary_homework();

	} else if (cgid == cgid_ex_note) {
		VALIDATE(curr_layer_ == phase_workout, null_str);

		pb2::texercise* ex = aplt::mutable_ex_from_ex_at(wkocoach, curr_layer_, curr_ex_at_);
		label = ex->ex_note();

	} else {
		VALIDATE(false, null_str);
	}

	VALIDATE(!label.empty(), null_str);

	std::string msg = _("Copied to clipboard");
	window_priv_->toast().start(calc_rect_center(widget.get_rect()), ttoast::ts_type_auto, msg);

	SDL_SetClipboardText(label.c_str());
}

void tkcoach::cgfield_did_val_changed(const tcgfield& field)
{
	VALIDATE(field.id != cgid_summary_note, null_str);
	VALIDATE(field.val_widget != nullptr, null_str);
	VALIDATE(field.copy_widget != nullptr, null_str);

	const std::string& label = field.val_widget->label();
	field.copy_widget->set_active(!label.empty());

	if (is_snote_3cgid(field.id) && !disable_set_snote_val_) {
		const pb2::twkocoach& wkocoach = curr_wkocoach_pb_.wkocoach();
		VALIDATE(!wkocoach.use_single_summary(), null_str);
		cgfields_.find(cgid_summary_note)->second.val_widget->set_label(health_pb_.get_wkocoach_summary_note2(wkocoach));
	}
}

void tkcoach::cgfield_handle_fold(int cgid, bool fold, bool validate_toggle_panel)
{
	VALIDATE(cgfields_.count(cgid) != 0, null_str);
	tcgfield& field = cgfields_.find(cgid)->second;
	field.validate_valid();
	VALIDATE(field.val_widget != nullptr, null_str);

	if (fold) {
		VALIDATE(!field.is_folded, null_str);
	} else {
		VALIDATE(field.is_folded, null_str);
	}
	field.is_folded = !field.is_folded;

	twidget::tvisible visible = field.is_folded? twidget::INVISIBLE: twidget::VISIBLE;

	if (field.cg_widget->mode() == tchip_group::mode_button) {
		field.toolbar_grid->set_visible(visible);
	}
	field.cg_widget->mutable_track().set_visible(visible);

	// field.fold_widget->set_active(!field.is_folded);
	field.fold_widget->set_visible(field.is_folded? twidget::INVISIBLE: twidget::VISIBLE);
	field.folded_flag_widget->set_visible(field.is_folded? twidget::VISIBLE: twidget::INVISIBLE);

	std::string border = field.is_folded? "bg_12_ffffff": "bg_12_ffffff_4caf50";
	field.panel_widget->set_border(border);

	if (field.is_folded) {
		if (validate_toggle_panel) {
			VALIDATE(field.toggle_panel_widget->get_value(), null_str);
		}
		field.toggle_panel_widget->set_value(false);
	}
}

void tkcoach::cgfield_click_cg_fold(tbutton& widget, int cgid)
{
	VALIDATE(cgfields_.count(cgid) != 0, null_str);
	tcgfield& field = cgfields_.find(cgid)->second;

	bool desire_fold = !field.is_folded;
	cgfield_handle_fold(cgid, desire_fold);

	if (desire_fold) {
		return;
	}

	if (cgid <= cgid_max_prep_phase) {
		for (int at = 0; at <= cgid_max_prep_phase; at ++) {
			if (at == cgid) {
				continue;
			}
			tcgfield& that = cgfields_.find(at)->second;
			if (!that.is_folded) {
				cgfield_handle_fold(at, true);
			}
		}

	} else if (is_snote_3cgid(cgid)) {
		for (int at = 0; at <= cgid_count; at ++) {
			if (at == cgid) {
				continue;
			}
			if (!is_snote_3cgid(at)) {
				continue;
			}
			tcgfield& that = cgfields_.find(at)->second;
			if (!that.is_folded) {
				cgfield_handle_fold(at, true);
			}
		}
	}
}

void tkcoach::cgfield_did_toggle_panel_state_changed(ttoggle_panel& widget, tcgfield& field)
{
	VALIDATE(is_coach_, null_str);
	VALIDATE(field.is_folded, null_str);

	cgfield_click_cg_fold(*field.fold_widget, field.id);
}

bool tkcoach::check_wokout_started_for_23phase(const SDL_Point& click_point)
{
	if (!is_coach_) {
		return true;
	}
	if (curr_layer_ != phase_workout && curr_layer_ != phase_summary) {
		return true;
	}

	const pb2::twkocoach& wkocoach = curr_wkocoach_pb_.wkocoach();
	if (wkocoach.start_time() == nposm) {
		std::string msg = _("wko^please click start_workout first");
		// gui2::show_message(null_str, msg);

		// gui2::ttoast_default_slot slot;
		window_priv_->toast().start(click_point, nposm, msg);

		return false;
	}

	return true;
}

void tkcoach::zero_next_finish_set_active_ticks()
{
	VALIDATE(next_finish_set_active_ticks_ != 0, null_str);
	next_finish_set_active_ticks_ = 0;
}

/*
//
// prep layer
//
void tkcoachc::did_sleep_quality_report_changed(treport& report, ttoggle_button& row)
{
	// workout_result_.sleep_quality = uint64_2_int(row.cookie());
}

void tkcoachc::did_pain_report_changed(treport& report, ttoggle_button& row)
{
	// workout_result_.pain = uint64_2_int(row.cookie());
}

void tkcoachc::did_target_muscle_chip_changed(tchip_group& widget, tchip_group::tchip& chip)
{
}

pb2::texercise* tkcoachc::mutable_ex_from_ex_at(int phase, int ex_at)
{
	pb2::twkocoach* curr_wkocoach = curr_wkocoach_pb_.mutable_wkocoach();
	pb2::texercise* ex = nullptr;
	if (phase == phase_prep) {
		VALIDATE(ex_at >= 0 && ex_at < curr_wkocoach->prep_exs_size(), null_str);
		ex = curr_wkocoach->mutable_prep_exs(ex_at);

	} else if (phase == phase_workout) {
		VALIDATE(ex_at >= 0 && ex_at < curr_wkocoach->workout_exs_size(), null_str);
		ex = curr_wkocoach->mutable_workout_exs(ex_at);

	} else {
		VALIDATE(phase == phase_summary, null_str);
		VALIDATE(ex_at >= 0 && ex_at < curr_wkocoach->summary_exs_size(), null_str);
		ex = curr_wkocoach->mutable_summary_exs(ex_at);
	}
	return ex;
}
*/

bool tkcoach::can_continue_if_save_set_active(const std::string& action, bool* pop_up) const
{
	VALIDATE(!action.empty(), null_str);

	if (pop_up != nullptr) {
		*pop_up = false;
	}
	if (!is_coach_) {
		return true;
	}

	if (curr_layer_ == nposm) {
		return true;
	}

	if (disable_warning_save_set_) {
		return true;
	}

	tbutton& widget = *workout_save_set_;
	if (widget.get_visible() == twidget::VISIBLE && widget.get_active()) {
		if (pop_up != nullptr) {
			*pop_up = true;
		}

		utils::string_map symbols;
		symbols["action"] = action;
		std::string msg = vgettext2("Unsaved changes in this set. If you $action now, your changes will be lost.", symbols);

		if (gui2::show_message2(i18n::freq_msgstr(i18n::msgid_unsaved_changes), msg, 
			gui2::tmessage::yes_no_buttons, null_str, null_str,
			vgettext2("Discard and $action", symbols), _("Continue Editing")) != gui2::twindow::OK) {
			return false;
		}
		widget.set_active(false);
	}
	return true;
}

void tkcoach::update_finish_set_ui(const pb2::texercise& ex) const
{
	VALIDATE(is_coach_, null_str);
	tbutton& widget = *workout_finish_set_;
	VALIDATE(widget.get_visible() == twidget::VISIBLE, null_str);

	bool active = next_finish_set_active_ticks_ == 0;
	widget.set_active(active);

	std::string label;
	std::string border;
	utils::string_map symbols;
	if (active) {
		symbols["actual"] = str_cast(ex.actual_sets_size() + 1);
		label = vgettext2("Finish this set (Saves as Set $actual)", symbols);
		// label = ht::generate_format(label, color_to_uint32(font::BIGMAP_COLOR));
		border = "bg_12_0d3e2b";

	} else {
		uint32_t now = SDL_GetTicks();
		int seconds = 0;
		if (now < next_finish_set_active_ticks_) {
			seconds = (next_finish_set_active_ticks_ - now) / 1000;
		}
		symbols["actual"] = str_cast(ex.actual_sets_size());
		symbols["sec"] = str_cast(seconds + 1);
		label = vgettext2("Recorded Set $actual ($sec)", symbols);
		label = ht::generate_format(label, color_to_uint32(font::BIGMAP_COLOR));
		// border = "bg_12_e8f5e9";
		border = "bg_12_0d3e2b";
	}

	widget.set_label(label);
	widget.set_border(border);
}

void tkcoach::update_save_set_ui(const pb2::texercise& ex) const
{
	VALIDATE(is_coach_, null_str);
	tbutton& widget = *workout_save_set_;
	VALIDATE(widget.get_visible() == twidget::VISIBLE, null_str);

	bool unfinished = ex.actual_sets_size() < ex.planned_sets_size();

	bool active = true;
	// if (unfinished || fold_set_list_) {
	if (unfinished) {
		active = false;
	} else {
		active = !aplt::is_pb_ex_set_equal(ex.tmp_set(), ex.actual_sets(curr_set_at_));
	}

	widget.set_label(unfinished? auto_save_set_msgstr_: manual_save_set_msgstr_);
	widget.set_active(active);

	std::string border = active? "blue_ellipse": "bg_12_ffffff";
	widget.set_border(border);
}

void tkcoach::did_metric_changed(const pb2::texercise& ex, bool is_pending_set)
{
	if (!is_coach_) {
		return;
	}

	if (ex.actual_sets_size() == ex.planned_sets_size() || !is_pending_set) {
		update_save_set_ui(ex);
	}
}

void tkcoach::click_s1_or_p1(int phase, int ex_at, tlabel& widget, int metric, bool s1)
{
	VALIDATE(metric >= 0 && metric < metric_count, null_str);
	VALIDATE(phase >= 0 && phase < phase_count, null_str);

	if (!check_wokout_started_for_23phase(calc_rect_center(widget.get_rect()))) {
		return;
	}

	pb2::twkocoach* curr_wkocoach = curr_wkocoach_pb_.mutable_wkocoach();
	pb2::texercise* ex = aplt::mutable_ex_from_ex_at(*curr_wkocoach, phase, ex_at);

	bool is_pending_set = false;
	bool is_modify2 = false;
	pb2::texercise_set* ex_set = mutable_ex_set_from_curr_set_at(*ex, is_pending_set, is_modify2);

	const std::string exercise_id = ex->exercise_id();
	VALIDATE(aplt::exercise_tpls.count(exercise_id) != 0, null_str);
	const aplt::texercise_tpl& tpl = aplt::exercise_tpls.find(exercise_id)->second;

	bool changed = false;
	utils::string_map symbols;
	if (metric == metric_weight) {
		float new_val = ex_set->weight_kg();
		VALIDATE(!is_float_nposm(new_val), null_str);
		if (s1) {
			if (new_val > tpl.weight_step) {
				new_val -= tpl.weight_step;
				changed = true;
			}
			
		} else {
			new_val += tpl.weight_step;
			changed = true;
		}

		if (changed) {
			ex_set->set_weight_kg(new_val);

			symbols["weight"] = utils::from_double(ex_set->weight_kg());
			widget.set_label(vgettext2("$weight kg", symbols));
			// if (!is_coach_) {
				saver_set_changed(saver_metric_weight_kg);
			// }
		}

	} else if (metric == metric_reps) {
		int new_val = ex_set->reps();
		VALIDATE(new_val != nposm, null_str);
		if (s1) {
			if (new_val > 1) {
				new_val --;
				changed = true;
			}
		} else {
			new_val ++;
			changed = true;
		}

		if (changed) {
			ex_set->set_reps(new_val);

			symbols["count"] = str_cast(ex_set->reps());
			widget.set_label(vgettext2("$count reps", symbols));
			// if (!is_coach_) {
				saver_set_changed(saver_metric_reps);
			// }
		}

	} else {
		VALIDATE(metric == metric_duration, null_str);
		int new_val = ex_set->duration_sec();
		VALIDATE(new_val != nposm, null_str);
		if (s1) {
			if (new_val > tpl.duration_step) {
				new_val -= tpl.duration_step;
				changed = true;
			}
		} else {
			new_val += tpl.duration_step;
			changed = true;
		}

		if (changed) {
			ex_set->set_duration_sec(new_val);

			symbols["count"] = str_cast(ex_set->duration_sec());
			widget.set_label(vgettext2("$count seconds", symbols));
			// if (!is_coach_) {
				saver_set_changed(saver_metric_duration_sec);
			// }
		}
	}

	if (changed) {
		std::string desc = get_set_metrics_str_by_set2(is_pending_set, curr_set_at_, *ex_set, symbols);
		int row_at = fold_set_list_? set_list_->rows() - 1: curr_set_at_;
		set_list_->row_panel(row_at).set_child_label("desc", desc);

		did_metric_changed(*ex, is_pending_set);
	}
}

void tkcoach::did_ex_or_set_count_changed(int phase)
{
	reload_set_list();
}

void tkcoach::click_erase_or_undo_set(tbutton& widget, int phase, int ex_at, int set_at)
{
	pb2::twkocoach& wkocoach = *curr_wkocoach_pb_.mutable_wkocoach();
	pb2::texercise* ex = aplt::mutable_ex_from_ex_at(wkocoach, phase, ex_at);

	const int size = is_coach_? ex->actual_sets_size(): ex->planned_sets_size();
	VALIDATE(size > 0, null_str);
	VALIDATE(set_at >= 0 && set_at < size, null_str);
	if (is_coach_) {
		VALIDATE(size <= ex->planned_sets_size(), null_str);
	}

	if (undo_.is_ing()) {
		if (undo_.widget != &widget) {
			undo_.clear();
		}
	}

	if (!undo_.is_ing()) {
		undo_.set(widget, confirm_undo_msgstr_);
		return;
	}
	undo_.clear();

	if (is_coach_) {
		ex->mutable_actual_sets()->DeleteSubrange(set_at, 1);

	} else {
		ex->mutable_planned_sets()->DeleteSubrange(set_at, 1);
	}

	write_curr_wkocoach_pb3();

	int set_list_should_new_size = is_coach_? ex->actual_sets_size(): ex->planned_sets_size();

	if (is_coach_) {
		VALIDATE(ex->actual_sets_size() < ex->planned_sets_size(), null_str);
		set_list_should_new_size ++; // tmp_set

		// insert_set_widget_->set_visible(twidget::INVISIBLE);
	}

	if (curr_set_at_ == set_list_should_new_size) {
		curr_set_at_ --;
	}

	update_3widget_when_set_list_size_changed(*ex);

	tdisable_warning_save_set_lock lock(*this);

	did_ex_or_set_count_changed(phase);

	ex_report_->set_chip_label(ex_at, generate_ex_name_for_report(*ex));
}

void tkcoach::handle_fold_set_list()
{
	VALIDATE(is_coach_, null_str);
	fold_set_list_ = !fold_set_list_;

	pb2::twkocoach& wkocoach = *curr_wkocoach_pb_.mutable_wkocoach();
	pb2::texercise& ex = *aplt::mutable_ex_from_ex_at(wkocoach, curr_layer_, curr_ex_at_);

	int set_size = is_coach_? ex.actual_sets_size(): ex.planned_sets_size();
	if (is_coach_ && ex.actual_sets_size() < ex.planned_sets_size()) {
		set_size ++;
	}
	if (fold_set_list_) {
		curr_set_at_ = set_size - 1;

		if (ex.actual_sets_size() != 0 && ex.actual_sets_size() == ex.planned_sets_size()) {
			VALIDATE(is_coach_, null_str);
			ex.mutable_tmp_set()->CopyFrom(ex.actual_sets(curr_set_at_));
		}
	}
	reload_set_list();
}

//
// workout layer
//

std::string tkcoach::generate_ex_name_for_report(const pb2::texercise& ex)
{
	utils::string_map symbols;
	std::string result = ex.exercise_name();
	if (mode_ == kcoach_mode_plan) {
		symbols["count"] = str_cast(ex.planned_sets_size());

	} else {
		symbols["count"] = str_cast(ex.actual_sets_size()) + "/" + str_cast(ex.planned_sets_size());
	}
	result.append(" (" + vgettext2("wko^$count sets", symbols) + ")");
	return result;
}

void tkcoach::did_ex_report_changed(tchip_group& widget, const tchip_group::tchip& chip, int chip_at)
{
	if (undo_.is_ing()) {
		undo_.clear();
	}
	curr_ex_at_ = chip_at;

	const pb2::twkocoach& curr_wkocoach = curr_wkocoach_pb_.wkocoach();
	int phase = curr_layer_;
	int ex_size = aplt::ex_size_from_phase(curr_wkocoach, phase);
	const pb2::texercise& ex = aplt::ex_from_ex_at(curr_wkocoach, phase, curr_ex_at_);

	const int actual_set_size = ex.actual_sets_size();
	const int planned_set_size = ex.planned_sets_size();
	VALIDATE(actual_set_size <= planned_set_size, null_str);

	bool ex_valid = true;
	int max_chars = 8;
	std::string gui_ex_name = utils::truncate_to_max_chars2(ex.exercise_name(), max_chars, true);
	if (aplt::exercise_tpls.count(ex.exercise_id()) != 0) {
		const aplt::texercise_tpl& tpl = aplt::exercise_tpls.find(ex.exercise_id())->second;
		if (tpl.name != ex.exercise_name()) {
			utils::string_map symbols;
			symbols["name"] = tpl.name;
			std::string msg = vgettext2("New name: $name", symbols);
			gui_ex_name.append("\n" + ht::generate_format(msg, font::GRAY_COLOR, font::SIZE_SMALL));
		}
	} else {
		ex_valid = false;
		std::string msg = _("[Removed from Exercise Library]");
		gui_ex_name.append("\n" + ht::generate_format(msg, font::GRAY_COLOR, font::SIZE_SMALL));
	}
	ex_name_widget_->set_label(gui_ex_name);

	curr_set_at_ = 0;
	if (is_coach_) {
		curr_set_at_ = actual_set_size < planned_set_size? actual_set_size: actual_set_size - 1;
	}

	if (ex_valid) {
		tdisable_warning_save_set_lock lock(*this);
		reload_set_list();
	}

	ex_name_grid_->set_visible(twidget::VISIBLE);
	// ex_name_grid_->set_visible(ex_valid? twidget::VISIBLE: twidget::INVISIBLE);

	no_ex_invisible_grid_->set_visible(ex_valid? twidget::VISIBLE: twidget::INVISIBLE);

	if (curr_layer_ == phase_workout) {
		if (is_coach_) {
			cgfields_.find(cgid_ex_note)->second.panel_widget->set_visible(ex_valid? twidget::VISIBLE: twidget::INVISIBLE);
		
		} else {
			cgfields_.find(cgid_ex_note)->second.panel_widget->set_visible(ex_valid? twidget::VISIBLE: twidget::INVISIBLE);
		}
		cgfield_reload_ex_note();
	}

	if (is_coach_) {
		twidget::tvisible visible = twidget::VISIBLE;
		if (!ex_valid || planned_set_size == 0 || actual_set_size == planned_set_size) {
			visible = twidget::INVISIBLE;
		}
		workout_finish_set_->set_visible(visible);

		if (!ex_valid) {
			workout_save_set_->set_visible(twidget::INVISIBLE);
		}

	} else {
		VALIDATE(workout_finish_set_ == nullptr, null_str);
	}

	bool is_first_ex = curr_ex_at_ == 0;
	left_ex_widget_->set_visible(is_first_ex? twidget::HIDDEN: twidget::VISIBLE);

	bool is_last_ex = curr_ex_at_ == ex_report_->chip_size() - 1;
	right_ex_widget_->set_visible(is_last_ex? twidget::HIDDEN: twidget::VISIBLE);
}

void tkcoach::did_ex_report_item_clicked(tchip_group& widget, const tchip_group::tchip& chip, int chip_at)
{
	if (chip_at != tchip_group::add_chip_at) {
		// cgfield_did_label_clicked(wkocoach, widget, chip.label, cgid);
		return;
	}

	const int phase = curr_layer_;

	std::vector<gui2::tmenu::titem> items;
	int initial_sel = nposm;

	std::set<std::string> existed_exs;
	pb2::twkocoach* wkocoach = curr_wkocoach_pb_.mutable_wkocoach();
	int ex_size = aplt::ex_size_from_phase(*wkocoach, phase);
	for (int ex_at = 0; ex_at < ex_size; ex_at ++) {
		const pb2::texercise& ex = aplt::ex_from_ex_at(*wkocoach, phase, ex_at);
		existed_exs.insert(ex.exercise_id());
	}

	int tpl_at = 0;
	for (std::map<std::string, aplt::texercise_tpl>::const_iterator it = aplt::exercise_tpls.begin();
		it != aplt::exercise_tpls.end(); ++ it, tpl_at ++) {
		const aplt::texercise_tpl& tpl = it->second;
		if (tpl.phases.count(phase) == 0) {
			continue;
		}
		if (existed_exs.count(tpl.id) != 0) {
			continue;
		}

		std::string name = tpl.name;
		// name.append("(" + tpl.id + ")");
		items.push_back(gui2::tmenu::titem(name, tpl_at));
	}

	if (items.empty()) {
		return;
	}

	const SDL_Rect& chip_rect = ex_report_->get_chip_rect(chip_at);

	gui2::tmenu dlg(items, initial_sel, nullptr, true);
	dlg.show(chip_rect.x, chip_rect.y + chip_rect.h + 16 * gui2::twidget::hdpi_scale);
	if (dlg.get_retval() != gui2::twindow::OK) {
		return;
	}

	int cursel = dlg.selected_val();

	std::map<std::string, aplt::texercise_tpl>::const_iterator hit_it = aplt::exercise_tpls.begin();
	if (cursel != 0) {
		std::advance(hit_it, cursel);
	}
	const aplt::texercise_tpl& tpl = hit_it->second;

	pb2::texercise* new_ex = nullptr;
	if (phase == tkcoach::phase_prep) {
		new_ex = wkocoach->add_prep_exs();

	} else if (phase == tkcoach::phase_workout) {
		new_ex = wkocoach->add_workout_exs();

	} else if (phase == tkcoach::phase_summary) {
		new_ex = wkocoach->add_summary_exs();

	} else {
		VALIDATE(false, null_str);
	}

	new_ex->set_exercise_id(tpl.id);
	new_ex->set_exercise_name(tpl.name);

	int initial_set_size = 1;
	for (int set_at = 0; set_at < initial_set_size; set_at ++) {
		pb2::texercise_set* set = new_ex->add_planned_sets();
		aplt::fill_ex_set_by_ex_tpl(*set, tpl);
	}
	if (mode_ == kcoach_mode_coach) {
		new_ex->mutable_tmp_set()->CopyFrom(new_ex->planned_sets(0));
	}

	write_curr_wkocoach_pb3();

	widget.insert_chip(generate_ex_name_for_report(*new_ex), false);
	widget.report_select_item(widget.chip_size() - 1);
}

void tkcoach::did_curr_phase_no_ex()
{
	VALIDATE(curr_ex_at_ == nposm, null_str);

	ex_name_grid_->set_visible(twidget::INVISIBLE);
	no_ex_invisible_grid_->set_visible(twidget::INVISIBLE);

	if (is_coach_) {
		workout_finish_set_->set_visible(twidget::INVISIBLE);
		workout_save_set_->set_visible(twidget::INVISIBLE);
		workout_sets_finished_grid_->set_visible(twidget::INVISIBLE);

		cgfields_.find(cgid_ex_note)->second.panel_widget->set_visible(twidget::INVISIBLE);

	} else {
		VALIDATE(workout_finish_set_ == nullptr, null_str);

		cgfields_.find(cgid_ex_note)->second.panel_widget->set_visible(twidget::INVISIBLE);
	}
}

bool tkcoach::handle_erase_ex(tbutton& widget)
{
	VALIDATE(&widget == ex_name_widget_, null_str);
	pb2::twkocoach& wkocoach = *curr_wkocoach_pb_.mutable_wkocoach();

	const pb2::texercise& ex = aplt::ex_from_ex_at(wkocoach, curr_layer_, curr_ex_at_);
	if (mode_ == kcoach_mode_coach) {
/*
		const std::string msg = i18n::freq_msgstr_2str(i18n::msgid_confirm_delete_2str, _("wko^Exercise"), ex.exercise_name());
		if (gui2::show_message2(null_str, msg, gui2::tmessage::yes_no_buttons) != gui2::twindow::OK) {
			return false;
		}
*/
		std::string msg = ht::generate_format(_("Delete"), font::BAD_COLOR);
		if (gui2::show_messagefs(ex.exercise_name(), msg, null_str, halign_center) != gui2::twindow::OK) {
			return false;
		}

	} else {
		if (undo_.is_ing()) {
			if (undo_.widget != &widget) {
				undo_.clear();
			}
		}

		if (!undo_.is_ing()) {
			undo_.set(widget, confirm_delete_msgstr_);
			return false;
		}
		undo_.clear();
	}

	int phase = curr_layer_;
	if (phase == tkcoach::phase_prep) {
		wkocoach.mutable_prep_exs()->DeleteSubrange(curr_ex_at_, 1);

	} else if (phase == tkcoach::phase_workout) {
		wkocoach.mutable_workout_exs()->DeleteSubrange(curr_ex_at_, 1);

	} else if (phase == tkcoach::phase_summary) {
		wkocoach.mutable_summary_exs()->DeleteSubrange(curr_ex_at_, 1);

	} else {
		VALIDATE(false, null_str);
	}

	write_curr_wkocoach_pb3();

	ex_report_->report_erase_item(curr_ex_at_);

	int ex_size = aplt::ex_size_from_phase(wkocoach, phase);
	if (ex_size == 0) {
		curr_ex_at_ = nposm;
		did_curr_phase_no_ex();
	}
	return true;
}

bool tkcoach::did_ex_report_item_can_erase(tchip_group& widget, const tchip_group::tchip& chip, int chip_at)
{
	VALIDATE(chip_at == curr_ex_at_, null_str);
	return handle_erase_ex(*ex_name_widget_);
}

void tkcoach::update_3widget_when_set_list_size_changed(const pb2::texercise& ex)
{
	// insert_set
	if (aplt::exercise_tpls.count(ex.exercise_id()) == 0) {
		insert_set_widget_->set_active(false);
	}
	if (is_coach_) {
		insert_set_widget_->set_visible(ex.actual_sets_size() < ex.planned_sets_size()? twidget::INVISIBLE: twidget::VISIBLE);
	}

	// fold_set_list
	int set_size = is_coach_? ex.actual_sets_size(): ex.planned_sets_size();
	if (is_coach_ && ex.actual_sets_size() < ex.planned_sets_size()) {
		set_size ++;
	}

	twidget::tvisible visible_fold_btn = twidget::VISIBLE;
	if (!is_coach_) {
		visible_fold_btn = twidget::INVISIBLE;
		VALIDATE(!fold_set_list_, null_str);

	// } else if (set_size > max_sets_when_fold_) {
	} else if (ex.actual_sets_size() > 0) { // make 'actual_sets' editable
		fold_set_list_widget_->set_label(fold_set_list_? _("Expand history"): _("Fold history"));
		fold_set_list_widget_->set_icon(fold_set_list_? "misc/fold_fold.png": "misc/fold_expand.png");

	} else {
		visible_fold_btn = twidget::INVISIBLE;
	}

	fold_set_list_widget_->set_visible(visible_fold_btn);
	finished_0_set_label_->set_visible(visible_fold_btn == twidget::VISIBLE? 
		twidget::INVISIBLE: twidget::VISIBLE);
}

void tkcoach::reload_set_list()
{
	if (undo_.is_ing()) {
		undo_.clear();
	}
	tlistbox& list = *set_list_;

	list.clear();
	list.enable_select(!fold_set_list_);

	const pb2::twkocoach& curr_wkocoach = curr_wkocoach_pb_.wkocoach();
	int ex_size = aplt::ex_size_from_phase(curr_wkocoach, curr_layer_);
	VALIDATE(curr_ex_at_ >= 0 && curr_ex_at_ < ex_size, null_str);
	const pb2::texercise& ex = aplt::ex_from_ex_at(curr_wkocoach, curr_layer_, curr_ex_at_);

	utils::string_map symbols;

	std::map<std::string, std::string> data;
	std::string desc;
	int set_size = is_coach_? ex.actual_sets_size(): ex.planned_sets_size();

	int pending_set_at = nposm;
	if (is_coach_ && ex.actual_sets_size() < ex.planned_sets_size()) {
		pending_set_at = set_size;
		set_size ++;
	}
	for (int at = 0; at < set_size; at ++) {
		bool is_pending_set = at == pending_set_at;
		const pb2::texercise_set& set = is_pending_set? ex.tmp_set(): 
			(is_coach_? ex.actual_sets(at): ex.planned_sets(at));
		if (fold_set_list_) {
			// if (at != set_size - 1) {
			if (at < set_size - max_sets_when_fold_) {
				continue;
			}
		}


		data["desc"] = get_set_metrics_str_by_set2(is_pending_set, at, set, symbols);
		data["erase"] = ht::generate_format(_("Undo"), font::BAD_COLOR);
		
		ttoggle_panel& row = list.insert_row(data);
		row.set_border("bg_12_e8f5e9_line");
		// row.set_border("bg_12_0d3e2b");

		find_widget<tpanel>(&row, "row_panel", false, true)->set_border(is_pending_set? "bg_12_e8f5e9": "bg_12_f2f2f7");

		tbutton* button;

		button = find_widget<tbutton>(&row, "erase", false, true);
		// if (!fold_set_list_) {

		// 'Undo' should be allowed even when collapsed; 
		// otherwise, users would have to expand it first just to 'undo'.
		connect_signal_mouse_left_click(
				*button
			, std::bind(
			&tkcoach::click_erase_or_undo_set
			, this, std::ref(*button), curr_layer_, curr_ex_at_, at));

		bool invisible_undo = is_pending_set || (!is_coach_ && set_size == 1);
		if (invisible_undo) {
			button->set_visible(twidget::INVISIBLE);
		}
	}

	update_3widget_when_set_list_size_changed(ex);

	if (set_size > 0) {
		if (!fold_set_list_) {
			list.select_row(curr_set_at_);

		} else {
			VALIDATE(is_coach_, null_str);

			if (ex.actual_sets_size() > 0 && ex.actual_sets_size() == ex.planned_sets_size()) {
				const pb2::texercise_set& last_ex_set = ex.actual_sets(ex.actual_sets_size() - 1);
				if (!aplt::is_pb_ex_set_equal(ex.tmp_set(), last_ex_set)) {
					pb2::twkocoach* wkocoach2 = curr_wkocoach_pb_.mutable_wkocoach();
					pb2::texercise* ex2 = aplt::mutable_ex_from_ex_at(*wkocoach2, curr_layer_, curr_ex_at_);
					ex2->mutable_tmp_set()->CopyFrom(last_ex_set);
				}
			}

			reload_metric_list(*metric_list_);
		}

	} else {
		VALIDATE(is_coach_, null_str);
		curr_set_at_ = nposm;
	}
}

void tkcoach::click_erase_ex(tbutton& widget)
{
	handle_erase_ex(widget);
}

void tkcoach::click_move_left_or_right_ex(tbutton& widget, bool left)
{
	pb2::twkocoach& wkocoach = *curr_wkocoach_pb_.mutable_wkocoach();
	int ex_size = aplt::ex_size_from_phase(wkocoach, curr_layer_);
	int phase = curr_layer_;

	int s1 = curr_ex_at_;
	int s2 = nposm;
	if (left) {
		VALIDATE(curr_ex_at_ > 0, null_str);
		s2 = s1 - 1;
		VALIDATE(s2 >= 0, null_str);

	} else {
		VALIDATE(curr_ex_at_ < ex_size - 1, null_str);
		s2 = s1 + 1;
		VALIDATE(s2 < ex_size, null_str);
	}

	if (phase == phase_prep) {
		wkocoach.mutable_prep_exs(s1)->Swap(wkocoach.mutable_prep_exs(s2));

	} else if (phase == phase_workout) {
		wkocoach.mutable_workout_exs(s1)->Swap(wkocoach.mutable_workout_exs(s2));

	} else if (phase == phase_summary) {
		wkocoach.mutable_summary_exs(s1)->Swap(wkocoach.mutable_summary_exs(s2));

	} else {
		VALIDATE(false, null_str);
	}

	const pb2::texercise& ex1 = aplt::ex_from_ex_at(wkocoach, phase, s1);
	const pb2::texercise& ex2 = aplt::ex_from_ex_at(wkocoach, phase, s2);

	// ex_report_->set_chip_label(s1, generate_ex_name_for_report(ex1));
	// ex_report_->set_chip_label(s2, generate_ex_name_for_report(ex2));
	ex_report_->swap_chip(s1, s2);
	// ex_report_->set_chip_sel(s2, false);
	// ex_report_->report_select_item(s2);

	did_ex_report_changed(*ex_report_, ex_report_->get_chip(s2), s2);

	saver_set_changed(saver_ex_sort);
}

bool tkcoach::did_set_list_pre_changed(tlistbox& list, ttoggle_panel& row)
{
	bool pop_up = false;
	if (!can_continue_if_save_set_active(_("Switch"), &pop_up)) {
		return false;
	}
	if (pop_up) {
		ttoggle_panel* prev_row = list.cursel();
		VALIDATE(prev_row != nullptr, null_str);

		const pb2::twkocoach& wkocoach = curr_wkocoach_pb_.wkocoach();
		const pb2::texercise& ex = aplt::ex_from_ex_at(wkocoach, curr_layer_, curr_ex_at_);
		VALIDATE(curr_set_at_ < ex.actual_sets_size(), null_str);
		const pb2::texercise_set& ex_set = ex.actual_sets(curr_set_at_);

		utils::string_map symbols;

		std::string desc = get_set_metrics_str_by_set2(false, curr_set_at_, ex_set, symbols);
		VALIDATE(!fold_set_list_, null_str);
		int row_at = curr_set_at_;
		set_list_->row_panel(curr_set_at_).set_child_label("desc", desc);

	}
	return true;
}

void tkcoach::did_set_list_changed(tlistbox& list, ttoggle_panel& row)
{
	if (fold_set_list_) {
		// although set_list_ is disable-select, but it is triggered.
		return;
	}

	int row_at = row.at();
	curr_set_at_ = row_at;

	if (list.cursel() != nullptr) {
		pb2::twkocoach& wkocoach = *curr_wkocoach_pb_.mutable_wkocoach();
		pb2::texercise* ex = aplt::mutable_ex_from_ex_at(wkocoach, curr_layer_, curr_ex_at_);

		if (ex->actual_sets_size() == ex->planned_sets_size()) {
			ex->mutable_tmp_set()->CopyFrom(ex->actual_sets(curr_set_at_));
		}
	}

	reload_metric_list(*metric_list_);
}

void tkcoach::connect_s1_p1(ttoggle_panel& row, int phase, int ex_at, int metric)
{
	VALIDATE(ex_at >= 0, null_str);
	VALIDATE(metric >= 0 && metric < metric_count, null_str);

	tbutton* button = find_widget<tbutton>(&row, "s1", false, true);
	tlabel* label = find_widget<tlabel>(&row, "val", false, true);
	connect_signal_mouse_left_click(
			*button
		, std::bind(
		&tkcoach::click_s1_or_p1
		, this, phase, ex_at, std::ref(*label), metric, true));
	button->set_border(null_str);

	button = find_widget<tbutton>(&row, "p1", false, true);
	connect_signal_mouse_left_click(
			*button
		, std::bind(
		&tkcoach::click_s1_or_p1
		, this, phase, ex_at, std::ref(*label), metric, false));
	button->set_border(null_str);
}

pb2::texercise_set* tkcoach::mutable_ex_set_from_curr_set_at(pb2::texercise& ex, bool& is_pending_set, bool& is_modify) const
{
	is_pending_set = false;
	is_modify = false;
	bool use_pb_tmp_set = false;
	int planned_size = ex.planned_sets_size();
	if (!is_coach_) {
		VALIDATE(curr_set_at_ >= 0 && curr_set_at_ < planned_size, null_str);
		return ex.mutable_planned_sets(curr_set_at_);
	}
	int actual_size = ex.actual_sets_size();
	if (actual_size != planned_size) {
		VALIDATE(curr_set_at_ >= 0 && curr_set_at_ < planned_size, null_str);
		is_pending_set = curr_set_at_ == actual_size;
		use_pb_tmp_set = is_pending_set;

	} else {
		// if modify, use tmp_set always.
		use_pb_tmp_set = true;
		is_modify = true;
	}

	return use_pb_tmp_set? ex.mutable_tmp_set(): ex.mutable_actual_sets(curr_set_at_);
}

void tkcoach::reload_metric_list(tlistbox& list)
{
	list.clear();
	if (next_finish_set_active_ticks_ != 0) {
		zero_next_finish_set_active_ticks();
	}

	pb2::twkocoach& curr_wkocoach = *curr_wkocoach_pb_.mutable_wkocoach();
	pb2::texercise& ex = *aplt::mutable_ex_from_ex_at(curr_wkocoach, curr_layer_, curr_ex_at_);
	
	bool is_pending_set = false;
	bool is_modify2 = false;
	const pb2::texercise_set& ex_set = *mutable_ex_set_from_curr_set_at(ex, is_pending_set, is_modify2);

	const std::string exercise_id = ex.exercise_id();
/*
	if (aplt::exercise_tpls.count(exercise_id) == 0) {
		return;
	}
*/
	VALIDATE(aplt::exercise_tpls.count(exercise_id) != 0, null_str);
	const aplt::texercise_tpl& tpl = aplt::exercise_tpls.find(exercise_id)->second;

	std::string progress_msg;
	if (is_coach_) {
		bool unfinished = ex.actual_sets_size() < ex.planned_sets_size();

		utils::string_map symbols;
		symbols["total"] = str_cast(ex.planned_sets_size());
		if (is_pending_set) {
			if (unfinished) {
				symbols["actual"] = str_cast(ex.actual_sets_size() + 1);
				progress_msg = vgettext2("In Progress: Set $actual ($total sets planned)", symbols);
			}

		} else {
			symbols["NO"] = str_cast(curr_set_at_ + 1);
			progress_msg = vgettext2("Editing: Set $NO", symbols);
		}

		// bg_12_ffffff_4caf50

		bool visible_finish_set = unfinished && is_pending_set;
		workout_finish_set_->set_visible(visible_finish_set? twidget::VISIBLE: twidget::INVISIBLE);
		workout_save_set_->set_visible(visible_finish_set? twidget::INVISIBLE: twidget::VISIBLE);

		if (visible_finish_set) {
			update_finish_set_ui(ex);

		} else {
			update_save_set_ui(ex);
		}

		workout_sets_finished_grid_->set_visible(unfinished? twidget::INVISIBLE: twidget::VISIBLE);
		if (!unfinished) {
			std::string msg = vgettext2("All sets completed ($total/$total)", symbols);
			workout_sets_finished_label_->set_label(msg);
		}

	}
	progress_widget_->set_label(progress_msg);
	
	//
	// metric list
	//
	std::map<std::string, std::string> data;
	if (!is_float_nposm(ex_set.weight_kg())) {
		data["name"] = _("Weight(kg)");		
		data["val"] = utils::from_double(ex_set.weight_kg());

		ttoggle_panel& row = list.insert_row(data);
		row.set_cookie(metric_weight);
		find_widget<tlabel>(&row, "step", false, true)->set_label(get_metric_step_msgstr(tpl, ex_set, metric_weight));

		find_widget<tpanel>(&row, "metric_panel", false, true)->set_border("bg_12_ffffff");
		connect_s1_p1(row, curr_layer_, curr_ex_at_, metric_weight);
	}

	if (ex_set.reps() != nposm) {
		data["name"] = _("Repition(reps)");
		data["val"] = str_cast(ex_set.reps());

		ttoggle_panel& row = list.insert_row(data);
		row.set_cookie(metric_reps);
		find_widget<tpanel>(&row, "metric_panel", false, true)->set_border("bg_12_ffffff");
		connect_s1_p1(row, curr_layer_, curr_ex_at_, metric_reps);
	}

	if (ex_set.duration_sec() != nposm) {
		data["name"] = _("Duration(second)");
		data["val"] = str_cast(ex_set.duration_sec());

		ttoggle_panel& row = list.insert_row(data);
		row.set_cookie(metric_duration);
		find_widget<tlabel>(&row, "step", false, true)->set_label(get_metric_step_msgstr(tpl, ex_set, metric_duration));

		find_widget<tpanel>(&row, "metric_panel", false, true)->set_border("bg_12_ffffff");
		connect_s1_p1(row, curr_layer_, curr_ex_at_, metric_duration);
	}
}

void tkcoach::click_insert_set(tbutton& widget)
{
	const std::string action = _("Add 1 Set");
	if (!can_continue_if_save_set_active(action)) {
		return;
	}

	pb2::twkocoach* curr_wkocoach = curr_wkocoach_pb_.mutable_wkocoach();
	int phase = curr_layer_;
	int ex_at = curr_ex_at_;
	pb2::texercise* ex = aplt::mutable_ex_from_ex_at(*curr_wkocoach, phase, ex_at);

	int planned_size = ex->planned_sets_size();

	// add set
	pb2::texercise_set* new_ex_set = ex->add_planned_sets();

	VALIDATE(aplt::exercise_tpls.count(ex->exercise_id()) != 0, null_str);
	if (planned_size == 0) {
		VALIDATE(false, null_str);
		aplt::fill_ex_set_by_ex_tpl(*new_ex_set, aplt::exercise_tpls.find(ex->exercise_id())->second);
	} else {
		// copy from last planned_set.
		new_ex_set->CopyFrom(ex->planned_sets(planned_size - 1));
	}

	curr_set_at_ = planned_size;

	write_curr_wkocoach_pb3();
	did_ex_or_set_count_changed(phase);

	ex_report_->set_chip_label(ex_at, generate_ex_name_for_report(*ex));
}

/*
void tkcoachc::did_ratio_switchable_changed(ttoggle_button& widget)
{
	preferences::set_ratioswitchable(widget.get_value());
}

void tkcoachc::did_text_box_changed(tgrid& grid, ttext_box& widget)
{
}

//
// workout layer
//

//
// summary layer
//


// === magic section

void tkcoachc::app_timer_handler(uint32_t now)
{
	if (undo_.is_ing()) {
		if (now > undo_.expire_ticks) {
			undo_.clear();
		}
	}

	int saver_threshold_ms = 3000;
	if ((int)(now - last_write_curr_pb_ticks_) >= saver_threshold_ms) {
		// SDL_Log("%u {dbg_saver}check savers...", SDL_GetTicks());
		do_sync_edit_savers();
	}
}

void tkcoachc::app_OnMessage(rtc::Message* msg)
{
	switch (msg->message_id) {
	case MSG_ADD_OR_UNDO_EX_SET:
		{
			tmsg_data_add_or_undo_ex_set* pdata = static_cast<tmsg_data_add_or_undo_ex_set*>(msg->pdata);
			add_or_undo_ex_set(pdata->prep? phase_prep: phase_summary, pdata->ex_at, pdata->add);
		}
		break;

	default:
		VALIDATE(false, null_str);
	}
	if (msg->pdata) {
		delete msg->pdata;
		msg->pdata = nullptr;
	}
}
*/
} // namespace gui2

