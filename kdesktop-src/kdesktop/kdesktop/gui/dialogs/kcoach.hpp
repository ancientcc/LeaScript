#ifndef GUI_DIALOGS_KCOACH_HPP
#define GUI_DIALOGS_KCOACH_HPP


#include "aplt2.hpp"
#include "ruser.hpp"
#include "users.pb.h"
#include "wkocoaches.pb.h"
#include "gui/widgets/chip_group.hpp"
#include "gui/dialogs/dialog.hpp"

namespace aplt {
class thealth_pb;
}

#define MAX_CHARS_PAIN_MISC		40
#define MAX_CHARS_EX_NOTE		40
#define MAX_CHARS_SUMMARY_NOTE	400

enum {kcoach_mode_plan, kcoach_mode_coach, kcoach_mode_count};
#define is_valid_kcoach_mode(mode)	((mode) >= 0 && (mode) < kcoach_mode_count)
extern std::map<int, tcode3> kcoach_modes;

int kcoach_mode_from_str(const std::string& str);

void write_day_wkocoaches_pb(pb2::tday_wkocoaches& pb);
void write_curr_wkocoach_pb(pb2::tcurr_wkocoach& pb, bool wkocoach_last_write_time);
void sync_day_and_curr_pb(pb2::tday_wkocoaches& day_wkocoaches_pb, pb2::tcurr_wkocoach& curr_wkocoach_pb);
void new_draft_wkocoach_to_day_wkocoaches_pb(pb2::tday_wkocoaches& day_pb);
std::string get_metric_step_msgstr(const aplt::texercise_tpl& tpl, const pb2::texercise_set& set, int metric);

namespace gui2 {

class tbutton;
class ttoggle_button;
class ttoggle_panel;
class ttext_box;
class tgrid;
class treport;
class tstack;
class ttrack;
class tlabel;
class tscroll_text_box;
class tlistbox;
// class ttoast;

class tkcoach
{
public:
	enum tresult {KCOACH = 1, HEALTH};
	enum {PREP_LAYER, WORKOUT_LAYER, SUMMARY_LAYER};
	enum {phase_prep = aplt::ex_phase_prep, phase_workout = aplt::ex_phase_workout,
		phase_summary = aplt::ex_phase_summary, phase_count = aplt::ex_phase_count};
	enum {metric_weight, metric_reps, metric_duration, metric_count};

	tkcoach(int mode, std::map<aplt::taplt_key, aplt::tapplet>& applets, 
		aplt::thealth_pb& health_pb, pb2::tusers& users_pb, 
		pb2::tday_wkocoaches& day_wkocoaches_pb, pb2::tcurr_wkocoach& curr_wkocoach_pb);
	~tkcoach();

protected:
	void pre_show(twindow& window);
	void post_show2();

	/** Inherited from tdialog. */
	// void post_show() override;

/*
	void app_first_drawn() override;
*/
	void pre_exercise_panel(tgrid& grid);
/*
	void pre_prep(tgrid& grid);
	void pre_workout(tgrid& grid);
	void pre_summary(tgrid& grid);
*/
	void write_curr_wkocoach_pb2(bool wkocoach_last_write_time);
#define write_curr_wkocoach_pb3()		write_curr_wkocoach_pb2(true)

	void write_day_wkocoaches_pb2();
	void do_sync_edit_savers();

	bool did_navigation_pre_change(treport& report, ttoggle_button& from, ttoggle_button& to);
	void did_navigation_changed(treport& report, ttoggle_button& row);

	SDL_Size do_save_image(int mode, bool todo, int header_tail_truncate_days, surface* p_surf) const;
	void click_share();

	void click_file(tbutton& widget);
	void update_user_grid(bool is_student);
	void click_student_or_coach_desc(tbutton& widget, bool student);
	std::string get_set_metrics_str_by_set2(bool is_pending_set, int set_at, const pb2::texercise_set& set, utils::string_map symbols) const;

