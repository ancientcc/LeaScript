#ifndef GUI_DIALOGS_KCOACHP_HPP
#define GUI_DIALOGS_KCOACHP_HPP

#include "gui/dialogs/dialog.hpp"
#include "kcoach.hpp"
#include "health_pb.hpp"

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

class tkcoachp: public tdialog, public tkcoach
{
public:
	enum {EX_ROW_UNFINISHED_LAYER, EX_ROW_FINISHED_LAYER};
	enum {TOP_PLAN_LAYER, TOP_WORKOUT_LAYER};
	tkcoachp(std::map<aplt::taplt_key, aplt::tapplet>& applets, 
		aplt::thealth_pb& health_pb, pb2::tusers& users_pb, 
		pb2::tday_wkocoaches& day_wkocoaches_pb, pb2::tcurr_wkocoach& curr_wkocoach_pb);
	~tkcoachp();

private:
	/** Inherited from tdialog. */
	void pre_show() override;

	/** Inherited from tdialog. */
	void post_show() override;

	/** Inherited from tdialog, implemented by REGISTER_DIALOG. */
	virtual const std::string& window_id() const;

	void app_first_drawn() override;

	void pre_top_plan(tgrid& grid);
	void pre_top_workout(tgrid& grid);

	void pre_prep(tgrid& grid);
	void pre_workout(tgrid& grid);
	void pre_summary(tgrid& grid);
	// void pre_exercise_panel(tgrid& grid);
	// void do_sync_edit_savers();
	bool app_did_navigation_pre_change(treport& report, ttoggle_button& from, ttoggle_button& to) override;
	void app_did_navigation_changed(treport& report, ttoggle_button& row) override;
	void app_did_student_or_coach_changed(bool is_student) override;
	// SDL_Size do_save_image(bool todo, int header_tail_truncate_days, surface* p_surf) const;
	// void click_share(tbutton& widget);
	// void click_insert_ex(tbutton& widget);
	// void click_erase_ex(tbutton& widget);
	// void click_move_left_or_right_ex(tbutton& widget, bool left);
	pb2::texercise* mutable_ex_from_ex_at(int phase, int ex_at);
	void switch_curr_wkocoach_if_necessary(const pb2::twkocoach& day_wkocoach);

	// plan layer
	void did_wkocoach_list_changed(tlistbox& list, ttoggle_panel& row);
	std::string plan_get_wkocoach_user(const pb2::twkocoach& wkocoach) const;
	std::string plan_get_wkocoach_desc(const pb2::twkocoach& wkocoach) const;
	void which_visible_by_status(const pb2::twkocoach& wkocoach, int status, tbutton& goto_plan, tbutton& goto_coach, tbutton& to_tpl);
	void reload_wkocoach_list(tlistbox& list);
	void click_insert_wkocoach(tbutton& widget);
	void click_goto_plan(tbutton& widdget, int key_at);
	void click_goto_coach(tbutton& widdget, int key_at);
	void click_extract_to_tpl(tbutton& widdget, int key_at);
	void click_erase_wkocoach(tbutton& widget, int key_at);

	// prep layer
	void did_ratio_switchable_changed(ttoggle_button& widget);
	void did_text_box_changed(tgrid& grid, ttext_box& widget);

	// void click_s1_or_p1(int phase, int ex_at, tlabel& widget, int metric, bool s1);

	// workout layer
	// void did_set_list_changed(tlistbox& list, ttoggle_panel& row);
	// void connect_s1_p1(ttoggle_panel& row, int phase, int ex_at, int metric) override;
	// void reload_metric_list(tlistbox& list);
	void click_workout_finish_set(tbutton& widget);
	// void click_insert_set(tbutton& widget);

	// event layer
	void did_keepalive_pullrefresh_refresh(ttrack& widget, const SDL_Rect& rect, tgrid& layer);

	//
	// applet layer
	//
	void app_timer_handler(uint32_t now) override;
/*
	enum {MSG_ADD_OR_UNDO_EX_SET = POST_MSG_MIN_APP};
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
*/
	void app_OnMessage(rtc::Message* msg) override;

private:
	// const std::string confirm_undo_msgstr_;
	// const std::map<int, std::string> sleep_qualitys_;
	// const std::map<int, std::string> pains_;

	int curr_top_layer_;
	// int curr_ex_at_;
	// int curr_set_at_;
	// uint32_t last_write_curr_pb_ticks_;

	// tlabel* lesson_widget_;
	// tstack* body_widget_;
	// treport* navigation_report_;
	tstack* top_stack_;

	// plan layer
	tbutton* insert_plan_widget_;
	tlistbox* wkocoach_list_;

	// prep layer
	treport* sleep_quality_report_;
	treport* pain_report_;
	tbutton* toggle_target_muscle_widget_;
	tbutton* start_workout_widget_;

	// workout layer

	struct twkocoach_key
	{
		twkocoach_key(int64_t last_write_time, int64_t session_id, int wkocoach_at)
			: last_write_time(last_write_time)
			, session_id(session_id)
			, wkocoach_at(wkocoach_at)
		{
			VALIDATE(is_valid_wkocoach_time(last_write_time), null_str);
			VALIDATE(is_valid_wkocoach_session_id(session_id), null_str);
		}

		bool operator<(const twkocoach_key& that) const noexcept
		{
			if (last_write_time != that.last_write_time) {
				// if last_write_time isn't, more last_write_time is before.
				return last_write_time > that.last_write_time;
			}
			return session_id > that.session_id;
		}

		const int64_t last_write_time;
		const int64_t session_id;
		const int wkocoach_at;
	};
	std::vector<twkocoach_key> wkocoach_keys_;
};

} // namespace gui2

#endif

