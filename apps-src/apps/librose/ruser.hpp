/* $Id: font.hpp 47608 2010-11-21 01:56:29Z shadowmaster $ */
/*
   Copyright (C) 2003 - 2010 by David White <dave@whitevine.net>


   This program is free software; you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation; either version 2 of the License, or
   (at your option) any later version.
   This program is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY.

   See the COPYING file for more details.
*/
#ifndef LIBROSE_RUSER_HPP
#define LIBROSE_RUSER_HPP

#include "rose_util.hpp"
#include "rose_exception.hpp"
#include "users.pb.h"
// #include <SDL_peripheral.h>
#include "rose_string_utils_dll.hpp"

class truser;

namespace aplt {

enum {/*user_draft,*/ user_archived, user_corrupted, user_status_count};

#define is_valid_pb_user_time(time) ((time) >= TIME_20230101UTC0_S)

int get_pb_user_status(const pb2::tuser& user);
#define is_valid_pb_user(user)	\
	(aplt::get_pb_user_status(user) != aplt::user_corrupted)

void set_user_pb_corrupted(pb2::tuser& pb_user);
void set_curr_user_pb_corrupted(pb2::tcurr_user& curr_pb);
bool is_curr_user_pb_valid(const pb2::tcurr_user& curr_pb);

std::string pb_user_cgfield_join_repeated(const pb2::tuser& user, int cgid);
std::string get_pb_user_training_goals_str(const pb2::tuser& pb_user, int max_chars);
const pb2::tuser* pb_user_from_uid(int64_t uid, int role);

}

std::string add_role_msgstr(int role);
std::string add_or_edit_role_profile_msgstr(bool add, int role);

enum {user_cgid_training_goals, user_cgid_count};

class truser
{
public:
	enum {role_wkostudent = 0x1, role_wkocoach = 0x2};
#define is_valid_user_role(role)	\
	((role) == truser::role_wkostudent || (role) == truser::role_wkocoach)

	enum {typeid_basic, typeid_wkostudent, typeid_wkocoach};

	enum {fid_typeself, fid_create_time, fid_last_write_time, fid_uid, fid_cwa_uid, fid_nickname, fid_real_name, fid_role_flags, 
		fid_gender, fid_age, fid_height_cm, fid_weight_kg, fid_phone
	};
	enum {
		// twkostudent_profile
		fid_training_goals = fid_typeself + 1, fid_training_background, fid_training_frequency,
		fid_limitations_discomforts, fid_coach_assessment, fid_bim, fid_body_fat_percentage,
		fid_fat_mass_kg, fid_skeletal_muscle_kg, fid_bmr_kcal, fid_visceral_fat, fid_whr, fid_body_age,
		fid_waist_cm, fid_hip_cm, fid_left_thigh_cm, fid_right_thigh_cm, fid_arm_cm, fid_chest_cm,
		fid_posture_observation, fid_purchased_sessions,

		// twkocoach_profile
		fid_years_of_experience, fid_specialties, fid_certifications, fid_public_bio,
	};

	static std::string get_field_str(int type, int fid);
	static int role_to_typeid(int role)
	{
		if (role == role_wkostudent) {
			return typeid_wkostudent;

		} else if (role == role_wkocoach) {
			return typeid_wkocoach;

		}
		VALIDATE(false, null_str);
		return nposm;
	}
	static std::string role_name_from_role(int role)
	{
		VALIDATE(is_valid_user_role(role), null_str);
		return truser::get_field_str(truser::role_to_typeid(role), truser::fid_typeself);
	}

	static std::string get_error_msg(const tcookie3f& cookie3f);
	static std::string fomrat_is_valid2_result(uint64_t res, const std::string& err_msg);

	truser()
	{
		clear();
	}

	void from_pb_user(const pb2::tuser& pb_user);

	bool valid() const 
	{ 
		if (!is_valid_pb_user_time(create_time) || !is_valid_pb_user_time(last_write_time)) {
			return false;
		}

		if (!is_valid_uid(uid) || nickname.empty() || role_flags == 0) {
			return false;
		}
		if (gender != SDL_GenderMale && gender != SDL_GenderFemale) {
			return false;
		}
		return true;
	}
	uint64_t is_valid2(std::string& err_msg) const;

	bool equal(const truser& that) const 
	{
		if (create_time != that.create_time || last_write_time != that.last_write_time) {
			return false;
		}
		if (uid != that.uid || cwa_uid != that.cwa_uid) {
			return false;
		}
		if (nickname != that.nickname || real_name != that.real_name) {
			return false;
		}
		if (role_flags != that.role_flags || gender != that.gender || age != that.age || height_cm != that.height_cm || weight_kg != that.weight_kg) {
			return false;
		}
		if (phone != that.phone) {
			return false;
		}
		if (!student.equal(that.student)) {
			return false;
		}
		return true;
	}

	void clear()
	{
		// basic
		create_time = nposm;
		last_write_time = nposm;
		uid = uid_nposm;
		cwa_uid = uid_nposm;
		nickname.clear();
		real_name.clear();
		role_flags = 0;
		gender = nposm;
		age = nposm;
		height_cm = nposm;
		weight_kg = nposm;
		phone.clear();

		student.clear();
	}

	std::string cgfield_join_repeated(int cgid) const;

public:
	// basic
	int64_t create_time;
	int64_t last_write_time;
	int64_t uid;
	int64_t cwa_uid;
	std::string nickname;
	std::string real_name;
	uint32_t role_flags;
	int32_t gender;
	int32_t age;
	int32_t height_cm;
	int32_t weight_kg;
	std::string phone;

	struct tstudent
	{
		bool equal(const tstudent& that) const 
		{
			if (training_goals.size() != that.training_goals.size() || training_goals != that.training_goals) {
				return false;
			}
			return true;
		}

		void clear()
		{
			training_goals.clear();
		}

		std::vector<std::string> training_goals;
	};
	tstudent student;
};

#endif
