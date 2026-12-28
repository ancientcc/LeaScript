/* $Id: mkwin_display.cpp 47082 2010-10-18 00:44:43Z shadowmaster $ */
/*
   Copyright (C) 2008 - 2010 by Tomasz Sniatowski <kailoran@gmail.com>
   Part of the Battle for Wesnoth Project http://www.wesnoth.org/

   This program is free software; you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation; either version 2 of the License, or
   (at your option) any later version.
   This program is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY.

   See the COPYING file for more details.
*/
#define GETTEXT_DOMAIN "rose-lib"

#include "health_pb.hpp"
#include "rose_config.hpp"
#include "protobuf.hpp"
#include "gettext.hpp"
#include <chrono>
#include <random>
#include "base_instance.hpp"
#include "gui/dialogs/message.hpp"
#include <inttypes.h>

#include "ruser.hpp"
#include "wkoscript.hpp"

using namespace std::placeholders;
/*
std::string filename_for_upload_user(const aplt::twkorevise& revise, int at)
{
	char filename[512];
	SDL_snprintf(filename, sizeof(filename), "%s/evt0%" PRId64 "_%" PRId64 "_user%i.pb", 
		get_saves_health_tmp_dir().c_str(), revise.evt_ts, revise.uid, at);
	return filename;
}
*/
namespace aplt {

enum {phase_prep = ex_phase_prep, phase_workout = ex_phase_workout, 
		phase_summary = ex_phase_summary, phase_count = ex_phase_count};

int ex_size_from_phase(const pb2::twkocoach& wkocoach, int phase)
{
	if (phase == phase_prep) {
		return wkocoach.prep_exs_size();

	} else if (phase == phase_workout) {
		return wkocoach.workout_exs_size();

	}

	VALIDATE(phase == phase_summary, null_str);
	return wkocoach.summary_exs_size();
}

const pb2::texercise& ex_from_ex_at(const pb2::twkocoach& wkocoach, int phase, int ex_at)
{
	if (phase == phase_prep) {
		VALIDATE(ex_at >= 0 && ex_at < wkocoach.prep_exs_size(), null_str);
		return wkocoach.prep_exs(ex_at);

	} else if (phase == phase_workout) {
		VALIDATE(ex_at >= 0 && ex_at < wkocoach.workout_exs_size(), null_str);
		return wkocoach.workout_exs(ex_at);

	}

	VALIDATE(phase == phase_summary, null_str);
	VALIDATE(ex_at >= 0 && ex_at < wkocoach.summary_exs_size(), null_str);
	return wkocoach.summary_exs(ex_at);
}

pb2::texercise* mutable_ex_from_ex_at(pb2::twkocoach& wkocoach, int phase, int ex_at)
{
	pb2::texercise* ex = nullptr;
	if (phase == phase_prep) {
		VALIDATE(ex_at >= 0 && ex_at < wkocoach.prep_exs_size(), null_str);
		ex = wkocoach.mutable_prep_exs(ex_at);

	} else if (phase == phase_workout) {
		VALIDATE(ex_at >= 0 && ex_at < wkocoach.workout_exs_size(), null_str);
		ex = wkocoach.mutable_workout_exs(ex_at);

	} else {
		VALIDATE(phase == phase_summary, null_str);
		VALIDATE(ex_at >= 0 && ex_at < wkocoach.summary_exs_size(), null_str);
		ex = wkocoach.mutable_summary_exs(ex_at);
	}
	return ex;
}

std::string get_ex_set_metrics_str(float weight_kg, int reps, int duration_sec)
{
	utils::string_map symbols;

	std::string result;
	if (!is_float_nposm(weight_kg)) {
		result.append(str_cast(weight_kg) + "kg");
	}
	if (reps != nposm) {
		symbols["count"] = str_cast(reps);
		result.append(" x " + vgettext2("$count reps", symbols));
	}
	if (duration_sec != nposm) {
		if (!result.empty()) {
			result.append(" ");
		}
		// symbols["count"] = str_cast(duration_sec);
		// result.append(vgettext2("$count seconds", symbols));
		result.append(utils::format_elapse_hms(duration_sec));
	}
	return result;
}

int find_at_by_session_id(const pb2::tday_wkocoaches& day_pb, int64_t session_id)
{
	int count = day_pb.wkocoaches_size();
	for (int at = 0; at < count; at ++) {
		const pb2::twkocoach& day_wkocoach = day_pb.wkocoaches(at);
		if (day_wkocoach.session_id() == session_id) {
			return at;
		}
	}
	return nposm;
}

void fill_ex_set_by_ex_tpl(pb2::texercise_set& set, const aplt::texercise_tpl& tpl)
{
	set.set_weight_kg(tpl.weight_kg);
	// set.set_weight_step(tpl.weight_step);
	set.set_reps(tpl.reps);
	set.set_duration_sec(tpl.duration_sec);
	// set.set_duration_step(tpl.duration_step);
}

std::map<int, tcode3> wkocoach_statuses;

void set_wkocoach_to_status(pb2::twkocoach& wkocoach, int status)
{
	VALIDATE(status == wkocoach_draft || status == wkocoach_corrupted, null_str);

	if (status == wkocoach_draft) {
		wkocoach.set_last_write_time(time(nullptr));
		wkocoach.set_revision(MIN_WKOCOACH_REVISION);
		wkocoach.set_session_id(utils::unique_int64_id());

	} else if (status == wkocoach_corrupted) {
		wkocoach.set_last_write_time(nposm);
		wkocoach.set_revision(nposm);
		wkocoach.set_session_id(nposm);

	} else {
		VALIDATE(false, null_str);
	}

	wkocoach.set_synced_health_time(nposm);
	wkocoach.set_synced_server_time(nposm);
	wkocoach.set_student_uid(nposm);
	wkocoach.set_coach_uid(nposm);
	wkocoach.set_start_time(nposm);
	wkocoach.set_end_time(nposm);

	wkocoach.clear_course_id();
	wkocoach.clear_aplt();
	wkocoach.clear_course_title();
	wkocoach.set_lesson(nposm);

	wkocoach.clear_sleep_quality();
    wkocoach.clear_pain();
	// wkocoach.clear_prep_note();

	// prep
	wkocoach.clear_body_parts();
    wkocoach.clear_target_muscles();
	wkocoach.clear_prep_exs();

	// workout
	wkocoach.clear_workout_exs();

	// summary
	wkocoach.clear_summary_exs();
	wkocoach.clear_summary_note();
	wkocoach.set_use_single_summary(false);
	wkocoach.clear_summary_status();
	wkocoach.clear_summary_performance();
	wkocoach.clear_summary_homework();

    wkocoach.photo_urls(); 
}

void extract_ex_to_template(pb2::texercise& ex)
{
    // 1. Overwrite planned_sets with actual performance if at least one set was done.
	//    If actual_sets is empty (skipped), keep planned_sets per business rules.
	//    Choice here: only overwrite when actual data exists, avoiding clearing unperformed exercises.
    if (ex.actual_sets_size() > 0) {
        ex.mutable_planned_sets()->CopyFrom(ex.actual_sets());

        // Plan sets do not retain historical completion times: record_time
        for (int at = 0; at < ex.planned_sets_size(); ++ at) {
            ex.mutable_planned_sets(at)->set_record_time(DFLT_EX_SET_RECORD_TIME);
        }
    }

    // 2. Clear runtime/current-session actual data, turning it into a pure template.
    ex.clear_actual_sets();
    ex.clear_tmp_set();

    // 3. The current exercise notes belong to this session's feedback
	// and are usually cleared in the template.
    ex.clear_ex_note();
    // ex.clear_ex_note_tags();
}

void wkocoach_extract_to_tpl(pb2::twkocoach& wkocoach)
{
	int status = get_wkocoach_status(wkocoach);
	VALIDATE(status == wkocoach_in_coach || status == wkocoach_archived, null_str);

	wkocoach.set_last_write_time(time(nullptr));
	wkocoach.set_synced_health_time(nposm);
	wkocoach.set_synced_server_time(nposm);
	wkocoach.set_revision(MIN_WKOCOACH_REVISION);

	wkocoach.set_session_id(utils::unique_int64_id());
	// student_id, coach_uid
	wkocoach.set_start_time(nposm);
	wkocoach.set_end_time(nposm);

	// course_id, aplt, course_title
	wkocoach.set_lesson(nposm);
	wkocoach.clear_sleep_quality();
	wkocoach.clear_pain();
	// wkocoach.clear_prep_note();

	// wkocoach.clear_target_stretch_areas();
	// wkocoach.clear_target_muscles();

	for (int phase = 0; phase < ex_phase_count; phase ++) {
		int ex_size = ex_size_from_phase(wkocoach, phase);
		for (int ex_at = 0; ex_at < ex_size; ex_at ++) {
			pb2::texercise* ex = mutable_ex_from_ex_at(wkocoach, phase, ex_at);
			extract_ex_to_template(*ex);
			// ex->clear_actual_sets();
			// ex->clear_ex_note();
		}
	}

	wkocoach.clear_summary_note();
	wkocoach.clear_summary_status();
	wkocoach.clear_summary_performance();
	wkocoach.clear_summary_homework();

	wkocoach.clear_photo_urls();
}

bool is_valid_wkocoach_simple(const pb2::twkocoach& wkocoach)
{
	if (!is_valid_wkocoach_time(wkocoach.last_write_time())) {
		return false;
	}
	if (!is_valid_wkocoach_revision(wkocoach.revision())) {
		return false;
	}
	if (!is_valid_wkocoach_session_id(wkocoach.session_id())) {
		return false;
	}
	int lesson = wkocoach.lesson();
	if (lesson != nposm && !is_valid_wkocoach_lesson(lesson)) {
		return false;
	}
	return true;
}

void set_curr_wkocoach_pb_corrupted(pb2::tcurr_wkocoach& curr_pb)
{
	curr_pb.set_last_write_time(nposm);
	set_wkocoach_to_status(*curr_pb.mutable_wkocoach(), wkocoach_corrupted);
}

bool is_curr_wkocoach_pb_valid(const pb2::tcurr_wkocoach& curr_pb)
{
	if (!is_valid_wkocoach_time(curr_pb.last_write_time())) {
		return false;
	}
	return is_valid_wkocoach(curr_pb.wkocoach());
}

int get_wkocoach_status(const pb2::twkocoach& wkocoach)
{
	if (!is_valid_wkocoach_simple(wkocoach)) {
		return wkocoach_corrupted;
	}

	bool has_plan = false;
	bool has_actual = false;
	for (int phase = 0; phase < phase_count; phase ++) {
		int ex_size = ex_size_from_phase(wkocoach, phase);
		for (int ex_at = 0; ex_at < ex_size; ex_at ++) {
			const pb2::texercise& ex = ex_from_ex_at(wkocoach, phase, ex_at);
			int plan_size = ex.planned_sets_size();
			int actual_size = ex.actual_sets_size();
			if (actual_size > plan_size) {
				return wkocoach_corrupted;
			}
			for (int set_at = 0; set_at < plan_size; set_at ++) {
				const pb2::texercise_set& set = ex.planned_sets(set_at);
				if (set.record_time() != DFLT_EX_SET_RECORD_TIME) {
					return wkocoach_corrupted;
				}
			}
			if (!has_plan) {
				has_plan = plan_size != 0;
			}
			if (!has_actual) {
				has_actual = actual_size != 0;
			}
		}
	}
    bool has_start = (wkocoach.start_time() != nposm);
    bool has_end = (wkocoach.end_time() != nposm);

	if (!has_plan && !has_actual && !has_start && !has_end) {
        return wkocoach_draft;
    }
	
    if (has_plan && !has_actual && !has_start && !has_end) {
        return wkocoach_plan_tpl;
    }

    if (has_plan && (has_actual || has_start) && !has_end) {
        return wkocoach_in_coach;
    }

    if (has_plan && has_actual && has_start && has_end) {
        return wkocoach_archived;
    }

    return wkocoach_corrupted;
}

int calc_coaching_duration(const pb2::twkocoach& wkocoach)
{
	int64_t first_record_time = INT64_MAX;
	int64_t last_record_time = 0;

	for (int phase = 0; phase < phase_count; phase ++) {
		int ex_size = ex_size_from_phase(wkocoach, phase);

		for (int ex_at = 0; ex_at < ex_size; ex_at ++) {
			const pb2::texercise& ex = ex_from_ex_at(wkocoach, phase, ex_at);
			int set_size = ex.actual_sets_size(); 

			for (int set_at = 0; set_at < set_size; set_at ++) {
				const pb2::texercise_set& set = ex.actual_sets(set_at);
				if (set.record_time() < first_record_time) {
					first_record_time = set.record_time();
				}
				if (set.record_time() > last_record_time) {
					last_record_time = set.record_time();
				}
			}
		}
	}

	int coaching_time = 0;
	if (first_record_time != INT64_MAX && last_record_time > 0) {
		coaching_time = last_record_time - first_record_time;

	} else {
		// If no sets are recorded, or only one set is recorded, return 0 directly.
	}
	return coaching_time;
}

std::string wkocoach_join_repeated(const pb2::twkocoach& wkocoach, int cgid)
{
	const std::string dunhao_msgstr = utils::UCS2_to_UTF8(CN_PUNCT_DUNHAO);
	std::string result;

	int size = 0;
	if (cgid == kcoach_cgid_body_parts) {
		size = wkocoach.body_parts_size();
		for (int at = 0; at < size; at ++) {
			if (at != 0) {
				result.append(dunhao_msgstr);
			}
			result.append(wkocoach.body_parts(at));
		}

	} else if (cgid == kcoach_cgid_target_muscles) {
		size = wkocoach.target_muscles_size();
		for (int at = 0; at < size; at ++) {
			if (at != 0) {
				result.append(dunhao_msgstr);
			}
			result.append(wkocoach.target_muscles(at));
		}

	} else {
		VALIDATE(false, null_str);
	}
	return result;
}

bool is_pb_ex_set_equal(const pb2::texercise_set& a, const pb2::texercise_set& b)
{
	if (!KDL_Equal(a.weight_kg(), b.weight_kg())) {
		return false;
	}
	if (a.reps() != b.reps()) {
		return false;
	}
	if (a.duration_sec() != b.duration_sec()) {
		return false;
	}
	if (a.record_time() != b.record_time()) {
		return false;
	}
	return true;
}

std::string wkocoach_user_cgfield_join_repeated(const pb2::twkocoach& wkocoach, int cgid)
{
	const std::string dunhao_msgstr = utils::UCS2_to_UTF8(CN_PUNCT_DUNHAO);
	std::string result;

	int size = 0;
	if (cgid == user_cgid_training_goals) {
		size = wkocoach.training_goals().size();
		for (int at = 0; at < size; at ++) {
			if (at != 0) {
				result.append(dunhao_msgstr);
			}
			result.append(wkocoach.training_goals(at));
		}

	} /* else if (cgid == cgid_target_muscles) {
		size = wkocoach.target_muscles_size();
		for (int at = 0; at < size; at ++) {
			if (at != 0) {
				result.append(dunhao_msgstr);
			}
			result.append(wkocoach.target_muscles(at));
		}

	} */ else {
		VALIDATE(false, null_str);
	}
	return result;
}

// maybe return null_str.
std::string get_wkocoach_course_title2(const pb2::twkocoach& wkocoach, bool* valid)
{
	if (valid != nullptr) {
		*valid = false;
	}
	std::string result;
	if (is_bundleid(wkocoach.aplt()) && !wkocoach.course_id().empty()) {
		if (valid != nullptr) {
			*valid = true;
		}
		result = wkocoach.course_title();

	} else {
		result = _("No Course Linked");
	}
	return result;
}

std::string get_wkocoach_lesson_str(int lesson)
{
	if (lesson == nposm) {
		return _("Unset lesson");
	}

	VALIDATE(is_valid_wkocoach_lesson(lesson), null_str);

	utils::string_map symbols;
	symbols["lesson"] = str_cast(lesson);
	return vgettext2("wko^Lesson $lesson", symbols);
}

thealth_pb::thealth_pb(pb2::tday_wkocoaches& day_wkocoaches_pb)
	: day_wkocoaches_pb_(day_wkocoaches_pb)
	, me_health_dir_(game_config::preferences_dir + "/saves/health")
	, fans_dir_(game_config::preferences_dir + "/saves/fans")
	, curr_health_dir_(me_health_dir_)
	, slash_health_("/health")
	, conj_status_msgstr_(_("summary note conj, status"))
	, conj_performance_msgstr_(_("summary note conj, performance"))
	, conj_homework_msgstr_(_("summary note conj, homework"))
	, copy_to_plans_msgstr_(_("wko^Copy to Plan Library"))
	, max_save_days_(30)
	, health_overwrite_confirm_hour_(24)
{
	VALIDATE(wkocoach_statuses.empty(), null_str);
	wkocoach_statuses.insert(std::make_pair(wkocoach_draft, 
		tcode3(wkocoach_draft, "draft", _("wko^wkocoach_draft"))));
	wkocoach_statuses.insert(std::make_pair(wkocoach_plan_tpl, 
		tcode3(wkocoach_plan_tpl, "plan_tpl", _("wko^wkocoach_plan_tpl"))));
	wkocoach_statuses.insert(std::make_pair(wkocoach_in_coach, 
		tcode3(wkocoach_in_coach, "in_coach", _("wko^wkocoach_in_coach"))));
	wkocoach_statuses.insert(std::make_pair(wkocoach_archived, 
		tcode3(wkocoach_archived, "archived", _("wko^wkocoach_archived"))));
	wkocoach_statuses.insert(std::make_pair(wkocoach_corrupted, 
		tcode3(wkocoach_corrupted, "corrupted", _("wko^wkocoach_corrupted"))));
	VALIDATE((int)wkocoach_statuses.size() == wkocoach_status_count, null_str);
}

thealth_pb::~thealth_pb()
{
}

std::string thealth_pb::health_pb_filename(bool is_me, time_t t) const
{
	std::string result = is_me? me_health_dir_: curr_health_dir_;
	result.append("/" + aplt::health_pb_filename_from_ts(t));

	return result;
}

bool thealth_pb::sync_one_day_wkocoach_to_health_pb(pb2::twkocoach& mutable_wkocoach, bool is_extract_to_tpl) const
{
	const pb2::twkocoach& day_wkocoach = mutable_wkocoach;
	int64_t synced_health_time = day_wkocoach.synced_health_time();
	int64_t last_write_time = day_wkocoach.last_write_time();
	if (synced_health_time >= last_write_time) {
		return true;
	}

	if (synced_health_time != nposm && 
		last_write_time - day_wkocoach.end_time() >= health_overwrite_confirm_s()) {
		utils::string_map symbols;

		symbols["student"] = day_wkocoach.student_nickname();
		std::string course_str = get_wkocoach_course_title2(day_wkocoach, nullptr);
		course_str += " . " + get_wkocoach_lesson_str(day_wkocoach.lesson());
		symbols["course"] = course_str;
		symbols["end_time"] = utils::format_time_ymdhms(day_wkocoach.end_time());
		symbols["last_write_time"] = utils::format_time_ymdhms(day_wkocoach.last_write_time());
		symbols["hours"] = str_cast(health_overwrite_confirm_hour_);
		symbols["copy_to_plans"] = copy_to_plans_msgstr_;

		std::string title = vgettext2("Archived plan modified after $hours hours", symbols);

		std::string msg;
		std::string yes_caption;
		std::string no_caption;
		if (!is_extract_to_tpl) {
			msg = vgettext2("health overwrite too long warning(enter health), $student, $course, $end_time, $last_write_time, $hours, $copy_to_plans", symbols);
			yes_caption = _("Overwrite health archive");
			no_caption = _("Keep Archive");

		} else {
			msg = vgettext2("health overwrite too long warning(extract to tpl), $student, $course, $end_time, $last_write_time, $hours, $copy_to_plans", symbols);
			yes_caption = _("Overwrite & Extract");
			no_caption = _("Keep Archive & Cancel");
		}
		
		if (gui2::show_message2(title, msg, gui2::tmessage::yes_no_buttons, null_str, null_str,
			yes_caption, no_caption) != gui2::twindow::OK) {
			return false;
		}
	}

	int status = aplt::get_wkocoach_status(day_wkocoach);
	VALIDATE(wkocoach_status_can_to_health(status), null_str);
	int64_t start_time = day_wkocoach.start_time();

	const int64_t start_of_today = utils::calculate_0h0m0s_ts(start_time);
	std::string filename = health_pb_filename(true, start_time);

	pb2::tday_wkocoaches hlth_pb;

	bool use_backup = true;
	protobuf::load_sha1pb(filename, &hlth_pb, use_backup);

	bool match_found = false;
	bool hlth_pb_dirty = false;
	int wkocoach_count = hlth_pb.wkocoaches_size();
	pb2::twkocoach* hit_hlth_wkocoach = nullptr;
	for (int at = 0; at < wkocoach_count; at ++) {
		pb2::twkocoach* hlth_wkocoach = hlth_pb.mutable_wkocoaches(at);
		int64_t hlth_t = hlth_wkocoach->last_write_time();

		if (hlth_wkocoach->session_id() == day_wkocoach.session_id()) {
			match_found = true;
			int64_t day_t = day_wkocoach.last_write_time();
			if (day_t > hlth_t) {
				hlth_wkocoach->CopyFrom(day_wkocoach);
				hit_hlth_wkocoach = hlth_wkocoach;
				hlth_pb_dirty = true;

			} else if (day_t < hlth_t) {
			}

			// Match found; no need to load the latest one.
			break;
		}
	}

	// If day's session_id is not found in day (e.g., a newly created empty draft or orphaned data)
	if (!match_found) {
		pb2::twkocoach* new_day_wkocoach = hlth_pb.add_wkocoaches();
		new_day_wkocoach->CopyFrom(day_wkocoach);
		hit_hlth_wkocoach = new_day_wkocoach;
		hlth_pb_dirty = true;
	}

	if (hlth_pb_dirty) {
		int64_t synced_health_time = mutable_wkocoach.last_write_time();

		mutable_wkocoach.set_synced_health_time(synced_health_time);
		hit_hlth_wkocoach->set_synced_health_time(synced_health_time);

		VALIDATE(hit_hlth_wkocoach->synced_health_time() == hit_hlth_wkocoach->last_write_time(), null_str);

		bool backup_type = true;
		int64_t t = time(nullptr);
		hlth_pb.set_last_write_time(t);
		hlth_pb.set_start_of_today(start_of_today);
		protobuf::write_sha1pb(filename, &hlth_pb, backup_type);
	}
	return true;
}

void thealth_pb::sync_day_pb_to_health_pb() const
{
	pb2::tday_wkocoaches& day_pb = day_wkocoaches_pb_;
	int wkocoach_count = day_pb.wkocoaches_size();
	int day_pb_dirty = false;
	for (int at = 0; at < wkocoach_count; at ++) {
		pb2::twkocoach* day_wkocoach = day_pb.mutable_wkocoaches(at);

		int status = get_wkocoach_status(*day_wkocoach);
		if (!wkocoach_status_can_to_health(status)) {
			continue;
		}

		int64_t original = day_wkocoach->synced_health_time();
		sync_one_day_wkocoach_to_health_pb(*day_wkocoach, false);
		if (original != day_wkocoach->synced_health_time()) {
			day_pb_dirty = true;
		}
	}
	if (day_pb_dirty) {
		instance->write_day_wkocoaches_pb();
	}
}

void thealth_pb::copy_health_wkocoach_to_plans(const pb2::twkocoach& hlth_wkocoach) const
{
	VALIDATE(hlth_wkocoach.synced_health_time() == hlth_wkocoach.last_write_time(), null_str);
	pb2::tday_wkocoaches& day_pb = day_wkocoaches_pb_;
	int wkocoach_count = day_pb.wkocoaches_size();

	bool day_pb_dirty = false;

	bool match_found = false;

	std::string msg;
	for (int at = 0; at < wkocoach_count; at ++) {
		pb2::twkocoach* day_wkocoach = day_pb.mutable_wkocoaches(at);
		int64_t day_t = day_wkocoach->last_write_time();
		
		// Validate; if invalid, skip this dirty data.
		// if (!is_valid_wkocoach_time(day_t)) continue;
		VALIDATE(is_valid_wkocoach_time(day_t), null_str);

		if (day_wkocoach->session_id() == hlth_wkocoach.session_id()) {
			match_found = true;
			int64_t hlth_t = hlth_wkocoach.last_write_time();
			if (hlth_t != day_t) {
				if (hlth_t > day_t) {
					msg = _("wko^copy health's wkocoach to_plans, health is newer");

				} else {
					VALIDATE(hlth_t < day_t, null_str);
					msg = _("wko^copy health's wkocoach to_plans, plans is newer");
				}
				if (gui2::show_message2(null_str, msg, gui2::tmessage::yes_no_buttons) != gui2::twindow::OK) {
					return;
				}

				day_wkocoach->CopyFrom(hlth_wkocoach);
				day_pb_dirty = true;

			} else {
				msg = _("wko^copy health's wkocoach to_plans, time is equal");
			}

			// Match found; no need to load the latest one.
			break;
		}
	}

	// If curr's session_id is not found in day (e.g., a newly created empty draft or orphaned data)
	if (!match_found) {
		pb2::twkocoach* new_day_wkocoach = day_pb.add_wkocoaches();
		new_day_wkocoach->CopyFrom(hlth_wkocoach);
		day_pb_dirty = true;

		msg = _("wko^copy health's wkocoach to_plans, same session_id not exist");
	}

	// save to disk
	if (day_pb_dirty) {
		instance->write_day_wkocoaches_pb();
	}

	if (!msg.empty()) {
		gui2::show_message(null_str, msg);
	}
}

bool thealth_pb::load_health_pb_4_report_internal(bool force_me, time_t t, pb2::tday_wkocoaches& result) const
{
	VALIDATE_IN_MAIN_THREAD();

	clear_day_wkocoaches(result);
	VALIDATE(result.wkocoaches_size() == 0, null_str);

	int64_t start_of_today = utils::calculate_0h0m0s_ts(t);
	const std::string filename = health_pb_filename(force_me, t);

	pb2::tday_wkocoaches tmp;

	bool use_backup = true;
	protobuf::load_sha1pb(filename, &tmp, use_backup);

	std::map<int64_t, int> start_at_map;
	int size = 0;
	if (tmp.start_of_today() == start_of_today) {
		size = tmp.wkocoaches_size();
	} else {
		return false;
	}

	bool dirty = false;

	for (int at = 0; at < size; at ++) {
		const pb2::twkocoach& wkocoach = tmp.wkocoaches(at);
		int status = get_wkocoach_status(wkocoach);
		if (!wkocoach_status_can_to_health(status)) {
			continue;
		}
		int64_t start_time = wkocoach.start_time();
		int64_t end_time = wkocoach.end_time();
		VALIDATE(start_time != nposm && end_time != nposm, null_str);

		if (start_at_map.count(start_time) != 0) {
			continue;
		}
		start_at_map.insert(std::make_pair(start_time, at));

		// tmp.mutable_wkocoaches(at)->set_synced_health_time(wkocoach.last_write_time());
		// dirty = true;
	}
	for (std::map<int64_t, int>::const_iterator it = start_at_map.begin(); it != start_at_map.end(); ++ it) {
		int tmp_at = it->second;
		pb2::twkocoach* new_wkocoach = result.add_wkocoaches();
		new_wkocoach->CopyFrom(tmp.wkocoaches(tmp_at));
	}
	if (result.wkocoaches_size() > 0) {
		result.set_start_of_today(start_of_today);
	}
/*
	if (dirty) {
		bool backup_type = true;
		protobuf::write_sha1pb(filename, &tmp, backup_type);
	}
*/
	return true;
}

inline bool is_stop2_punct(uint16_t sym)
{
	return sym == CN_PUNCT_COMMA || sym == CN_PUNCT_DUNHAO || sym == CN_PUNCT_SEMICOLON ||
		sym == CN_PUNCT_STOP || sym == CN_PUNCT_EXCLAMATION_MARK || sym == CN_PUNCT_QUESTION_MARK ||
		sym == CN_PUNCT_DASH || sym == CN_PUNCT_ELLIPSIS;
}

std::string thealth_pb::join_summary_note(const pb2::twkocoach& wkocoach, bool check_use_single) const
{
	if (check_use_single) {
		VALIDATE(!wkocoach.use_single_summary(), null_str);
	}

	std::string cn_stop = utils::UCS2_to_UTF8(CN_PUNCT_STOP);

	struct tfield_C
	{
		int fid;
		const std::string* conj_str;
		const std::string* pb_str;
	};
	enum {fid_status, fid_performance, fid_homework, fid_count};
	tfield_C fields[] = {
		{fid_status, &conj_status_msgstr_, &wkocoach.summary_status()},
		{fid_performance, &conj_performance_msgstr_, &wkocoach.summary_performance()},
		{fid_homework, &conj_homework_msgstr_, &wkocoach.summary_homework()},
	};

	std::string result;
	const std::string* last_not_empty_pb_str = nullptr;
	for (int at = 0; at < fid_count; at ++) {
		const tfield_C& field = fields[at];
		if (field.pb_str->empty()) {
			continue;
		}
		if (last_not_empty_pb_str != nullptr) {
			const std::string& pb_str = *last_not_empty_pb_str;
			int last_pos = nposm;
			utils::utf8str_len(pb_str, &last_pos);
			if (last_pos == nposm) {
				// pb_str is not valid utf-8 str.
				return null_str;
			}
			bool valid = false;
			uint16_t wch = utils::UTF8_to_UCS2(pb_str.substr(last_pos), &valid);
			if (!is_stop2_punct(wch)) {
				result.append(cn_stop);
			} else {
				int ii = 0;
			}
		}
		result += *field.conj_str;
		result += *field.pb_str;

		last_not_empty_pb_str = field.pb_str;
	}

	return result;
}

std::string thealth_pb::get_wkocoach_summary_note2(const pb2::twkocoach& wkocoach) const
{
	if (wkocoach.use_single_summary()) {
		return wkocoach.summary_note();
	}
	return join_summary_note(wkocoach);
}

std::string thealth_pb::wkorevise_import(const twkorevise& revise) const
{
	VALIDATE_IN_MAIN_THREAD();

	bool force_me = true;
	VALIDATE(force_me, null_str);
	std::string err_msg;

	if (revise.op_type == twkorevise::optype_upload_user) {
		pb2::tusers net_users_pb;

		std::string tmp_dir = get_saves_health_tmp_dir();
		// char filename[512];
		std::vector<std::string> v_str = utils::split(revise.msg);
		int desire_user_count = v_str.size();
		std::map<int64_t, int> net_uid_to_ats;
		std::string err_msg;
		for (int at = 0; at < desire_user_count; at ++) {
			// SDL_snprintf(filename, sizeof(filename), "%s/evt%" PRId64 "_%" PRId64 "_user%i.pb", 
			//	tmp_dir.c_str(), revise.evt_ts, revise.uid, at);
			std::string filename = revise.filename_for_upload_user(at);
			std::string data = read_file(filename);
			if (data.empty()) {
				err_msg = i18n::freq_msgstr_3str(i18n::msgid_load_file_fail, _("Personal profile"), filename, _("File not found."));
				continue;
			}
			int net_user_count = net_users_pb.users_size();
			pb2::tuser* new_user = net_users_pb.add_users();
			new_user->ParseFromArray(data.c_str(), data.size());
			if (!is_valid_pb_user(*new_user)) {
				net_users_pb.mutable_users()->DeleteSubrange(net_user_count, 1);
				err_msg = i18n::freq_msgstr_3str(i18n::msgid_load_file_fail, _("Personal profile"), filename, null_str);
				continue;
			}
			net_uid_to_ats.insert(std::make_pair(new_user->uid(), net_user_count));
			SDL_DeleteFiles(filename.c_str());
		}
		VALIDATE((int)net_uid_to_ats.size() == net_users_pb.users_size(), null_str);
		if (net_uid_to_ats.empty()) {
			VALIDATE(!err_msg.empty(), null_str);
			return err_msg;
		}

		pb2::tusers& users_pb = instance->users_pb();
		int user_count = users_pb.users_size();
		for (int at = 0; at < user_count; at ++) {
			const pb2::tuser& user = users_pb.users(at);
			int64_t uid = user.uid();
			if (net_uid_to_ats.count(uid) == 0) {
				continue;
			}
			std::map<int64_t, int>::iterator it = net_uid_to_ats.find(uid);
			users_pb.mutable_users(at)->CopyFrom(net_users_pb.users(it->second));
			net_uid_to_ats.erase(it);
		}
		for (std::map<int64_t, int>::const_iterator it = net_uid_to_ats.begin(); it != net_uid_to_ats.end(); ++ it) {
			int net_user_at = it->second;
			pb2::tuser* new_user = users_pb.add_users();
			new_user->CopyFrom(net_users_pb.users(net_user_at));
		}
		instance->write_users_pb(nposm);

		return null_str;
	}

	return null_str;
}

}