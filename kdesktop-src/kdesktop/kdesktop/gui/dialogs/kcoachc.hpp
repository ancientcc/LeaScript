#ifndef GUI_DIALOGS_KCOACHC_HPP
#define GUI_DIALOGS_KCOACHC_HPP

#include "gui/dialogs/dialog.hpp"
#include "kcoach.hpp"

class tbase_driver_core;

namespace aplt {

class twkocourse_enroll;
class twkocourse;

}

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

class tkcoachc: public tdialog, public tkcoach
{
public:
	enum {TOP_STATUS_LAYER, TOP_WORKOUT_LAYER};
	enum {EX_ROW_UNFINISHED_LAYER, EX_ROW_FINISHED_LAYER};
	tkcoachc(std::map<aplt::taplt_key, aplt::tapplet>& applets, tbase_driver_core& base_driver,
		aplt::thealth_pb& health_pb, pb2::tusers& users_pb,
		pb2::tday_wkocoaches& day_wkocoaches_pb, pb2::tcurr_wkocoach& curr_wkocoach_pb,
		const std::map<std::string, aplt::twkocourse_enroll>& wkocourse_enrolls,
		const std::map<std::string, aplt::twkocourse>& wkocourses);
	~tkcoachc();

private:
	/** Inherited from tdialog. */
	void pre_show() override;

	/** Inherited from tdialog. */
	void post_show() override;

	/** Inherited from tdialog, implemented by REGISTER_DIALOG. */
	virtual const std::string& window_id() const;

	void app_first_drawn() override;

	void pre_top_status(tgrid& grid);
	void pre_top_workout(tgrid& grid);

	void pre_exercise_panel_bh(tgrid& grid);
	void pre_prep_cgfield_grid(tgrid& grid);
	void pre_prep(tgrid& grid);
	void pre_workout(tgrid& grid);
	void pre_summary_note(tgrid& grid);
	void pre_summary(tgrid& grid);
	void prepare_tmp_sets(pb2::twkocoach& wkocoach);
	bool app_did_navigation_pre_change(treport& report, ttoggle_button& from, ttoggle_button& to) override;
	void app_did_navigation_changed(treport& report, ttoggle_button& row) override;

	void update_course_label();
	void update_lesson_label();
	void click_course(tbutton& widget);
	bool did_verify_lesson(const std::string& label, const std::string& initial) const;
	void click_lesson(tbutton& widgget);
	pb2::texercise* mutable_ex_from_ex_at(int phase, int ex_at);
	void click_start_workout(tbutton& widget);
	void click_finish_workout(tbutton& widget);
	void click_goto_health(tbutton& widget);

	// prep layer
	// void click_s1_or_p1(int phase, int ex_at, tlabel& widget, int metric, bool s1);
	void add_or_undo_ex_set(int phase, int ex_at, bool add);
	void update_start_workout_widget_label();
	void update_finished_workout_widget_label();

	// workout layer
	// void connect_s1_p1(ttoggle_panel& row, int phase, int ex_at, int metric) override;
	void click_workout_finish_set(tbutton& widget);
	void click_workout_save_set(tbutton& widget);
	void click_fold_set_list(tbutton& widget) override;

	// summary layer
	void pre_snote_split(tgrid& grid);
	void pre_snote_single(tgrid& grid);
	void update_use_single_summary_label(const pb2::twkocoach& wkocoach);
	void did_use_single_summary_changed(const pb2::twkocoach& wkocoach);
	void click_use_single_summary(tbutton& widget);
	void did_snote_val_changed(tlabel& widget);

	// event layer
	void did_keepalive_pullrefresh_refresh(ttrack& widget, const SDL_Rect& rect, tgrid& layer);

	//
	// applet layer
	//
	
	void app_timer_handler(uint32_t now) override;
	void app_OnMessage(rtc::Message* msg) override;

private:
	tbase_driver_core& base_driver_;
	const std::map<std::string, aplt::twkocourse_enroll>& wkocourse_enrolls_;
	const std::map<std::string, aplt::twkocourse>& wkocourses_;
	bool ex_note_is_scroll_;
	// uint32_t last_write_curr_pb_ticks_;
	int curr_top_layer_;

	enum {SNOTE_SPLIT_LAYER, SNOTE_SINGLE_LAYER};
	int curr_snote_layer_;

	// tlabel* lesson_widget_;
	tstack* top_stack_;

	tbutton* course_widget_;
	tbutton* lesson_widget_;

	// tgrid* prep_cgfield_grid_;
	// prep layer
	tbutton* start_workout_widget_;
	// tlabel* started_workout_label_widget_;

	tlabel* workout_ex_note_label_;
	tscroll_text_box* workout_ex_note_scroll_;

	// summary layer
	tbutton* use_single_summary_widget_;
	tstack* snote_stack_;
	tbutton* snote_split_copy_widget_;
	tbutton* snote_single_copy_widget_;

	tbutton* finish_workout_widget_;
	tgrid* finished_workout_grid_;
	tlabel* finished_workout_label_widget_;
};

} // namespace gui2

#endif