	// cgid(Chip Group ID)
	enum {cgid_sleep_quality = kcoach_cgid_sleep_quality, cgid_pain = kcoach_cgid_pain, cgid_body_parts = kcoach_cgid_body_parts, cgid_target_muscles = kcoach_cgid_target_muscles, cgid_max_prep_phase = cgid_target_muscles,
		cgid_ex_note = kcoach_cgid_ex_note, cgid_summary_note = kcoach_cgid_summary_note, cgid_status = kcoach_cgid_status, cgid_performance = kcoach_cgid_performance, cgid_homework = kcoach_cgid_homework, cgid_count};
	void cgfield_pre(int cgid, const std::string& val_widget_id, const std::string& cg_widget_id, tpanel& panel);
	void cgfield_reload_ex_note();
	bool cgfield_prep_cg_widget(tcgfield& field, tchip_group* chip_group) const;
	void cgfield_clear_undo_labels(tcgfield& field) const;
	void cgfield_did_wkocoach_changed();
	void cgfield_did_label_clicked(pb2::twkocoach& wkocoach, tchip_group& widget, const std::string& chip_label, int cgid);
	bool verify_new_chip_label(const std::string& label, const std::map<std::string, int>& chip_label_map, int cgid) const;
	void cgfield_did_chip_clicked(tchip_group& widget, const tchip_group::tchip& chip, int chip_at, int cgid);
	void cgfield_did_chip_sel_changed(tchip_group& widget, const tchip_group::tchip& chip, int chip_at, int cgid);
	bool cgfield_did_chip_will_erase(tchip_group& widget, const tchip_group::tchip& chip, int chip_at, int cgid);
	void cgfield_set_new_label(pb2::twkocoach& wkocoach, tcgfield& field, const std::string& new_label);
	void cgfield_click_cg_undo(tbutton& widget, int cgid);
	bool cgfield_verify_cg_value(const std::string& label, int cgid, const std::string& initial) const;
	void cgfield_click_cg_edit(tbutton& widget, int cgid);
	void cgfield_click_cg_paste(tbutton& widget, int cgid);
	void cgfield_click_cg_copy(tbutton& widget, int cgid);
	void cgfield_did_val_changed(const tcgfield& field);
	void cgfield_handle_fold(int cgid, bool fold, bool validate_toggle_panel = true);
	void cgfield_click_cg_fold(tbutton& widget, int cgid);
	void cgfield_did_toggle_panel_state_changed(ttoggle_panel& widget, tcgfield& field);
	bool is_snote_3cgid(int cgid) const
	{
		return cgid == cgid_status || cgid == cgid_performance || cgid == cgid_homework;
	}

	void saver_set_changed(int saver)
	{
		VALIDATE(saver >= 0 && saver < saver_count, null_str);
		savers_[saver].last_changed_ticks = SDL_GetTicks();
	}

	bool is_active_cg_toolbar_grid(int cgid) const
	{
		if (!is_coach_) {
			return false;
		}
		return cgid != cgid_body_parts && cgid != cgid_target_muscles && cgid != cgid_summary_note;
	}

	// std::string get_wkocoach_summary_note2(const pb2::twkocoach& wkocoach) const;
	// true: started.(not 2\3phase)
	// false: not start.
	bool check_wokout_started_for_23phase(const SDL_Point& click_point);
	void zero_next_finish_set_active_ticks();

	pb2::texercise_set* mutable_ex_set_from_curr_set_at(pb2::texercise& ex, bool& is_pending_set, bool& is_modify) const;
	void did_ex_or_set_count_changed(int phase);
/*
	// prep layer
	void did_ratio_switchable_changed(ttoggle_button& widget);
	void did_text_box_changed(tgrid& grid, ttext_box& widget);

	void did_sleep_quality_report_changed(treport& report, ttoggle_button& row);
	void did_pain_report_changed(treport& report, ttoggle_button& row);
	void did_target_muscle_chip_changed(tchip_group& widget, tchip_group::tchip& chip);
*/
	bool can_continue_if_save_set_active(const std::string& action, bool* pop_up = nullptr) const;
	void update_finish_set_ui(const pb2::texercise& ex) const;
	void update_save_set_ui(const pb2::texercise& ex) const;
	void did_metric_changed(const pb2::texercise& ex, bool is_pending_set);
	void click_s1_or_p1(int phase, int ex_at, tlabel& widget, int metric, bool s1);
	void click_erase_or_undo_set(tbutton& widget, int phase, int ex_at, int set_at);
	virtual void click_fold_set_list(tbutton& widget) {}
	void handle_fold_set_list();
/*
	void add_or_undo_ex_set(int phase, int ex_at, bool add);
	void update_start_workout_widget_label();
*/
	// workout layer
	void did_curr_phase_no_ex();
	bool handle_erase_ex(tbutton& widget);
	std::string generate_ex_name_for_report(const pb2::texercise& ex);
	void did_ex_report_changed(tchip_group& widget, const tchip_group::tchip& chip, int chip_at);
	void did_ex_report_item_clicked(tchip_group& widget, const tchip_group::tchip& chip, int chip_at);
	bool did_ex_report_item_can_erase(tchip_group& widget, const tchip_group::tchip& chip, int chip_at);

