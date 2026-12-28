/* $Id: font.cpp 47191 2010-10-24 18:10:29Z mordante $ */
/* vim:set encoding=utf-8: */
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

#define GETTEXT_DOMAIN "rose-lib"

#include "ruser.hpp"
#include "gettext.hpp"
#include "base_instance.hpp"

namespace aplt {

bool is_valid_pb_user_simple(const pb2::tuser& user)
{
	if (!is_valid_pb_user_time(user.create_time())) {
		return false;
	}
	if (!is_valid_pb_user_time(user.last_write_time())) {
		return false;
	}
	// if (!is_valid_user_revision(user.revision())) {
	//	return false;
	// }
	if (!is_valid_uid(user.uid())) {
		return false;
	}
	return true;
}

int get_pb_user_status(const pb2::tuser& user)
{
	if (!is_valid_pb_user_simple(user)) {
		return user_corrupted;
	}

	const std::string nickname = user.nickname();
	if (nickname.empty()) {
		return user_corrupted;
	}
	uint32_t role_flags = user.role_flags();
	if (role_flags == 0) {
		return user_corrupted;
	}
	int gender = user.gender();
	if (gender != SDL_GenderMale && gender != SDL_GenderFemale) {
		return user_corrupted;
	}

	if (user.role_flags() & truser::role_wkostudent) {
		const pb2::twkostudent_profile& student = user.student();
		if (student.training_goals().size() == 0) {
			return user_corrupted;
		}
	}
	
    return user_archived;
}

void set_user_pb_corrupted(pb2::tuser& pb_user)
{
	truser user;
	instance->ruser_to_pb_user(user, pb_user, false);
}

void set_curr_user_pb_corrupted(pb2::tcurr_user& curr_pb)
{
	curr_pb.set_last_write_time(nposm);
	set_user_pb_corrupted(*curr_pb.mutable_user());
}

bool is_curr_user_pb_valid(const pb2::tcurr_user& curr_pb)
{
	if (!is_valid_pb_user_time(curr_pb.last_write_time())) {
		return false;
	}
	return is_valid_pb_user(curr_pb.user());
}

std::string pb_user_cgfield_join_repeated(const pb2::tuser& user, int cgid)
{
	const std::string dunhao_msgstr = utils::UCS2_to_UTF8(CN_PUNCT_DUNHAO);
	std::string result;

	int size = 0;
	if (cgid == user_cgid_training_goals) {
		const pb2::twkostudent_profile& student = user.student();
		size = student.training_goals().size();
		for (int at = 0; at < size; at ++) {
			if (at != 0) {
				result.append(dunhao_msgstr);
			}
			result.append(student.training_goals(at));
		}

	} else {
		VALIDATE(false, null_str);
	}
	return result;
}

std::string get_pb_user_training_goals_str(const pb2::tuser& pb_user, int _max_chars)
{
	std::string result;
	result.append(genders_msgstr.find(pb_user.gender())->second.name);

	result.append(" / ");
	// result += std::string(_("Goal")) + ": ";
	const int max_chars = _max_chars == nposm? 6: _max_chars;
	result.append(utils::truncate_to_max_chars2(pb_user_cgfield_join_repeated(pb_user, user_cgid_training_goals), max_chars, true));

	// pb_user.student().training_goals();
	return result;
}

const pb2::tuser* pb_user_from_uid(int64_t uid, int role)
{
	VALIDATE(is_valid_uid(uid), null_str);
	const pb2::tusers& users_pb = instance->users_pb();

	int user_size = users_pb.users_size();
	for (int user_at = 0; user_at < user_size; user_at ++) {
		const pb2::tuser& pb_user = users_pb.users(user_at);
		uint32_t rose_flags = pb_user.role_flags();
		if (role != nposm) {
			if ((rose_flags & role) == 0) {
				continue;
			}
		}
		if (pb_user.uid() == uid) {
			return &pb_user;
		}
	}

	return nullptr;
}

}

