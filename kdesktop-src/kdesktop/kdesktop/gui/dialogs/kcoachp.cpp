#define GETTEXT_DOMAIN "kdesktop-lib"

#include "gui/dialogs/kcoachp.hpp"

#include "gui/widgets/label.hpp"
#include "gui/widgets/button.hpp"
#include "gui/widgets/toggle_button.hpp"
#include "gui/widgets/text_box.hpp"
#include "gui/widgets/listbox.hpp"
#include "gui/widgets/report.hpp"
#include "gui/widgets/stack.hpp"
#include "gui/widgets/chip_group.hpp"
#include "gui/widgets/scroll_text_box.hpp"
#include "gui/widgets/toast.hpp"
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
// #include "net.hpp"
// #include "health.hpp"
#include "health_pb.hpp"
#include "font.hpp"
#include "protobuf.hpp"


using namespace std::placeholders;

namespace gui2 {

REGISTER_DIALOG(kdesktop, kcoachp)


tkcoachp::tkcoachp(std::map<aplt::taplt_key, aplt::tapplet>& applets,
	aplt::thealth_pb& health_pb, pb2::tusers& users_pb, 
	pb2::tday_wkocoaches& day_wkocoaches_pb, pb2::tcurr_wkocoach& curr_wkocoach_pb)
	: tkcoach(kcoach_mode_plan, applets, health_pb, users_pb, day_wkocoaches_pb, curr_wkocoach_pb)
	, curr_top_layer_(nposm)
	// , curr_ex_at_(nposm)
	// , curr_set_at_(nposm)
	// , last_write_curr_pb_ticks_(0)
	// , lesson_widget_(nullptr)
	// , body_widget_(nullptr)
	// , navigation_report_(nullptr)
	, top_stack_(nullptr)
	, insert_plan_widget_(nullptr)
	, wkocoach_list_(nullptr)
	, sleep_quality_report_(nullptr)
	, pain_report_(nullptr)
	, toggle_target_muscle_widget_(nullptr)
	, start_workout_widget_(nullptr)
	// , set_list_(nullptr)
	// , progress_widget_(nullptr)
{
	set_timer_interval(800);

/*
	int wkocoach_at = aplt::find_at_by_session_id(day_wkocoaches_pb_, curr_wkocoach_pb_.wkocoach().session_id());
	VALIDATE(wkocoach_at != nposm, null_str);
	pb2::twkocoach* wkocoach = day_wkocoaches_pb_.mutable_wkocoaches(wkocoach_at);
	extract_to_template(*wkocoach);

	write_day_wkocoaches_pb(day_wkocoaches_pb_);

	curr_wkocoach_pb_.mutable_wkocoach()->CopyFrom(*wkocoach);
	write_curr_wkocoach_pb3();
*/
}

tkcoachp::~tkcoachp()
{
}

void tkcoachp::pre_show()
{
	window_->set_escape_disabled(true);
	window_->set_label("misc/bg_ffffff.png");

	tkcoach::pre_show(*window_);

	tstack* stack = find_widget<tstack>(window_, "top_stack", false, true);
	pre_top_plan(*stack->layer(TOP_PLAN_LAYER));
	pre_top_workout(*stack->layer(TOP_WORKOUT_LAYER));
	top_stack_ = stack;

	int startup_layer = 0;
	navigation_report_->select_item(startup_layer);
}

void tkcoachp::post_show()
{
	post_show2();
}


void tkcoachp::app_first_drawn()
{
	// event_list in in event_layer, place it here is no effect.
/*
	if (event_list_->rows() > 0) {
		tmsg_data_listbox_scroll_to_bottom* pdata = new tmsg_data_listbox_scroll_to_bottom(*window_, *event_list_);
		rtc::Thread::Current()->Post(RTC_FROM_HERE, this, POST_MSG_LOGS_SCROLL_TO_BOTTOM, pdata);
	}
*/
}

void tkcoachp::pre_top_plan(tgrid& grid)
{
	tbutton* button = find_widget<tbutton>(&grid, "insert_plan", false, true);
	connect_signal_mouse_left_click(
			  *button
			, std::bind(
			&tkcoachp::click_insert_wkocoach
			, this, std::ref(*button)));
	button->set_border("bg_12_3498db");
	insert_plan_widget_ = button;

	tlistbox* list = find_widget<tlistbox>(&grid, "wkocoach_list", false, true);
	list->enable_select(true);
	list->set_did_row_changed(std::bind(&tkcoachp::did_wkocoach_list_changed, this, _1, _2));
	
	wkocoach_list_ = list;
}

void tkcoachp::pre_top_workout(tgrid& grid)
{
	pre_exercise_panel(grid);
	find_widget<tgrid>(window_, "exercises_bh_grid", false).set_visible(twidget::INVISIBLE);

	VALIDATE(body_widget_ != nullptr, null_str);

	tstack* stack = body_widget_;
	pre_prep(*stack->layer(PREP_LAYER));
	pre_workout(*stack->layer(WORKOUT_LAYER));
	pre_summary(*stack->layer(SUMMARY_LAYER));
}

void tkcoachp::pre_prep(tgrid& grid)
{
	// std::stringstream ss;
	// utils::string_map symbols;

	tpanel* cg_panel = find_widget<tpanel>(&grid, "cg_sleep_quality_panel", false, true);
	cgfield_pre(cgid_sleep_quality, null_str, "sleep_quality_tags", *cg_panel);

	cg_panel = find_widget<tpanel>(&grid, "cg_pain_panel", false, true);
	cgfield_pre(cgid_pain, null_str, "pain_tags", *cg_panel);

	cg_panel = find_widget<tpanel>(&grid, "cg_body_parts_panel", false, true);
	cgfield_pre(cgid_body_parts, null_str, "body_parts_tags", *cg_panel);

	cg_panel = find_widget<tpanel>(&grid, "cg_target_muscles_panel", false, true);
	cgfield_pre(cgid_target_muscles, null_str, "target_muscle_tags", *cg_panel);
}

void tkcoachp::pre_workout(tgrid& grid)
{
	tpanel* cg_panel = find_widget<tpanel>(&grid, "cg_ex_note_panel", false, true);
	cgfield_pre(cgid_ex_note, null_str, "ex_note_tags", *cg_panel);
}

void tkcoachp::pre_summary(tgrid& grid)
{
	tpanel* cg_panel = find_widget<tpanel>(&grid, "cg_status_panel", false, true);
	cgfield_pre(cgid_status, null_str, "status_tags", *cg_panel);

	cg_panel = find_widget<tpanel>(&grid, "cg_performance_panel", false, true);
	cgfield_pre(cgid_performance, null_str, "performance_tags", *cg_panel);

	cg_panel = find_widget<tpanel>(&grid, "cg_homework_panel", false, true);
	cgfield_pre(cgid_homework, null_str, "homework_tags", *cg_panel);
}

bool tkcoachp::app_did_navigation_pre_change(treport& report, ttoggle_button& from, ttoggle_button& to)
{
	int desire_lay = to.at();
	if (desire_lay != PLAN_LAYER) {
		int status = aplt::get_wkocoach_status(curr_wkocoach_pb_.wkocoach());
		if (!wkocoach_status_can_plan_3workouts(status)) {
			std::string msg = _("wko^cannot enter plan_3workouts");
			// gui2::show_message(null_str, msg);
			window_->toast().start(SDL_Point{nposm, nposm}, nposm, msg);
			return false;
		}
/*
		if (!aplt::is_curr_wkocoach_pb_valid(curr_wkocoach_pb_)) {
			// draft
			new_draft_wkocoach_to_day_wkocoaches_pb(day_wkocoaches_pb_);
			sync_day_and_curr_pb(day_wkocoaches_pb_, curr_wkocoach_pb_);
		}
*/
	}

	return true;
}
/*
std::string generate_ex_name_for_report(const pb2::texercise& ex)
{
	std::string result = ex.exercise_name();
	result.append("(" + str_cast(ex.planned_sets_size()) + ")");
	return result;
}
*/
void tkcoachp::app_did_navigation_changed(treport& report, ttoggle_button& row)
{
	int new_layer = row.at();

	curr_top_layer_ = new_layer == PLAN_LAYER? TOP_PLAN_LAYER: TOP_WORKOUT_LAYER;
	top_stack_->set_radio_layer(curr_top_layer_);
	if (curr_top_layer_ == TOP_PLAN_LAYER) {
		curr_layer_ = nposm;
		curr_ex_at_ = nposm;
		curr_set_at_ = nposm;

		sync_day_and_curr_pb(day_wkocoaches_pb_, curr_wkocoach_pb_);
		reload_wkocoach_list(*wkocoach_list_);
		return;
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

std::string plan_get_wkocoach_title(const pb2::twkocoach& wkocoach)
{
	std::string result = _("No Course Linked");
	const std::string course_title = wkocoach.course_title();
	if (!course_title.empty()) {
		result = course_title;
	} else {
		result = ht::generate_format(result, font::GRAY_COLOR);
	}
	result += " . " + aplt::get_wkocoach_lesson_str(wkocoach.lesson());

	return result;
}

void tkcoachp::app_did_student_or_coach_changed(bool is_student)
{
	if (curr_layer_ != nposm) {
		return;
	}
	VALIDATE(curr_top_layer_ == TOP_PLAN_LAYER, null_str);

	ttoggle_panel* cursel = wkocoach_list_->cursel();
	VALIDATE(cursel != nullptr, null_str);

	const pb2::twkocoach& wkocoach = curr_wkocoach_pb_.wkocoach();
	cursel->set_child_label("user", plan_get_wkocoach_user(wkocoach));
	cursel->set_child_label("desc", plan_get_wkocoach_desc(wkocoach));
}

//
// plan_layer
//
void tkcoachp::switch_curr_wkocoach_if_necessary(const pb2::twkocoach& day_wkocoach)
{
	int64_t curr_session_id = curr_wkocoach_pb_.wkocoach().session_id();
	if (day_wkocoach.session_id() != curr_session_id) {
		curr_wkocoach_pb_.mutable_wkocoach()->CopyFrom(day_wkocoach);
		cgfield_did_wkocoach_changed();

		write_curr_wkocoach_pb2(false);

		update_user_grid(true);
		update_user_grid(false);
	}
}

void tkcoachp::did_wkocoach_list_changed(tlistbox& list, ttoggle_panel& row)
{
	const twkocoach_key& key = wkocoach_keys_[row.at()];

	const pb2::twkocoach& wkocoach = day_wkocoaches_pb_.wkocoaches(key.wkocoach_at);
	switch_curr_wkocoach_if_necessary(wkocoach);
/*
	int64_t curr_session_id = curr_wkocoach_pb_.wkocoach().session_id();
	if (wkocoach.session_id() != curr_session_id) {
		curr_wkocoach_pb_.mutable_wkocoach()->CopyFrom(wkocoach);
		// too freq
		write_curr_wkocoach_pb2(false);
	}
*/
}

std::string tkcoachp::plan_get_wkocoach_user(const pb2::twkocoach& wkocoach) const
{
	std::string result;

	int64_t student_uid = wkocoach.student_uid();
	if (is_valid_uid(student_uid)) {
		result = wkocoach.student_nickname();
	}

	result += " / " + aplt::wkocoach_user_cgfield_join_repeated(wkocoach, user_cgid_training_goals);

	return result;
}

std::string tkcoachp::plan_get_wkocoach_desc(const pb2::twkocoach& wkocoach) const
{
	std::stringstream ss;
	ss << utils::format_time_date(wkocoach.last_write_time()) << " . ";

	int ex_size_arr[phase_count] = {0};
	int total = 0;
	for (int phase = 0; phase < phase_count; phase ++) {
		ex_size_arr[phase] = aplt::ex_size_from_phase(wkocoach, phase);
		total += ex_size_arr[phase];
	}
	char buf[64];
	SDL_snprintf(buf, sizeof(buf), "%i(%i + %i + %i)", total, 
		ex_size_arr[phase_prep], ex_size_arr[phase_workout], ex_size_arr[phase_summary]);

	utils::string_map symbols;
	symbols["count"] = buf;
	ss << vgettext2("Contains $count exercises", symbols);

	// ss << "\n";
	// ss << wkocoach.session_id();

	return ss.str();
}

void tkcoachp::which_visible_by_status(const pb2::twkocoach& wkocoach, int status, tbutton& goto_plan, tbutton& goto_coach, tbutton& to_tpl)
{
	VALIDATE(status >= 0 && status < aplt::wkocoach_status_count, null_str);

	bool goto_plan_visible = false;
	bool goto_coach_visible = false;
	bool to_tpl_visible = false;

	if (status == aplt::wkocoach_draft || status == aplt::wkocoach_plan_tpl) {
		goto_plan_visible = true;
		int workout_ex_size = aplt::ex_size_from_phase(wkocoach, phase_workout);
		goto_coach_visible = workout_ex_size != 0;

	} else if (status == aplt::wkocoach_in_coach || status == aplt::wkocoach_archived) {
		goto_coach_visible = true;
		to_tpl_visible = true;

	} else {
		VALIDATE(status == aplt::wkocoach_corrupted, null_str);
	}

	goto_plan.set_visible(goto_plan_visible? twidget::VISIBLE: twidget::INVISIBLE);
	goto_coach.set_visible(goto_coach_visible? twidget::VISIBLE: twidget::INVISIBLE);
	to_tpl.set_visible(to_tpl_visible? twidget::VISIBLE: twidget::INVISIBLE);
}

void tkcoachp::reload_wkocoach_list(tlistbox& list)
{
	VALIDATE(curr_top_layer_ == TOP_PLAN_LAYER, null_str);

	VALIDATE(list.rows() == (int)wkocoach_keys_.size(), null_str);
	list.clear();
	wkocoach_keys_.clear();

	int wkocoach_count = day_wkocoaches_pb_.wkocoaches_size();
	std::set<twkocoach_key> set_wkocoach_keys;
	for (int at = 0; at < wkocoach_count; at ++) {
		const pb2::twkocoach& wkocoach = day_wkocoaches_pb_.wkocoaches(at);
		set_wkocoach_keys.insert(twkocoach_key(wkocoach.last_write_time(), wkocoach.session_id(), at));
	}

	utils::string_map symbols;
	std::map<std::string, std::string> data;
	std::string desc;

	int64_t curr_session_id = curr_wkocoach_pb_.wkocoach().session_id();
	int sel = nposm;

	int key_at = 0;
	for (std::set<twkocoach_key>::const_iterator it = set_wkocoach_keys.begin(); it != set_wkocoach_keys.end(); ++ it, key_at ++) {
		const twkocoach_key& key = *it;
		wkocoach_keys_.push_back(key);

		const pb2::twkocoach& wkocoach = day_wkocoaches_pb_.wkocoaches(key.wkocoach_at);
		if (wkocoach.session_id() == curr_session_id) {
			sel = key_at;
		}

		int status = aplt::get_wkocoach_status(wkocoach);
		VALIDATE(status != nposm, null_str);

		data["title"] = plan_get_wkocoach_title(wkocoach);
		data["status"] = aplt::wkocoach_statuses.find(status)->second.name;
		data["user"] = plan_get_wkocoach_user(wkocoach);
		data["desc"] = plan_get_wkocoach_desc(wkocoach);
		
		ttoggle_panel& row = list.insert_row(data);
		VALIDATE(row.at() == key_at, null_str);
		row.set_border("bg_12_e8f5e9_line");
		// row.set_border("bg_12_0d3e2b");

		// find_widget<tpanel>(&row, "row_panel", false, true)->set_border("bg_12_f2f2f7");
		find_widget<tpanel>(&row, "row_panel", false, true)->set_border("bg_12_ffffff");

		tbutton* button = find_widget<tbutton>(&row, "goto_plan", false, true);
		connect_signal_mouse_left_click(
				*button
			, std::bind(
			&tkcoachp::click_goto_plan
			, this, std::ref(*button), row.at()));
		button->set_border("bg_12_3498db");
		tbutton* goto_plan_widget = button;

		button = find_widget<tbutton>(&row, "goto_coach", false, true);
		connect_signal_mouse_left_click(
				*button
			, std::bind(
			&tkcoachp::click_goto_coach
			, this, std::ref(*button), row.at()));
		button->set_border("bg_12_0d3e2b");
		tbutton* goto_coach_widget = button;

		button = find_widget<tbutton>(&row, "to_tpl", false, true);
		connect_signal_mouse_left_click(
				*button
			, std::bind(
			&tkcoachp::click_extract_to_tpl
			, this, std::ref(*button), row.at()));
		button->set_border("bg_12_ffffff_4caf50");
		button->set_label(ht::generate_format(_("Extract to template"), 0xff4caf50));
		tbutton* to_tpl_widget = button;

		which_visible_by_status(wkocoach, status, *goto_plan_widget, *goto_coach_widget, *to_tpl_widget);;

		button = find_widget<tbutton>(&row, "erase", false, true);
		connect_signal_mouse_left_click(
				*button
			, std::bind(
			&tkcoachp::click_erase_wkocoach
			, this, std::ref(*button), row.at()));
		if (set_wkocoach_keys.size() == 1) {
			// at least exsit one wkocoach.
			button->set_visible(twidget::INVISIBLE);
		}
	}

	if (sel != nposm) {
		list.select_row(sel);
	}

	VALIDATE(list.rows() == (int)wkocoach_keys_.size(), null_str);
}

void tkcoachp::click_insert_wkocoach(tbutton& widget)
{
	new_draft_wkocoach_to_day_wkocoaches_pb(day_wkocoaches_pb_);
	// don't sync curr.pb and day.pb. -- curr.pb maybe in coaching.

	reload_wkocoach_list(*wkocoach_list_);
}

void tkcoachp::click_goto_plan(tbutton& widdget, int key_at)
{
	const twkocoach_key& key = wkocoach_keys_[key_at];
	const pb2::twkocoach& wkocoach = day_wkocoaches_pb_.wkocoaches(key.wkocoach_at);
	switch_curr_wkocoach_if_necessary(wkocoach);

	navigation_report_->select_item(min_workout3_layer_ + PREP_LAYER);
}

void tkcoachp::click_goto_coach(tbutton& widdget, int key_at)
{
	const twkocoach_key& key = wkocoach_keys_[key_at];
	const pb2::twkocoach& wkocoach = day_wkocoaches_pb_.wkocoaches(key.wkocoach_at);
	switch_curr_wkocoach_if_necessary(wkocoach);

	VALIDATE(mode_ == kcoach_mode_plan, null_str);
	preferences::set_kcoach_mode(kcoach_modes.find(kcoach_mode_coach)->second.id);
	window_->set_retval(KCOACH);
}

void tkcoachp::click_extract_to_tpl(tbutton& widdget, int key_at)
{
	const twkocoach_key& key = wkocoach_keys_[key_at];

	VALIDATE(key.wkocoach_at >= 0 && key.wkocoach_at < day_wkocoaches_pb_.wkocoaches_size(), null_str);
	const pb2::twkocoach& day_wkocoach = day_wkocoaches_pb_.wkocoaches(key.wkocoach_at);
	pb2::twkocoach& mutable_day_wkocoach = *day_wkocoaches_pb_.mutable_wkocoaches(key.wkocoach_at);

	int status = aplt::get_wkocoach_status(day_wkocoach);
	VALIDATE(status == aplt::wkocoach_in_coach || status == aplt::wkocoach_archived, null_str);

	if (wkocoach_status_can_to_health(status)) {
		if (!health_pb_.sync_one_day_wkocoach_to_health_pb(mutable_day_wkocoach, true)) {
			return;
		}

	} else {
		std::string msg = _("wko^extract to template, archived warning");
		if (gui2::show_message2(null_str, msg, gui2::tmessage::yes_no_buttons) != gui2::twindow::OK) {
			return;
		}
	}

	int64_t curr_session_id = curr_wkocoach_pb_.wkocoach().session_id();
	bool curr_pb_dirty = curr_session_id == day_wkocoach.session_id();

	aplt::wkocoach_extract_to_tpl(mutable_day_wkocoach);

	if (curr_pb_dirty) {
		curr_wkocoach_pb_.mutable_wkocoach()->CopyFrom(mutable_day_wkocoach);
		write_curr_wkocoach_pb3();
	}

	write_day_wkocoaches_pb2();

	reload_wkocoach_list(*wkocoach_list_);
}

void tkcoachp::click_erase_wkocoach(tbutton& widget, int key_at)
{
	const twkocoach_key& key = wkocoach_keys_[key_at];

	VALIDATE(day_wkocoaches_pb_.wkocoaches_size() >= 2, null_str);

	VALIDATE(key.wkocoach_at >= 0 && key.wkocoach_at < day_wkocoaches_pb_.wkocoaches_size(), null_str);
	pb2::twkocoach* day_wkocoach = day_wkocoaches_pb_.mutable_wkocoaches(key.wkocoach_at);

	std::string name = plan_get_wkocoach_title(*day_wkocoach);
	const std::string msg = i18n::freq_msgstr_2str(i18n::msgid_confirm_delete_2str, _("Plan"), name);
	if (gui2::show_message2(null_str, msg, gui2::tmessage::yes_no_buttons) != gui2::twindow::OK) {
		return;
	}

	int64_t curr_session_id = curr_wkocoach_pb_.wkocoach().session_id();
	bool curr_pb_dirty = curr_session_id == day_wkocoach->session_id();

	day_wkocoaches_pb_.mutable_wkocoaches()->DeleteSubrange(key.wkocoach_at, 1);
	write_day_wkocoaches_pb2();

	if (curr_pb_dirty) {
		aplt::set_curr_wkocoach_pb_corrupted(curr_wkocoach_pb_);
		sync_day_and_curr_pb(day_wkocoaches_pb_, curr_wkocoach_pb_);
	}
	reload_wkocoach_list(*wkocoach_list_);
}

//
// prep layer
//
pb2::texercise* tkcoachp::mutable_ex_from_ex_at(int phase, int ex_at)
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

//
// workout layer
//

void tkcoachp::did_ratio_switchable_changed(ttoggle_button& widget)
{
	preferences::set_ratioswitchable(widget.get_value());
}

void tkcoachp::did_text_box_changed(tgrid& grid, ttext_box& widget)
{
}

//
// workout layer
//

//
// summary layer
//


// === magic section

void tkcoachp::app_timer_handler(uint32_t now)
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

void tkcoachp::app_OnMessage(rtc::Message* msg)
{
	switch (msg->message_id) {
	case MSG_ADD_OR_UNDO_EX_SET:
		{
			VALIDATE(false, null_str);
			tmsg_data_add_or_undo_ex_set* pdata = static_cast<tmsg_data_add_or_undo_ex_set*>(msg->pdata);
			// add_or_undo_ex_set(pdata->prep? phase_prep: phase_summary, pdata->ex_at, pdata->add);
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

