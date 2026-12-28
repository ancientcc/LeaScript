#define GETTEXT_DOMAIN "kdesktop-lib"

#include "gui/dialogs/kcoachc.hpp"

#include "gui/widgets/label.hpp"
#include "gui/widgets/button.hpp"
#include "gui/widgets/toggle_button.hpp"
#include "gui/widgets/text_box.hpp"
#include "gui/widgets/listbox.hpp"
#include "gui/widgets/report.hpp"
#include "gui/widgets/stack.hpp"
#include "gui/widgets/chip_group.hpp"
#include "gui/widgets/scroll_text_box.hpp"
#include "gui/widgets/window.hpp"
#include "gui/dialogs/menu.hpp"
#include "gui/dialogs/message.hpp"
#include "gui/dialogs/messagefs.hpp"
#include "gui/dialogs/edit_box.hpp"
#include "gui/dialogs/messagefs.hpp"
#include "gettext.hpp"
#include "rose_version.hpp"

#include "game_config.hpp"
#include "sound.hpp"
#include "net.hpp"
#include "health.hpp"
#include "health_pb.hpp"
#include "font.hpp"
#include "wkocourse.hpp"


using namespace std::placeholders;

extern bool will_enter_landscape_module(tbase_driver_core& base_driver, const std::string& module);