std::string add_role_msgstr(int role)
{
	utils::string_map symbols;

	symbols["role"] = truser::get_field_str(truser::role_to_typeid(role), truser::fid_typeself);
	return vgettext2("+ Add $role", symbols);
}

std::string add_or_edit_role_profile_msgstr(bool add, int role)
{
	utils::string_map symbols;

	symbols["do"] = add? _("person^Add"): _("Edit");
	symbols["role"] = truser::get_field_str(truser::role_to_typeid(role), truser::fid_typeself);

	return vgettext2("$do $role Profile", symbols);
}

std::string truser::get_field_str(int type, int fid)
{
	if (type == typeid_basic) {
		if (fid == fid_typeself) {
			return _("user^label:basic typeself");
		} else if (fid == fid_uid) {
			return _("user^label:basic uid");
		} else if (fid == fid_cwa_uid) {
			return _("user^label:basic cwa_uid");
		} else if (fid == fid_nickname) {
			return _("user^label:basic nickname");
		} else if (fid == fid_real_name) {
			return _("user^label:basic real_name");
		} else if (fid == fid_role_flags) {
			return _("user^label:basic role_flags");
		} else if (fid == fid_gender) {
			return _("user^label:basic gender");
		} else if (fid == fid_age) {
			return _("user^label:basic age");
		} else if (fid == fid_height_cm) {
			return _("user^label:basic height_cm");
		} else if (fid == fid_weight_kg) {
			return _("user^label:basic weight_kg");
		} else if (fid == fid_phone) {
			return _("user^label:basic phone");
		} else {
			VALIDATE(false, null_str);
		}

	} else if (type == typeid_wkostudent) {
		if (fid == fid_typeself) {
			return _("user^label:wkostudent typeself");
		} else if (fid == fid_training_goals) {
			return _("user^label:wkostudent training_goals");
		} else if (fid == fid_training_background) {
			return _("user^label:wkostudent training_background");
		} else if (fid == fid_training_frequency) {
			return _("user^label:wkostudent training_frequency");
		} else if (fid == fid_limitations_discomforts) {
			return _("user^label:wkostudent limitations_discomforts");
		} else if (fid == fid_coach_assessment) {
			return _("user^label:wkostudent coach_assessment");
		} else if (fid == fid_bim) {
			return _("user^label:wkostudent bim");
		} else if (fid == fid_body_fat_percentage) {
			return _("user^label:wkostudent body_fat_percentage");
		} else if (fid == fid_fat_mass_kg) {
			return _("user^label:wkostudent fat_mass_kg");

		} else if (fid == fid_skeletal_muscle_kg) {
			return _("user^label:wkostudent skeletal_muscle_kg");
		} else if (fid == fid_bmr_kcal) {
			return _("user^label:wkostudent bmr_kcal");
		} else if (fid == fid_visceral_fat) {
			return _("user^label:wkostudent visceral_fat");
		} else if (fid == fid_whr) {
			return _("user^label:wkostudent whr");
		} else if (fid == fid_body_age) {
			return _("user^label:wkostudent body_age");
		} else if (fid == fid_waist_cm) {
			return _("user^label:wkostudent waist_cm");
		} else if (fid == fid_hip_cm) {
			return _("user^label:wkostudent hip_cm");
		} else if (fid == fid_left_thigh_cm) {
			return _("user^label:wkostudent left_thigh_cm");
		} else if (fid == fid_right_thigh_cm) {
			return _("user^label:wkostudent right_thigh_cm");
		} else if (fid == fid_arm_cm) {
			return _("user^label:wkostudent arm_cm");
		} else if (fid == fid_chest_cm) {
			return _("user^label:wkostudent chest_cm");
		} else if (fid == fid_posture_observation) {
			return _("user^label:wkostudent posture_observation");
		} else if (fid == fid_purchased_sessions) {
			return _("user^label:wkostudent purchased_sessions");
		} else {
			VALIDATE(false, null_str);
		}

	} else if (type == typeid_wkocoach) {
		if (fid == fid_typeself) {
			return _("user^label:wkocoach typeself");
		} else if (fid == fid_years_of_experience) {
			return _("user^label:wkocoach years_of_experience");
		} else if (fid == fid_specialties) {
			return _("user^label:wkocoach specialties");
		} else if (fid == fid_certifications) {
			return _("user^label:wkocoach certifications");
		} else if (fid == fid_public_bio) {
			return _("user^label:wkocoach public_bio");
		} else {
			VALIDATE(false, null_str);
		}
	}

	VALIDATE(false, null_str);
	return null_str;
}