	void update_3widget_when_set_list_size_changed(const pb2::texercise& ex);
	void reload_set_list();
	bool did_set_list_pre_changed(tlistbox& list, ttoggle_panel& row);
	void did_set_list_changed(tlistbox& list, ttoggle_panel& row);
	void connect_s1_p1(ttoggle_panel& row, int phase, int ex_at, int metric);
	void reload_metric_list(tlistbox& list);
	void click_erase_ex(tbutton& widget);
	void click_move_left_or_right_ex(tbutton& widget, bool left);

	// void click_workout_finish_set(tbutton& widget);
	void click_insert_set(tbutton& widget);
/*
	// event layer
	void did_keepalive_pullrefresh_refresh(ttrack& widget, const SDL_Rect& rect, tgrid& layer);

	//
	// applet layer
	//
	
	void app_timer_handler(uint32_t now) override;
*/
	enum {MSG_ADD_OR_UNDO_EX_SET = tdialog::POST_MSG_MIN_APP, MSG_FOLD_SET_LIST};
	struct tmsg_data_add_or_undo_ex_set: public rtc::MessageData {
		tmsg_data_add_or_undo_ex_set(bool prep, int ex_at, bool add)
			: prep(prep)
			, ex_at(ex_at)
			, add(add)
		{
			VALIDATE(ex_at >= 0, null_str);
		}

		~tmsg_data_add_or_undo_ex_set() {}

		bool prep;
		int ex_at;
		bool add;
	};

	struct tmsg_data_fold_set_list: public rtc::MessageData {
		tmsg_data_fold_set_list()
		{}

		~tmsg_data_fold_set_list() {}
	};
	// void app_OnMessage(rtc::Message* msg) override;
	
private:
	virtual bool app_did_navigation_pre_change(treport& report, ttoggle_button& from, ttoggle_button& to) { return true; }
	virtual void app_did_navigation_changed(treport& report, ttoggle_button& row) {}
	virtual void app_did_student_or_coach_changed(bool is_student) {}

protected:
	const int mode_;
	const bool is_coach_;
	std::map<aplt::taplt_key, aplt::tapplet>& applets_;
	aplt::thealth_pb& health_pb_;
	pb2::tusers& users_pb_;
	pb2::tday_wkocoaches& day_wkocoaches_pb_;
	pb2::tcurr_wkocoach& curr_wkocoach_pb_;
	const int PLAN_LAYER;
	const int STATUS_LAYER;
	const int min_workout3_layer_;
	const std::string confirm_undo_msgstr_;
	const std::string confirm_delete_msgstr_;
	const std::string manager_chips_msgstr_;
	const std::string finish_editing_msgstr_;
	const std::string manual_save_set_msgstr_;
	const std::string auto_save_set_msgstr_;
	// conj: CONJunction
	// const std::string conj_status_msgstr_;
	// const std::string conj_performance_msgstr_;
	// const std::string conj_homework_msgstr_;
	const std::map<int, std::string> exs_titles_;
	const int max_sets_when_fold_;
	aplt::tread_kcoach_tpls_lock kcoach_tpls_lock_;

	std::map<int, tcgfield> cgfields_;

	int curr_layer_;
	int curr_ex_at_;
	int curr_set_at_;
	bool fold_set_list_;
	uint32_t last_write_curr_pb_ticks_;

	// tbutton* lesson_widget_;
	tbutton* student_desc_widget_;
	tbutton* caoch_desc_widget_;