namespace gui2 {

REGISTER_DIALOG(kdesktop, kcoachc)
/*
void tkcoachc::tundo::set(tbutton& _widget)
{
	VALIDATE(widget == nullptr, null_str);
	VALIDATE(start_ticks == 0 && expire_ticks == 0, null_str);

	widget = &_widget;
	start_ticks = SDL_GetTicks();
	expire_ticks = start_ticks + threshold_ms;

	original_label = widget->label();
	widget->set_label(kcoachc.confirm_undo_msgstr_);
	widget->set_border("red_textbox");
}

void tkcoachc::tundo::clear()
{
	if (widget != nullptr) {
		widget->set_border("default");
		widget->set_label(original_label);
	}
	widget = nullptr;
	start_ticks = 0;
	expire_ticks = 0;
}
*/

tkcoachc::tkcoachc(std::map<aplt::taplt_key, aplt::tapplet>& applets, tbase_driver_core& base_driver,
	aplt::thealth_pb& health_pb, pb2::tusers& users_pb,
	pb2::tday_wkocoaches& day_wkocoaches_pb, pb2::tcurr_wkocoach& curr_wkocoach_pb,
	const std::map<std::string, aplt::twkocourse_enroll>& wkocourse_enrolls,
	const std::map<std::string, aplt::twkocourse>& wkocourses)
	: tkcoach(kcoach_mode_coach, applets, health_pb, users_pb, day_wkocoaches_pb, curr_wkocoach_pb)
	, base_driver_(base_driver)
	, wkocourse_enrolls_(wkocourse_enrolls)
	, wkocourses_(wkocourses)
	// , confirm_undo_msgstr_(_("Confirm undo?"))
	, ex_note_is_scroll_(false)
	// , last_write_curr_pb_ticks_(0)
	, curr_top_layer_(nposm)
	, curr_snote_layer_(nposm)
	, top_stack_(nullptr)
	// , prep_cgfield_grid_(nullptr)
	// , body_widget_(nullptr)
	// , navigation_report_(nullptr)
	, course_widget_(nullptr)
	, lesson_widget_(nullptr)
	, start_workout_widget_(nullptr)
	// , start_workouted_label_widget_(nullptr)
	// , ex_report_(nullptr)
	// , workout_set_list_(nullptr)
	// , workout_progress_widget_(nullptr)
	// , workout_metric_list_(nullptr)
	// , workout_finish_set_(nullptr)
	// , workout_sets_finished_grid_(nullptr)
	// , workout_sets_finished_label_(nullptr)
	, workout_ex_note_label_(nullptr)
	, workout_ex_note_scroll_(nullptr)
	, use_single_summary_widget_(nullptr)
	, snote_stack_(nullptr)
	, snote_split_copy_widget_(nullptr)
	, snote_single_copy_widget_(nullptr)
	, finish_workout_widget_(nullptr)
	, finished_workout_grid_(nullptr)
	, finished_workout_label_widget_(nullptr)
{
	set_timer_interval(800);

	sync_day_and_curr_pb(day_wkocoaches_pb_, curr_wkocoach_pb_);

	pb2::twkocoach& curr_wkocoach = *curr_wkocoach_pb_.mutable_wkocoach();
	prepare_tmp_sets(curr_wkocoach);
}

tkcoachc::~tkcoachc()
{
}

void tkcoachc::pre_show()
{
	window_->set_escape_disabled(true);
	window_->set_label("misc/bg_ffffff.png");

	tkcoach::pre_show(*window_);

	tstack* stack = find_widget<tstack>(window_, "top_stack", false, true);
	pre_top_status(*stack->layer(TOP_STATUS_LAYER));
	pre_top_workout(*stack->layer(TOP_WORKOUT_LAYER));
	top_stack_ = stack;

	int startup_layer = 0;
	navigation_report_->select_item(startup_layer);
}

void tkcoachc::pre_top_status(tgrid& grid)
{
	tpanel* course_panel  = find_widget<tpanel>(&grid, "course_panel", false, true);
	course_panel->set_border("bg_12_e8f5e9");

	tbutton* button  = find_widget<tbutton>(&grid, "course", false, true);
	connect_signal_mouse_left_click(
			*button
		, std::bind(
		&tkcoachc::click_course
		, this, std::ref(*button)));
	button->set_icon("misc/event_selected.png");
	button->set_exclusive_text_font_color(color_to_uint32(font::BLUE_COLOR));
	course_widget_ = button;
	update_course_label();

	button  = find_widget<tbutton>(&grid, "lesson", false, true);
	button->set_exclusive_text_font_color(color_to_uint32(font::BLUE_COLOR));
	connect_signal_mouse_left_click(
			*button
		, std::bind(
		&tkcoachc::click_lesson
		, this, std::ref(*button)));
	lesson_widget_ = button;
	update_lesson_label();


	pre_prep_cgfield_grid(grid);
}

void tkcoachc::pre_top_workout(tgrid& grid)
{
	pre_exercise_panel(window_->grid());
	pre_exercise_panel_bh(find_widget<tgrid>(window_, "exercises_bh_grid", false));

	VALIDATE(body_widget_ != nullptr, null_str);

	pre_prep(*body_widget_->layer(PREP_LAYER));
	pre_workout(*body_widget_->layer(WORKOUT_LAYER));
	pre_summary(*body_widget_->layer(SUMMARY_LAYER));
}

void tkcoachc::pre_exercise_panel_bh(tgrid& grid)
{
	tbutton* button = find_widget<tbutton>(&grid, "finish_set", false, true);
	connect_signal_mouse_left_click(
			  *button
			, std::bind(
			&tkcoachc::click_workout_finish_set
			, this, std::ref(*button)));
	button->set_border("bg_12_0d3e2b");
	workout_finish_set_ = button;

	button = find_widget<tbutton>(&grid, "save_set", false, true);
	connect_signal_mouse_left_click(
			  *button
			, std::bind(
			&tkcoachc::click_workout_save_set
			, this, std::ref(*button)));
	button->set_border("blue_ellipse");
	workout_save_set_ = button;

	workout_sets_finished_grid_ = find_widget<tgrid>(&grid, "sets_finished_grid", false, true);
	tlabel* label = find_widget<tlabel>(&grid, "sets_finished_label", false, true);
	label->set_exclusive_text_font_color(color_to_uint32(font::PRIMARY_COLOR));
	workout_sets_finished_label_ = label;
}

void tkcoachc::post_show()
{
	post_show2();
}


void tkcoachc::app_first_drawn()
{
	// event_list in in event_layer, place it here is no effect.
/*
	if (event_list_->rows() > 0) {
		tmsg_data_listbox_scroll_to_bottom* pdata = new tmsg_data_listbox_scroll_to_bottom(*window_, *event_list_);
		rtc::Thread::Current()->Post(RTC_FROM_HERE, this, POST_MSG_LOGS_SCROLL_TO_BOTTOM, pdata);
	}
*/
}

void tkcoachc::pre_prep_cgfield_grid(tgrid& grid)
{
/*
	ttoggle_panel* cg_toggle_panel = find_widget<ttoggle_panel>(&grid, "cg_sleep_quality_toggle_panel", false, true);
	cg_toggle_panel->set_did_state_changed(std::bind(&tkcoachc::cgfield_did_toggle_panel_state_changed, this, _1));
	cg_toggle_panel->set_border(null_str);
*/

	tpanel* cg_panel = find_widget<tpanel>(&grid, "cg_sleep_quality_panel", false, true);
	// cg_panel->set_border("bg_12_ffffff_4caf50");
	cgfield_pre(cgid_sleep_quality, "_cg_value", "_cg_track", *cg_panel);
	// cgfield_handle_fold(cgid_sleep_quality, true, false);

	cg_panel = find_widget<tpanel>(&grid, "cg_pain_panel", false, true);
	cgfield_pre(cgid_pain, "_cg_value", "_cg_track", *cg_panel);
	// cgfield_handle_fold(cgid_pain, true, false);

	cg_panel = find_widget<tpanel>(&grid, "cg_body_parts_panel", false, true);
	cgfield_pre(cgid_body_parts, "_cg_value", "_cg_track", *cg_panel);
	// cgfield_handle_fold(cgid_body_parts, true, false);

	cg_panel = find_widget<tpanel>(&grid, "cg_target_muscles_panel", false, true);
	cgfield_pre(cgid_target_muscles, "_cg_value", "_cg_track", *cg_panel);
	// cgfield_handle_fold(cgid_target_muscles, true, false);
}

void tkcoachc::pre_prep(tgrid& grid)
{
	std::stringstream ss;
	utils::string_map symbols;

	//
	// workout relative
	//

	tbutton* button = find_widget<tbutton>(&grid, "start_workout", false, true);
	connect_signal_mouse_left_click(
			*button
		, std::bind(
		&tkcoachc::click_start_workout
		, this, std::ref(*button)));
	button->set_border("bg_12_3498db");
	start_workout_widget_ = button;

	tlabel* label = find_widget<tlabel>(&grid, "started_workout_label", false, true);
	label->set_exclusive_text_font_color(color_to_uint32(font::SUCCESS_COLOR));
	started_workout_label_widget_ = label;
}

//  status           toggle_panel's value      field.is_folded
//  is folded        false                     true
//  is expanded      true                      false
void tkcoachc::pre_workout(tgrid& grid)
{
	const pb2::twkocoach& curr_wkocoach = curr_wkocoach_pb_.wkocoach();

	tpanel* cg_panel = find_widget<tpanel>(&grid, "cg_ex_note_panel", false, true);
	cgfield_pre(cgid_ex_note, "_cg_value", "_cg_track", *cg_panel);
	// must call, make toggle_panel's value same as 'field.is_folded'.
	// cgfield_handle_fold(cgid_ex_note, true, false);

	tcgfield& field = cgfields_.find(cgid_ex_note)->second;
	// cgfield_click_cg_fold(*field.fold_widget, cgid_ex_note);
	field.toggle_panel_widget->set_value(true);
	
	// pre_exercise_panel(grid);
}

void tkcoachc::pre_snote_split(tgrid& grid)
{
	tbutton* button = find_widget<tbutton>(&grid, "_snote_copy", false, true);
	connect_signal_mouse_left_click(
			*button
		, std::bind(
		&tkcoachc::cgfield_click_cg_copy
		, this, std::ref(*button), cgid_summary_note));
	// button->set_icon("misc/copy.png");
	button->set_active(false);
	button->set_border("bg_12_ffffff_4caf50");
	snote_split_copy_widget_ = button;
}

void tkcoachc::pre_snote_single(tgrid& grid)
{
	tbutton* button = find_widget<tbutton>(&grid, "_snote_edit", false, true);
	connect_signal_mouse_left_click(
			*button
		, std::bind(
		&tkcoachc::cgfield_click_cg_edit
		, this, std::ref(*button), cgid_summary_note));
	button->set_icon("misc/edit.png");

	button = find_widget<tbutton>(&grid, "_snote_paste", false, true);
	connect_signal_mouse_left_click(
			*button
		, std::bind(
		&tkcoachc::cgfield_click_cg_paste
		, this, std::ref(*button), cgid_summary_note));
	button->set_icon("misc/paste.png");

	button = find_widget<tbutton>(&grid, "_snote_copy", false, true);
	connect_signal_mouse_left_click(
			*button
		, std::bind(
		&tkcoachc::cgfield_click_cg_copy
		, this, std::ref(*button), cgid_summary_note));
	button->set_icon("misc/copy.png");
	button->set_active(false);
	snote_single_copy_widget_ = button;
}

void tkcoachc::pre_summary_note(tgrid& grid)
{
	// tpanel* cg_panel = find_widget<tpanel>(&grid, "cg_summary_note_panel", false, true);
	// cgfield_pre(cgid_summary_note, "_cg_value", "_cg_track", cg_panel->grid());
	
	const pb2::twkocoach& wkocoach = curr_wkocoach_pb_.wkocoach();

	tpanel* summary_note_panel = find_widget<tpanel>(&grid, "summary_note_panel", false, true);
	summary_note_panel->set_border("bg_12_ffffff");

	tbutton* button = find_widget<tbutton>(&grid, "use_single_summary", false, true);
	connect_signal_mouse_left_click(
			*button
		, std::bind(
		&tkcoachc::click_use_single_summary
		, this, std::ref(*button)));
	button->set_text_font_size(font::SIZE_SMALL);
	use_single_summary_widget_ = button;
	update_use_single_summary_label(wkocoach);

	tlabel* label = find_widget<tlabel>(&grid, "_snote_value", false, true);
	label->set_exclusive_text_font_color(color_to_uint32(font::PRIMARY_COLOR));
	tcgfield& field = cgfields_.find(cgid_summary_note)->second;
	field.val_widget = label;
	label->set_did_label_changed(std::bind(&tkcoachc::did_snote_val_changed, this, std::ref(*label)));

	tstack* stack = find_widget<tstack>(&grid, "_snote_stack", false, true);
	pre_snote_split(*stack->layer(SNOTE_SPLIT_LAYER));
	pre_snote_single(*stack->layer(SNOTE_SINGLE_LAYER));
	snote_stack_ = stack;

	// curr_snote_layer_ = wkocoach.use_single_summary()? SNOTE_SINGLE_LAYER: SNOTE_SPLIT_LAYER;
	// snote_stack_->set_radio_layer(curr_snote_layer_);

	{
		tdisable_set_snote_val lock(*this);

		tpanel* cg_panel = find_widget<tpanel>(&grid, "cg_status_panel", false, true);
		cgfield_pre(cgid_status, "_cg_value", "_cg_track", *cg_panel);
		// cgfield_handle_fold(cgid_status, true, false);

		cg_panel = find_widget<tpanel>(&grid, "cg_performance_panel", false, true);
		cgfield_pre(cgid_performance, "_cg_value", "_cg_track", *cg_panel);
		// cgfield_handle_fold(cgid_performance, true, false);

		cg_panel = find_widget<tpanel>(&grid, "cg_homework_panel", false, true);
		cgfield_pre(cgid_homework, "_cg_value", "_cg_track", *cg_panel);
		// cgfield_handle_fold(cgid_homework, true, false);
	}

	did_use_single_summary_changed(wkocoach);

	// label->set_label(health_pb_.get_wkocoach_summary_note2(wkocoach));
}

void tkcoachc::pre_summary(tgrid& grid)
{
	pre_summary_note(grid);

	// const pb2::twkocoach& curr_wkocoach = curr_wkocoach_pb_.wkocoach();

	tbutton* button = find_widget<tbutton>(&grid, "finish_workout", false, true);
	connect_signal_mouse_left_click(
			*button
		, std::bind(
		&tkcoachc::click_finish_workout
		, this, std::ref(*button)));
	button->set_border("bg_12_e74c3c");
	finish_workout_widget_ = button;

	finished_workout_grid_ = find_widget<tgrid>(&grid, "finished_workout_grid", false, true);

	tlabel* label = find_widget<tlabel>(&grid, "finished_workout_label", false, true);
	label->set_exclusive_text_font_color(color_to_uint32(font::SUCCESS_COLOR));
	finished_workout_label_widget_ = label;

	button = find_widget<tbutton>(&grid, "goto_health", false, true);
	connect_signal_mouse_left_click(
			*button
		, std::bind(
		&tkcoachc::click_goto_health
		, this, std::ref(*button)));
	button->set_border("bg_12_3498db");
}

void tkcoachc::prepare_tmp_sets(pb2::twkocoach& wkocoach)
{
	for (int phase = 0; phase < aplt::ex_phase_count; phase ++) {
		int ex_size = aplt::ex_size_from_phase(wkocoach, phase); 

		for (int ex_at = 0; ex_at < ex_size; ex_at ++) {
			pb2::texercise* ex = aplt::mutable_ex_from_ex_at(wkocoach, phase, ex_at);
			int actual_size = ex->actual_sets_size();
			int planned_size = ex->planned_sets_size();
			if (actual_size < planned_size) {
				ex->mutable_tmp_set()->CopyFrom(ex->planned_sets(actual_size));

			} else if (actual_size != 0) {
				VALIDATE(actual_size == planned_size, null_str);
				ex->mutable_tmp_set()->CopyFrom(ex->actual_sets(actual_size - 1));
			}
		}
	}
}

bool tkcoachc::app_did_navigation_pre_change(treport& report, ttoggle_button& from, ttoggle_button& to)
{
	if (!can_continue_if_save_set_active(_("Switch"))) {
		return false;
	}
/*
	if (from.at() == SCAN_LAYER) {
		scan_navigation_pre_change();

	} else if (from.at() == ME_LAYER) {
		// tgrid& grid = *body_widget_->layer(ME_LAYER);
		// find_widget<tgrid>(&grid, "generate_grid", false, true)->set_visible(twidget::INVISIBLE);
	}
*/
	return true;
}

void tkcoachc::app_did_navigation_changed(treport& report, ttoggle_button& row)
{
	int new_layer = row.at();

	curr_top_layer_ = new_layer == STATUS_LAYER? TOP_STATUS_LAYER: TOP_WORKOUT_LAYER;
	top_stack_->set_radio_layer(curr_top_layer_);
	if (curr_top_layer_ == TOP_STATUS_LAYER) {
		curr_layer_ = nposm;
		curr_ex_at_ = nposm;
		curr_set_at_ = nposm;

		// sync_day_and_curr_pb(day_wkocoaches_pb_, curr_wkocoach_pb_);
		// reload_wkocoach_list(*wkocoach_list_);
		return;
	}

	// prep_cgfield_grid_->set_visible(curr_layer_ == phase_prep? twidget::VISIBLE: twidget::INVISIBLE);

	if (curr_layer_ == PREP_LAYER) {
		update_start_workout_widget_label();

	} else if (curr_layer_ == SUMMARY_LAYER) {
		update_finished_workout_widget_label();
	}

	exs_title_widget_->set_label(exs_titles_.find(curr_layer_)->second);

	ex_report_->clear(false);
	const pb2::twkocoach& wkocoach = curr_wkocoach_pb_.wkocoach();
	int ex_size = aplt::ex_size_from_phase(wkocoach, curr_layer_);

	for (int at = 0; at < ex_size; at ++) {
		const pb2::texercise& ex = aplt::ex_from_ex_at(wkocoach, curr_layer_, at);
		ex_report_->insert_chip(generate_ex_name_for_report(ex), false);
	}

	if (ex_size > 0) {
		int dlft_ex_at = 0;
		ex_report_->report_select_item(dlft_ex_at);

	} else {
		curr_ex_at_ = nposm;

		did_curr_phase_no_ex();
	}
}

void tkcoachc::update_course_label()
{
	const pb2::twkocoach& wkocoach = curr_wkocoach_pb_.wkocoach();
	const std::string& aplt = wkocoach.aplt();
	const std::string& course_id = wkocoach.course_id();

	std::string label;
	if (is_bundleid(aplt) && !course_id.empty()) {
		std::string id2 = utils::join_app_prefix_id(aplt, course_id);
		if (wkocourses_.count(id2) != 0) {
			label = wkocourses_.find(id2)->second.title;
		} else {
			label = id2;
		}
	} else {
		label = ht::generate_format(_("No Course Linked"), font::WARN_COLOR);
	}
	course_widget_->set_label(label);
}

void tkcoachc::click_course(tbutton& widget)
{
	std::vector<gui2::tmenu::titem> items;
	int initial_sel = nposm;

	pb2::twkocoach* wkocoach = curr_wkocoach_pb_.mutable_wkocoach();
	std::string curr_id2 = utils::join_app_prefix_id(wkocoach->aplt(), wkocoach->course_id());

	std::vector<const aplt::twkocourse_enroll*> menu_enrolls;
#define EMPTY_MAGIC_VAL		1000
	items.push_back(gui2::tmenu::titem(_("Empty"), EMPTY_MAGIC_VAL));
	if (wkocoach->course_title().empty()) {
		initial_sel = items.back().val;
	}

	for (std::map<std::string, aplt::twkocourse_enroll>::const_iterator it = wkocourse_enrolls_.begin(); it != wkocourse_enrolls_.end(); ++ it) {
		const aplt::twkocourse_enroll& enroll = it->second;
		if (wkocourses_.count(enroll.id2) == 0) {
			continue;
		}
		const aplt::twkocourse& wkocourse = wkocourses_.find(enroll.id2)->second;
		std::string name = wkocourse.title;

		name += "\n" + wkocourse.id;
		const aplt::tapplet* aplt = aplt::aplt_from_bundleid(applets_, enroll.aplt);
		VALIDATE(aplt != nullptr, null_str);
		name += "(" + aplt->name + ")";

		VALIDATE(!items.empty(), null_str);
		items.back().separator = true;
		
		items.push_back(gui2::tmenu::titem(name, items.size() - 1));
		if (enroll.id2 == curr_id2) {
			initial_sel = items.back().val;
		}
		menu_enrolls.push_back(&enroll);
	}

	VALIDATE(menu_enrolls.size() == items.size() - 1, null_str);

	if (items.size() == 1) { // only empty item
		std::string msg = _("wko^kcoach select coruse, but no courses available.");
		gui2::show_message(null_str, msg);
		return;
	}

	gui2::tmenu dlg(items, initial_sel, nullptr, true);
	dlg.show(widget.get_x(), widget.get_y() + widget.get_height() + 16 * gui2::twidget::hdpi_scale);
	if (dlg.get_retval() != gui2::twindow::OK) {
		return;
	}

	int cursel = dlg.selected_val();

	if (cursel != EMPTY_MAGIC_VAL) {
		const aplt::twkocourse_enroll& sel_enroll = *menu_enrolls[cursel];
		VALIDATE(wkocourses_.count(sel_enroll.id2) != 0, null_str);
		const aplt::twkocourse& sel_wkocourse = wkocourses_.find(sel_enroll.id2)->second;

		wkocoach->set_aplt(sel_enroll.aplt);
		wkocoach->set_course_id(sel_wkocourse.id);
		wkocoach->set_course_title(sel_wkocourse.title);

	} else {
		wkocoach->set_aplt(null_str);
		wkocoach->set_course_id(null_str);
		wkocoach->set_course_title(null_str);
	}

	write_curr_wkocoach_pb3();

	update_course_label();
	// widget.set_label(new_label);
}

void tkcoachc::update_lesson_label()
{
	const pb2::twkocoach& curr_wkocoach = curr_wkocoach_pb_.wkocoach();
	std::string label = aplt::get_wkocoach_lesson_str(curr_wkocoach.lesson());
	if (curr_wkocoach.lesson() == nposm) {
		label = ht::generate_format(label, font::WARN_COLOR);
	}
	lesson_widget_->set_label(label);
}

bool tkcoachc::did_verify_lesson(const std::string& _label, const std::string& initial) const
{
	std::string label = _label;
	utils::strip(label);

	if (label == initial) {
		return false;
	}

	int n = utils::to_int(label);
	if (!is_valid_wkocoach_lesson(n) && !label.empty()) {
		return false;
	}

	return true;
}

void tkcoachc::click_lesson(tbutton& widget)
{
	pb2::twkocoach& wkocoach = *curr_wkocoach_pb_.mutable_wkocoach();

	utils::string_map symbols;

	std::string title = _("wko^Edit lesson");
	std::string prefix;

	int lesson = wkocoach.lesson();
	std::string placeholder;
	const std::string initial = is_valid_wkocoach_lesson(lesson)? str_cast(lesson): null_str;

	int max_chars = 3;
	symbols["min"] = str_cast(MIN_WKOCOACH_LESSON);
	symbols["max"] = str_cast(MAX_WKOCOACH_LESSON);
	std::string remark = vgettext2("wko^set lesson remark, $min, $max", symbols);

	std::vector<std::pair<std::string, std::string> > freq_vals;
	SDL_Range range = {1, 10};
	if (is_valid_wkocoach_lesson(lesson)) {
		range.min = lesson - 5;
		range.max = lesson + 5;

		freq_vals.push_back(std::make_pair(null_str, aplt::get_wkocoach_lesson_str(nposm)));
	}

	for (int n = range.min; n <= range.max; n ++) {
		if (!is_valid_wkocoach_lesson(n)) {
			continue;
		}
		if (n == lesson) {
			// continue;
		}
		freq_vals.push_back(std::make_pair(str_cast(n), null_str));
	}


	std::string new_label;
	{
		gui2::tedit_box_param param(title, prefix, placeholder, initial, remark, null_str, _("OK"), max_chars, gui2::tedit_box_param::show_cancel);
		param.freq_vals = freq_vals;
		param.did_text_changed = std::bind(&tkcoachc::did_verify_lesson, this, _1, std::ref(initial));
		{
			gui2::tedit_box dlg(param);
			// it is in landscape, on android/ios, soft-keyboard is almost height.
			dlg.show(nposm, window_->get_height() / 5); // / 5
			if (dlg.get_retval() != gui2::twindow::OK) {
				return;
			}
		}
		new_label = param.result;
	}

	int new_lesson = nposm;
	if (!new_label.empty()) {
		new_lesson = utils::to_int(new_label);
		VALIDATE(is_valid_wkocoach_lesson(new_lesson), null_str);
	}
	VALIDATE(new_lesson != lesson, null_str);

	wkocoach.set_lesson(new_lesson);
	write_curr_wkocoach_pb3();

	update_lesson_label();
	update_user_grid(false);
}

//
// prep layer
//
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

void tkcoachc::add_or_undo_ex_set(int phase, int ex_at, bool add)
{
	// pb2::twkocoach* curr_wkocoach = curr_wkocoach_pb_.mutable_wkocoach();
	pb2::texercise* ex = mutable_ex_from_ex_at(phase, ex_at);

	int actual_size = ex->actual_sets_size();
	int planned_size = ex->planned_sets_size();
	VALIDATE(actual_size == planned_size, null_str);

	if (add) {
		// add msg
		pb2::texercise_set* new_ex_set = ex->add_planned_sets();
		new_ex_set->CopyFrom(ex->actual_sets(actual_size - 1));

		ex->mutable_tmp_set()->CopyFrom(ex->planned_sets(ex->actual_sets_size()));

		VALIDATE(ex->planned_sets_size() == planned_size + 1, null_str);
		
	} else {
		// undo msg
		int tmp_from_at = actual_size - 2;
		if (tmp_from_at < 0) {
			tmp_from_at = actual_size - 1;
		}
		ex->mutable_tmp_set()->CopyFrom(ex->actual_sets(tmp_from_at));

		ex->mutable_actual_sets()->DeleteSubrange(actual_size - 1, 1);

		VALIDATE(ex->actual_sets_size() + 1 == actual_size, null_str);
	}

	VALIDATE(ex->actual_sets_size() + 1 == ex->planned_sets_size(), null_str);
	write_curr_wkocoach_pb3();

	did_ex_or_set_count_changed(phase);
}

void tkcoachc::click_start_workout(tbutton& widget)
{
	VALIDATE(curr_layer_ == PREP_LAYER, null_str);

	std::string msg = _("wko^Do you want to start workout?");
	if (gui2::show_message2(null_str, msg, gui2::tmessage::yes_no_buttons) != gui2::twindow::OK) {
		return;
	}

	pb2::twkocoach* curr_wkocoach = curr_wkocoach_pb_.mutable_wkocoach();
	VALIDATE(curr_wkocoach->start_time() == nposm, null_str);

	curr_wkocoach->set_start_time(time(nullptr));
	write_curr_wkocoach_pb3();
	                             
	navigation_report_->select_item(min_workout3_layer_ + WORKOUT_LAYER);
}

void tkcoachc::click_finish_workout(tbutton& widget)
{
	VALIDATE(curr_layer_ == SUMMARY_LAYER, null_str);

	if (!check_wokout_started_for_23phase(calc_rect_center(widget.get_rect()))) {
		return;
	}

	utils::string_map symbols;
	symbols["hours"] = str_cast(health_pb_.health_overwrite_confirm_s() / 3600);
	std::string msg = vgettext2("wko^Do you want to finish workout? $hours", symbols);
	symbols["action"] = _("Archive");
	if (gui2::show_message2(null_str, msg, gui2::tmessage::yes_no_buttons, null_str, null_str,
		vgettext2("Confirm $action", symbols), _("Cancel")) != gui2::twindow::OK) {
		return;
	}

	pb2::twkocoach* curr_wkocoach = curr_wkocoach_pb_.mutable_wkocoach();
	// VALIDATE(curr_wkocoach->end_time() == nposm, null_str);

	curr_wkocoach->set_end_time(time(nullptr));
	write_curr_wkocoach_pb3();

	int wkocoach_count = day_wkocoaches_pb_.wkocoaches_size();
	for (int at = 0; at < wkocoach_count; at ++) {
		pb2::twkocoach* day_wkocoach = day_wkocoaches_pb_.mutable_wkocoaches(at);
		if (day_wkocoach->session_id() == curr_wkocoach->session_id()) {
			int64_t day_t = day_wkocoach->last_write_time();
			int64_t curr_t = curr_wkocoach->last_write_time();
			VALIDATE(curr_t >= day_t, null_str);

			day_wkocoach->CopyFrom(*curr_wkocoach);
		}
	}

	write_day_wkocoaches_pb(day_wkocoaches_pb_);

	update_finished_workout_widget_label();
}

void tkcoachc::click_goto_health(tbutton& widget)
{
	if (!will_enter_landscape_module(base_driver_, aplt::all_fake_applets.find(aplt::builtinid_health)->second.name))  {
		return;
	}
	window_->set_retval(HEALTH);
}

void tkcoachc::update_start_workout_widget_label()
{
	const pb2::twkocoach& curr_wkocoach = curr_wkocoach_pb_.wkocoach();

	bool unstart = curr_wkocoach.start_time() == nposm;

	start_workout_widget_->set_visible(unstart? twidget::VISIBLE: twidget::INVISIBLE);
	started_workout_label_widget_->set_visible(unstart? twidget::INVISIBLE: twidget::VISIBLE);

	if (!unstart) {
		std::string msg;
		if (curr_wkocoach.end_time() == nposm) {
			msg = _("wko^Workout in progress... Use bottom nav to continue");

		} else {
			msg = _("wko^Session Complete");
		}
		started_workout_label_widget_->set_label(msg);
	}
}

void tkcoachc::update_finished_workout_widget_label()
{
	const pb2::twkocoach& curr_wkocoach = curr_wkocoach_pb_.wkocoach();

	bool finished = curr_wkocoach.end_time() != nposm;

	finish_workout_widget_->set_visible(finished? twidget::INVISIBLE: twidget::VISIBLE);
	finished_workout_grid_->set_visible(finished? twidget::VISIBLE: twidget::INVISIBLE);

	if (finished) {
		utils::string_map symbols;
		symbols["time"] = utils::format_time_date(curr_wkocoach.end_time());

		std::string msg = vgettext2("This workout was successfully archived on $time", symbols);
		finished_workout_label_widget_->set_label(msg);
	}
}

//
// workout layer
//
void tkcoachc::click_workout_finish_set(tbutton& widget)
{
	VALIDATE(next_finish_set_active_ticks_ == 0, null_str);
	if (!check_wokout_started_for_23phase(calc_rect_center(widget.get_rect()))) {
		return;
	}

	int phase = curr_layer_;
	int ex_at = curr_ex_at_;

	pb2::texercise* ex = mutable_ex_from_ex_at(phase, ex_at);

	ex->mutable_tmp_set()->set_record_time(time(nullptr));
	VALIDATE(curr_set_at_ == ex->actual_sets_size(), null_str);

	VALIDATE(ex->actual_sets_size() < ex->planned_sets_size(), null_str);
	pb2::texercise_set* new_ex_set = ex->add_actual_sets();
	new_ex_set->CopyFrom(ex->tmp_set());

	if (ex->actual_sets_size() < ex->planned_sets_size()) {
		ex->mutable_tmp_set()->CopyFrom(ex->planned_sets(ex->actual_sets_size()));
	}

	write_curr_wkocoach_pb3();

	ex_report_->set_chip_label(ex_at, generate_ex_name_for_report(*ex));

	if (ex->actual_sets_size() < ex->planned_sets_size()) {
		curr_set_at_ ++;

	} else {
		// insert_set_widget_->set_visible(twidget::VISIBLE);
	}
	update_3widget_when_set_list_size_changed(*ex);

	did_ex_or_set_count_changed(phase);

	if (widget.get_visible() == twidget::VISIBLE) {
		next_finish_set_active_ticks_ = SDL_GetTicks() + finish_set_cooldown_threshold_ms_;
		update_finish_set_ui(*ex);
	}
}

void tkcoachc::click_workout_save_set(tbutton& widget)
{
	if (!check_wokout_started_for_23phase(calc_rect_center(widget.get_rect()))) {
		return;
	}

	VALIDATE(is_coach_, null_str);

	int phase = curr_layer_;
	int ex_at = curr_ex_at_;

	pb2::texercise* ex = mutable_ex_from_ex_at(phase, ex_at);

	// save tmp_set to this set
	VALIDATE(curr_set_at_ >= 0 && curr_set_at_ < ex->actual_sets_size(), null_str);

	ex->mutable_actual_sets(curr_set_at_)->CopyFrom(ex->tmp_set());
	write_curr_wkocoach_pb3();

	update_save_set_ui(*ex);
}

void tkcoachc::click_fold_set_list(tbutton& widget)
{
	std::string action = fold_set_list_? _("Expand history"): _("Fold history");
	if (!can_continue_if_save_set_active(action)) {
		return;
	}

	handle_fold_set_list();
/*
	tmsg_data_fold_set_list* pdata = new tmsg_data_fold_set_list();
	rtc::Thread::Current()->Post(RTC_FROM_HERE, this, MSG_FOLD_SET_LIST, pdata);
*/
}

void tkcoachc::update_use_single_summary_label(const pb2::twkocoach& wkocoach)
{
	std::string label;
	if (wkocoach.use_single_summary()) {
		label = _("wko^Use Split Tags");

	} else {
		label = _("wko^Edit as Paragraph");
	}
	use_single_summary_widget_->set_label(ht::generate_format(label, font::LINK_COLOR));
}

void tkcoachc::did_use_single_summary_changed(const pb2::twkocoach& wkocoach)
{
	bool new_use_single_summary = wkocoach.use_single_summary();

	update_use_single_summary_label(wkocoach);

	curr_snote_layer_ = new_use_single_summary? SNOTE_SINGLE_LAYER: SNOTE_SPLIT_LAYER;
	snote_stack_->set_radio_layer(curr_snote_layer_);

	for (int cgid = 0; cgid < cgid_count; cgid ++) {
		if (!is_snote_3cgid(cgid)) {
			continue;
		}
		tcgfield& field = cgfields_.find(cgid)->second;
		field.panel_widget->set_visible(new_use_single_summary? twidget::INVISIBLE: twidget::VISIBLE);
	}

	tcgfield& field = cgfields_.find(cgid_summary_note)->second;

	std::string new_summary_note = health_pb_.get_wkocoach_summary_note2(wkocoach);
	field.val_widget->set_label(new_summary_note);
}

void tkcoachc::click_use_single_summary(tbutton& widget)
{
	pb2::twkocoach& wkocoach = *curr_wkocoach_pb_.mutable_wkocoach();

	const bool split3_to_pb_summary_note = true;
	if (wkocoach.use_single_summary()) {
		const std::string summary_note = wkocoach.summary_note();
		if (!summary_note.empty() && summary_note != health_pb_.join_summary_note(wkocoach, false)) {
			std::string msg = _("wko^The current text will be replaced by tags in split mode.");
			if (gui2::show_message2(null_str, msg, gui2::tmessage::yes_no_buttons) != gui2::twindow::OK) {
				return;
			}
		}

	} else if (split3_to_pb_summary_note) {
		wkocoach.set_summary_note(health_pb_.join_summary_note(wkocoach));
	}

	wkocoach.set_use_single_summary(!wkocoach.use_single_summary());

	did_use_single_summary_changed(wkocoach);

	if (wkocoach.use_single_summary() && split3_to_pb_summary_note) {
		tcgfield& field = cgfields_.find(cgid_summary_note)->second;
		did_snote_val_changed(*field.val_widget);
	}

	saver_set_changed(saver_summary);
}

void tkcoachc::did_snote_val_changed(tlabel& widget)
{
	const std::string& label = widget.label();

	const pb2::twkocoach& wkocoach = curr_wkocoach_pb_.wkocoach();
	int snote_layer = wkocoach.use_single_summary()? SNOTE_SINGLE_LAYER: SNOTE_SPLIT_LAYER;
	VALIDATE(snote_layer == curr_snote_layer_, null_str);

	tbutton* copy_widget = nullptr;
	if (wkocoach.use_single_summary()) {
		copy_widget = snote_single_copy_widget_;
	} else {
		copy_widget = snote_split_copy_widget_;
	}
	copy_widget->set_active(!label.empty());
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

	if (next_finish_set_active_ticks_ != 0) {
		const pb2::twkocoach& wkocoach = curr_wkocoach_pb_.wkocoach();
		const pb2::texercise* ex = nullptr;
		if (curr_layer_ != nposm && curr_ex_at_ != nposm) {
			ex = &aplt::ex_from_ex_at(wkocoach, curr_layer_, curr_ex_at_);
		}

		if (now >= next_finish_set_active_ticks_ || ex == nullptr) {
			zero_next_finish_set_active_ticks();
		}

		if (ex != nullptr) {
			update_finish_set_ui(*ex);	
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

	case MSG_FOLD_SET_LIST:
		{
			tmsg_data_fold_set_list* pdata = static_cast<tmsg_data_fold_set_list*>(msg->pdata);
			handle_fold_set_list();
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

} // namespace gui2