std::string truser::get_error_msg(const tcookie3f& cookie3f)
{
	utils::string_map symbols;
	symbols["field"] = get_field_str(cookie3f.type, cookie3f.field);
	// const std::string note = get_placeholder_msg(cookie3f.type, cookie3f.field);
	const std::string note;

	std::string err_msg;
	if (note.empty()) {
		err_msg = vgettext2("Invalid '$field'", symbols);

	} else {
		symbols["note"] = note;
		err_msg = vgettext2("Invalid '$field'. $note", symbols);
	}
	return err_msg;
}

std::string truser::fomrat_is_valid2_result(uint64_t res, const std::string& err_msg)
{
	VALIDATE(res != TCOOKIE3F_CHECK_OK, null_str);

	tcookie3f cookie3f(res);

	std::stringstream err;
	if (err_msg.empty()) {
		err << get_error_msg(cookie3f);
	} else {
		err << err_msg;
	}

	return err.str();
}

void truser::from_pb_user(const pb2::tuser& pb_user)
{
	clear();

	// basic
	create_time = pb_user.create_time();
	last_write_time = pb_user.last_write_time();
	uid = pb_user.uid();
	cwa_uid = pb_user.cwa_uid();
	nickname = pb_user.nickname();
	real_name = pb_user.real_name();
	role_flags = pb_user.role_flags();
	gender = pb_user.gender();
	age = pb_user.age();
	height_cm = pb_user.height_cm();
	weight_kg = pb_user.weight_kg();
	phone = pb_user.phone();

	const pb2::twkostudent_profile& pb_student = pb_user.student();
	int size = pb_student.training_goals_size();
	for (int at = 0; at < size; at ++) {
		student.training_goals.push_back(pb_student.training_goals(at));
	}
}

uint64_t truser::is_valid2(std::string& err_msg) const
{
	utils::string_map symbols;

	if (!is_valid_pb_user_time(create_time)) {
		return tcookie3f(0, typeid_basic, fid_create_time).u64;
	}
	if (!is_valid_pb_user_time(last_write_time)) {
		return tcookie3f(0, typeid_basic, fid_last_write_time).u64;
	}

	if (!is_valid_uid(uid)) {
		return tcookie3f(0, typeid_basic, fid_uid).u64;
	}
	if (nickname.empty()) {
		return tcookie3f(0, typeid_basic, fid_nickname).u64;
	}

	if (role_flags == 0) {
		return tcookie3f(0, typeid_basic, fid_role_flags).u64;
	}

	if (gender != SDL_GenderMale && gender != SDL_GenderFemale) {
		return tcookie3f(0, typeid_basic, fid_gender).u64;
	}

	if (role_flags & role_wkostudent) {
		if (student.training_goals.empty()) {
			symbols["role"] = role_name_from_role(role_wkostudent);
			symbols["field"] = get_field_str(typeid_wkostudent, fid_training_goals);
			err_msg = vgettext2("To $role, $field cannot be empty.", symbols);
			return tcookie3f(0, typeid_wkostudent, fid_training_goals).u64;
		}
	}
	return TCOOKIE3F_CHECK_OK;
}

std::string truser::cgfield_join_repeated(int cgid) const
{
	const std::string dunhao_msgstr = utils::UCS2_to_UTF8(CN_PUNCT_DUNHAO);
	std::string result;

	int size = 0;
	if (cgid == user_cgid_training_goals) {
		size = student.training_goals.size();
		for (int at = 0; at < size; at ++) {
			if (at != 0) {
				result.append(dunhao_msgstr);
			}
			result.append(student.training_goals[at]);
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