	tstack* body_widget_;

	treport* navigation_report_;
/*
	// prep layer
	treport* sleep_quality_report_;
	treport* pain_report_;
	tchip_group* target_muscle_widget_;
	tchip_group* target_stretch_areas_widget_;
	tbutton* start_workout_widget_;
*/
	tlabel* started_workout_label_widget_;

	// workout layer
	tpanel* exercises_panel_;
	tchip_group* ex_report_;
	// tbutton* insert_ex_widget_;
	tlabel* exs_title_widget_;
	tgrid* ex_name_grid_;
	tbutton* left_ex_widget_;
	tbutton* right_ex_widget_;
	tbutton* ex_name_widget_;
	tgrid* no_ex_invisible_grid_;
	tlabel* finished_0_set_label_;
	tbutton* fold_set_list_widget_;

	tlistbox* set_list_;
	tlabel* progress_widget_;
	tlistbox* metric_list_;

	tbutton* insert_set_widget_;

	tbutton* workout_finish_set_;
	tbutton* workout_save_set_;
	tgrid* workout_sets_finished_grid_;
	tlabel* workout_sets_finished_label_;
/*
	tchip_group* workout_ex_note_chips_;
	tlabel* workout_ex_note_label_;
	tscroll_text_box* workout_ex_note_scroll_;

	// summary layer
	tchip_group* summary_summary_chips_;
	tscroll_text_box* summary_summary_scroll_;
	tbutton* finish_workout_widget_;
*/

	const int finish_set_cooldown_threshold_ms_;
	uint32_t next_finish_set_active_ticks_;

	struct tsaver_C
	{
		uint32_t last_changed_ticks;
	};

	enum {saver_metric_weight_kg, saver_metric_reps, saver_metric_duration_sec, 
		saver_chip, saver_ex_sort, saver_ex_note, saver_summary, saver_count};
	tsaver_C savers_[saver_count];

	struct tundo
	{
	public:
		tundo(tkcoach& kcoach)
			: kcoach(kcoach)
			, threshold_ms(3000)
			, widget(nullptr)
		{
			clear();
		}

		bool is_ing() const { return widget != nullptr; }

		void set(tbutton& _widget, const std::string& confirm_msgstr);

		void clear();

	public:
		tkcoach& kcoach;
		const int threshold_ms;

		tbutton* widget;
		uint32_t start_ticks;
		uint32_t expire_ticks;
		std::string original_label;
	};
	tundo undo_;


	struct tdisable_set_snote_val
	{
	public:
		tdisable_set_snote_val(tkcoach& kcoach)
			: kcoach_(kcoach)
		{
			VALIDATE(!kcoach.disable_set_snote_val_, null_str);
			kcoach.disable_set_snote_val_ = true;
		}

		~tdisable_set_snote_val()
		{
			VALIDATE(kcoach_.disable_set_snote_val_, null_str);
			kcoach_.disable_set_snote_val_ = false;
		}
		
	private:
		tkcoach& kcoach_;
	};
	bool disable_set_snote_val_;

	// Because 'tchip_group' calls 'did_report_item_changed' asynchronously (via 'rtc::Thread::Current()->Post'), 
	// 'tdisable_warning_save_set_lock exits as soon as it encounters this, so using it has no effect.

	// Keep the code as a reminder that this approach is not viable.
	// The current method is: if it is certain that no warning will pop up afterward, 
	// call 'widget.set_active(false)', see: tkcoach::can_continue_if_save_set_active.
	struct tdisable_warning_save_set_lock
	{
		tdisable_warning_save_set_lock(tkcoach& kcoach)
			: kcoach_(kcoach)
		{
			VALIDATE(!kcoach_.disable_warning_save_set_, null_str);
			kcoach_.disable_warning_save_set_ = true;
		}

		~tdisable_warning_save_set_lock()
		{
			VALIDATE(kcoach_.disable_warning_save_set_, null_str);
			kcoach_.disable_warning_save_set_ = false;
		}

	private:
		tkcoach& kcoach_;
	};

	bool disable_warning_save_set_;

private:
	twindow* window_priv_;
};

} // namespace gui2

#endif

