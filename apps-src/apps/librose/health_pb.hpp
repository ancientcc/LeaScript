#ifndef LIBROSE_HEALTH_PB_HPP
#define LIBROSE_HEALTH_PB_HPP

#include "rose_filesystem_dll.hpp"
#include "thread.hpp"
#include "rose_sdl_utils.hpp"
#include "wml_exception.hpp"
#include "aplt2.hpp"

#include "wkocoaches.pb.h"


namespace aplt {

class twkorevise;

int ex_size_from_phase(const pb2::twkocoach& wkocoach, int phase);
const pb2::texercise& ex_from_ex_at(const pb2::twkocoach& wkocoach, int phase, int ex_at);
pb2::texercise* mutable_ex_from_ex_at(pb2::twkocoach& wkocoach, int phase, int ex_at);
std::string get_ex_set_metrics_str(float weight_kg, int reps, int duration_sec);
#define get_set_metrics_str_by_set(set)	\
	get_ex_set_metrics_str((set).weight_kg(), (set).reps(), (set).duration_sec())

// 2023-01-01 00:00:00(zone: UTC-0)
#define MIN_WKOCOACH_TIME_S		TIME_20230101UTC0_S

int find_at_by_session_id(const pb2::tday_wkocoaches& day_pb, int64_t session_id);

#define is_valid_wkocoach_time(time) ((time) >= MIN_WKOCOACH_TIME_S)

#define MIN_WKOCOACH_REVISION		1
#define is_valid_wkocoach_revision(revision) ((revision) >= MIN_WKOCOACH_REVISION)

#define is_valid_wkocoach_session_id(id)	((id) != nposm)

#define MIN_WKOCOACH_LESSON			1
#define MAX_WKOCOACH_LESSON			999
#define is_valid_wkocoach_lesson(lesson)	((lesson) >= MIN_WKOCOACH_LESSON && (lesson) <= MAX_WKOCOACH_LESSON)

void fill_ex_set_by_ex_tpl(pb2::texercise_set& set, const aplt::texercise_tpl& tpl);

enum {wkocoach_draft, wkocoach_plan_tpl, wkocoach_in_coach, 
	wkocoach_archived, wkocoach_corrupted, wkocoach_status_count};
extern std::map<int, tcode3> wkocoach_statuses;

bool is_valid_wkocoach_simple(const pb2::twkocoach& wkocoach);
int get_wkocoach_status(const pb2::twkocoach& wkocoach);
#define is_valid_wkocoach(wkocoach)	\
	(aplt::get_wkocoach_status(wkocoach) != aplt::wkocoach_corrupted)

#define wkocoach_status_can_to_health(status)	\
	((status) == aplt::wkocoach_archived)

#define wkocoach_status_can_plan_3workouts(status)	\
	((status) == aplt::wkocoach_draft || (status) == aplt::wkocoach_plan_tpl)

void set_wkocoach_to_status(pb2::twkocoach& wkocoach, int status);
void wkocoach_extract_to_tpl(pb2::twkocoach& wkocoach);
void set_curr_wkocoach_pb_corrupted(pb2::tcurr_wkocoach& curr_pb);
bool is_curr_wkocoach_pb_valid(const pb2::tcurr_wkocoach& curr_pb);
int calc_coaching_duration(const pb2::twkocoach& wkocoach);
std::string wkocoach_join_repeated(const pb2::twkocoach& wkocoach, int cgid);

bool is_pb_ex_set_equal(const pb2::texercise_set& a, const pb2::texercise_set& b);
std::string wkocoach_user_cgfield_join_repeated(const pb2::twkocoach& wkocoach, int cgid);

std::string get_wkocoach_course_title2(const pb2::twkocoach& wkocoach, bool* valid);
std::string get_wkocoach_lesson_str(int lesson);

// Time values generally default to nposm; this is an exception.
// 1) It is an array;
// 2) Protobuf's default value for int64_t is 0, so use 0 as the default value.
#define DFLT_EX_SET_RECORD_TIME		0


class thealth_pb
{
public:
	thealth_pb(pb2::tday_wkocoaches& day_wkocoaches_pb);
	~thealth_pb();

	std::string health_pb_filename(bool is_me, time_t t) const;

	inline bool load_health_pb_4_report_me(time_t t, pb2::tday_wkocoaches& result) const
	{
		return load_health_pb_4_report_internal(true, t, result);
	}

	inline bool load_health_pb_4_report(time_t t, pb2::tday_wkocoaches& result) const
	{
		return load_health_pb_4_report_internal(false, t, result);
	}

	void clear_day_wkocoaches(pb2::tday_wkocoaches& result) const
	{
		if (result.wkocoaches_size() > 0) {
			// result.mutable_wkocoaches()->DeleteSubrange(0, result.wkocoaches_size());
			result.clear_wkocoaches();
		}
	}

	// true: allow sync. 
	// false: user cancel this sync.
	bool sync_one_day_wkocoach_to_health_pb(pb2::twkocoach& mutable_wkocoach, bool is_extract_to_tpl) const;
	void sync_day_pb_to_health_pb() const;

	void copy_health_wkocoach_to_plans(const pb2::twkocoach& wkocoach) const;

	std::string join_summary_note(const pb2::twkocoach& wkocoach, bool check_use_single = true) const;
	std::string get_wkocoach_summary_note2(const pb2::twkocoach& wkocoach) const;

	std::string wkorevise_import(const twkorevise& revise) const;

	const std::string& copy_to_plans_msgstr() const { return copy_to_plans_msgstr_; }
	int health_overwrite_confirm_s() const { return health_overwrite_confirm_hour_ * 3600; }

private:
	bool load_health_pb_4_report_internal(bool force_me, time_t t, pb2::tday_wkocoaches& result) const;

private:
	pb2::tday_wkocoaches& day_wkocoaches_pb_;
	const std::string me_health_dir_;
	const std::string fans_dir_;
	std::string curr_health_dir_;
	const std::string slash_health_;
	const std::string conj_status_msgstr_;
	const std::string conj_performance_msgstr_;
	const std::string conj_homework_msgstr_;
	const std::string copy_to_plans_msgstr_;
	const int max_save_days_;
	const int health_overwrite_confirm_hour_;
};

}

#endif
