#define GETTEXT_DOMAIN "rose-lib"

#include "gui/dialogs/helper_usermgr.hpp"

#include "gui/widgets/label.hpp"
#include "gui/widgets/button.hpp"
#include "gui/widgets/image.hpp"
#include "gui/widgets/toggle_button.hpp"
#include "gui/widgets/listbox.hpp"
#include "gui/widgets/report.hpp"
#include "gui/widgets/stack.hpp"
#include "gui/widgets/toast.hpp"
#include "gui/widgets/window.hpp"
#include "gui/dialogs/message.hpp"
#include "gui/dialogs/messagefs.hpp"
#include "gui/dialogs/menu.hpp"
#include "gui/dialogs/edit_box.hpp"
#include "gettext.hpp"
#include "aplt.hpp"
#include "wkoscript.hpp"
#include "font.hpp"
#include "base_instance.hpp"
#include "aplt_net.hpp"

using namespace std::placeholders;


namespace gui2 {

thelper_usermgr::thelper_usermgr(bool landscape, std::map<aplt::taplt_key, aplt::tapplet>& applets, 
	rtc::MessageHandler& phandler, pb2::tusers& users_pb, net::tcwuser& cwuser)
	: landscape_(landscape)
	, applets_(applets)
	, phandler_(phandler)
	, users_pb_(users_pb)
	, cwuser_(cwuser)
	, warning_row_change_(landscape_)
	, required_msgstr_(_("edit^Required"))
	, optional_msgstr_(_("edit^Optional"))
	// , curr_top_layer_(nposm)
	// , top_stack_(nullptr)
	// , list_back_widget_(nullptr)
	, insert_person_widget_(nullptr)
	, role_report_(nullptr)
	, person_list_(nullptr)
	, selecged_grid_(nullptr)
	, selected_label_(nullptr)
	, upload_user_widget_(nullptr)
	, save_widget_(nullptr)
	// , gender_report_(nullptr)
	, curr_role_(nposm)
	, cgfields_{
		{cgid_training_goals, {cgid_training_goals, 
		truser::get_field_str(truser::typeid_wkostudent, truser::fid_training_goals), nposm}},
	}
	, last_write_curr_pb_ticks_(0)
	, disable_warning_row_change_(false)
	, window_priv_(nullptr)
{
	memset(savers_, 0, sizeof(savers_));
}

void thelper_usermgr::pre_show(twindow& window)
{
	// window_->set_label("misc/bg_ffffff.png");
	window_priv_ = &window;

	tbutton* button = find_widget<tbutton>(&window, "save", false, true);
	connect_signal_mouse_left_click(
			*button
		, std::bind(
		&thelper_usermgr::click_save
		, this));
	save_widget_ = button;

/*
	tstack* stack = find_widget<tstack>(&window, "top_stack", false, true);

	pre_top_list(*stack->layer(TOP_LIST_LAYER));
	pre_top_detail(*stack->layer(TOP_DETAIL_LAYER));
	top_stack_ = stack;

	// refresh_toolbar_ui();

	top_stack_->set_radio_layer(TOP_LIST_LAYER);
	curr_top_layer_ = TOP_LIST_LAYER;
*/
}

void thelper_usermgr::post_show2()
{
	do_sync_edit_savers();
}

void thelper_usermgr::pre_list(tgrid& grid)
{
/*
	tbutton* button = find_widget<tbutton>(&grid, "cancel", false, true);
	button->set_icon("misc/back.png");
	button->set_label(_("home^apps_layer"));

	tlabel* label = find_widget<tlabel>(&grid, "title", false, true);
	label->set_label(aplt::all_fake_applets.find(aplt::builtinid_usermgr)->second.name);
*/
	tbutton* button = find_widget<tbutton>(&grid, "insert_person", false, true);
	connect_signal_mouse_left_click(
			*button
		, std::bind(
		&thelper_usermgr::click_insert_user
		, this, std::ref(*button)));
	button->set_border("bg_12_0d3e2b");
	insert_person_widget_ = button;

	tlistbox* list = find_widget<tlistbox>(&grid, "person_list", false, true);
	if (!landscape_) {
		list->enable_select(false);
	}
	list->set_did_row_pre_change(std::bind(&thelper_usermgr::did_person_list_row_pre_change, this, _1, _2));
	list->set_did_row_changed(std::bind(&thelper_usermgr::did_person_list_row_changed, this, _1, _2));
	person_list_ = list;

	selecged_grid_ = find_widget<tgrid>(&grid, "selected_grid", false, true);
	selected_label_ = find_widget<tlabel>(&grid, "selected_label", false, true);

	button = find_widget<tbutton>(&grid, "upload_user", false, true);
	connect_signal_mouse_left_click(
			*button
		, std::bind(
		&thelper_usermgr::click_upload_user
		, this, std::ref(*button)));
	button->set_border("bg_12_3498db");
	button->set_label(_("Send to kDesktop"));
	if (game_config::app_code == aplt::app_kdesktop) {
		button->set_visible(twidget::INVISIBLE);
	}
	upload_user_widget_= button;

	button = find_widget<tbutton>(&grid, "erase_user", false, true);
	connect_signal_mouse_left_click(
			*button
		, std::bind(
		&thelper_usermgr::click_erase_user
		, this, std::ref(*button)));

	treport* report = find_widget<treport>(&grid, "role_report", false, true);
	report->insert_item(null_str, truser::role_name_from_role(truser::role_wkostudent)).set_cookie(truser::role_wkostudent);
	report->insert_item(null_str, truser::role_name_from_role(truser::role_wkocoach)).set_cookie(truser::role_wkocoach);
	report->set_did_item_pre_change(std::bind(&thelper_usermgr::did_role_report_pre_change, this, _1, _2, _3));
	report->set_did_item_changed(std::bind(&thelper_usermgr::did_role_report_changed, this, _1, _2));
	report->select_item(0);
	role_report_ = report;


}

void thelper_usermgr::pre_detail(tgrid& grid)
{
/*
	tbutton* button = find_widget<tbutton>(&grid, "back", false, true);
	connect_signal_mouse_left_click(
			*button
		, std::bind(
		&thelper_usermgr::click_detail_back
		, this, std::ref(*button)));
	button->set_icon("misc/back.png");
	button->set_label(aplt::all_fake_applets.find(aplt::builtinid_usermgr)->second.name);

	tlabel* label = find_widget<tlabel>(&grid, "title", false, true);
	detail_title_widget_ = label;
*/

	tpanel* panel = find_widget<tpanel>(&grid, "basic_panel", false, true);
	app_pre_basic_fields(panel->grid());
}

void thelper_usermgr::write_users_pb2(int user_at)
{
	instance->write_users_pb(user_at);
	last_write_curr_pb_ticks_ = SDL_GetTicks();
}

void thelper_usermgr::do_sync_edit_savers()
{
	bool dirty = false;

	for (int at = 0; at < saver_count; at ++) {
		const tsaver_C& saver = savers_[at];
		if (saver.last_changed_ticks > last_write_curr_pb_ticks_) {
			dirty = true;
		}
	}

	if (dirty) {
		// SDL_Log("%u {dbg_saver}is dirty, write curr pb2", SDL_GetTicks());
		write_users_pb2(nposm);
	}
}

void thelper_usermgr::did_fid_text_changed(ttext_box& widget, const tfield3& field3)
{
	std::string label = widget.label();
	label = utils::strip(label);

	truser& user = tmp_user_;
	if (field3.type == truser::typeid_basic) {
		if (field3.fid == truser::fid_nickname) {
			user.nickname = label;

		} else if (field3.fid == truser::fid_cwa_uid) {
			if (!label.empty()) {
				user.cwa_uid = utils::to_int64(label);
			} else {
				user.cwa_uid = uid_nposm;
			}

		} else if (field3.fid == truser::fid_age) {
			if (!label.empty()) {
				user.age = utils::to_int(label);
			} else {
				user.age = nposm;
			}

		} else if (field3.fid == truser::fid_height_cm) {
			if (!label.empty()) {
				user.height_cm = utils::to_int(label);
			} else {
				user.height_cm = nposm;
			}

		} else if (field3.fid == truser::fid_weight_kg) {
			if (!label.empty()) {
				user.weight_kg = utils::to_int(label);
			} else {
				user.weight_kg = nposm;
			}
		}
	}

	refresh_toolbar_ui();
}

void thelper_usermgr::set_did_text_changed(ttext_box& widget, const tfield3& field3)
{
	widget.set_placeholder(field3.required? required_msgstr_: optional_msgstr_);
	widget.set_maximum_chars(field3.max_chars != nposm? field3.max_chars: 32);
	widget.set_did_text_changed(std::bind(&thelper_usermgr::did_fid_text_changed, this, _1, field3));
}

std::string thelper_usermgr::get_person_time_desc(const truser& user, int role) const
{
	VALIDATE((user.role_flags & role) != 0, null_str);
	std::string result;
	result = utils::format_time_date(user.last_write_time);
	if (false) {
		result += " /ct: " + utils::format_time_date(user.create_time);
	}
	return result;
}

std::string thelper_usermgr::get_person_desc(const truser& user, int role) const
{
	VALIDATE((user.role_flags & role) != 0, null_str);
	std::string result;
	result = genders_msgstr.find(user.gender)->second.name;
	if (user.cwa_uid != nposm) {
		result += " / " + truser::get_field_str(truser::typeid_basic, truser::fid_cwa_uid) + ": " + str_cast(user.cwa_uid);
	}
	if (user.age != nposm) {
		result += " / " + truser::get_field_str(truser::typeid_basic, truser::fid_age) + ": " + str_cast(user.age);
	}
	if (user.height_cm != nposm) {
		result += " / " + truser::get_field_str(truser::typeid_basic, truser::fid_height_cm) + ": " + str_cast(user.height_cm);
	}
	if (user.weight_kg != nposm) {
		result += " / " + truser::get_field_str(truser::typeid_basic, truser::fid_weight_kg) + ": " + str_cast(user.weight_kg);
	}
	if (role == truser::role_wkostudent) {
		result.append(" / ");
		result.append(truser::get_field_str(truser::typeid_wkostudent, truser::fid_training_goals));
		result.append(": ");
		result.append(user.cgfield_join_repeated(cgid_training_goals));
	}
	return result;
}

void thelper_usermgr::reload_person_list()
{
	VALIDATE(person_list_ != nullptr, null_str);
	VALIDATE(is_valid_user_role(curr_role_), null_str);

	tlistbox& list = *person_list_;
	list.clear();
	person_keys_.clear();

	const pb2::tusers& users_pb = users_pb_;
	const int size = users_pb.users_size();

	// std::set<std::string> cfgfiles;
	// const std::string wkoscript_dir = candidate_wkoscript_dir();
	// aplt::list_wkoscript_files_by_type(wkoscript_dir, aplt::type_wkoscript_cfgfiles, cfgfiles);

	std::map<std::string, std::string> data;
	for (int at = 0; at < size; at ++) {
		// const pb2::tlog& log = logs_pb.logs(size - 1 - at);
		const pb2::tuser& pb_user = users_pb.users(at);
		uint32_t role_flags = pb_user.role_flags();
		if (!(role_flags & curr_role_)) {
			continue;
		}
		truser user;
		user.from_pb_user(pb_user);

		const std::string nickname = pb_user.nickname();

		data["title"] = nickname;
		data["time_desc"] = get_person_time_desc(user, curr_role_);
		data["desc"] = get_person_desc(user, curr_role_);

		ttoggle_panel& row = list.insert_row(data);
		row.set_cookie(at);
		row.set_border("bg_12_e8f5e9_line");

		person_keys_.push_back(tperson_key(at));

		row.connect_signal<gui2::event::LONGPRESS>(
			std::bind(
				&thelper_usermgr::longpress_widget, this,
				_4, _5, std::ref(row)), gui2::event::tdispatcher::back_child);

		row.connect_signal<gui2::event::LONGPRESS>(
			std::bind(
				&thelper_usermgr::longpress_widget, this,
				_4, _5, std::ref(row)), gui2::event::tdispatcher::back_post_child);

		find_widget<tpanel>(&row, "bg_panel", false, true)->set_border("bg_12_ffffff"); // bg_12_f2f2f7

		ttoggle_button* toggle = find_widget<ttoggle_button>(&row, "check", false, true);
		toggle->set_did_state_pre_change(std::bind(&thelper_usermgr::did_person_check_pre_changed, this, _1, row.at()));
		toggle->set_did_state_changed(std::bind(&thelper_usermgr::did_person_check_changed, this, _1, row.at()));
	}

	VALIDATE(person_keys_.size() == list.rows(), null_str);
	did_check_changed();
}

bool thelper_usermgr::did_role_report_pre_change(treport& report, ttoggle_button& from, ttoggle_button& to)
{
	if (!can_continue_if_user_dirty(_("Swtich role"))) {
		return false;
	}
	return true;
}

void thelper_usermgr::did_role_report_changed(treport& report, ttoggle_button& row)
{
	curr_role_ = uint64_2_int(row.cookie());

	// std::string label = truser::role_name_from_role(curr_role_);
	update_insert_person_label();

	reload_person_list();

	tdisable_warning_row_change_lock lock(*this);

	app_did_role_report_changed(report);
}

std::string get_first_wkotrain_goal()
{
	std::string id = aplt::wkotrain_goals_vec[0];
	const aplt::twkotrain_goal& goals = aplt::wkotrain_goals.find(id)->second;
	return goals.vec[0];
}

void collect_wkotrain_goals(std::vector<std::string>* presult_vec, std::set<std::string>* presult_set)
{
	if (presult_vec != nullptr) {
		presult_vec->clear();
	}
	if (presult_set != nullptr) {
		presult_set->clear();
	}
	for (std::vector<std::string>::const_iterator it = aplt::wkotrain_goals_vec.begin(); it != aplt::wkotrain_goals_vec.end(); ++ it) {
		const std::string& id = *it;
		const aplt::twkotrain_goal& goals = aplt::wkotrain_goals.find(id)->second;
		if (presult_vec != nullptr) {
			std::vector<std::string>& result_vec = *presult_vec;
			for (std::vector<std::string>::const_iterator it2 = goals.vec.begin(); it2 != goals.vec.end(); ++ it2) {
				result_vec.push_back(*it2);
			}
		}
		if (presult_set != nullptr) {
			std::set<std::string>& result_set = *presult_set;
			for (std::set<std::string>::const_iterator it2 = goals.set.begin(); it2 != goals.set.end(); ++ it2) {
				result_set.insert(*it2);
			}
		}
	}
}

void thelper_usermgr::click_insert_user(tbutton& widget)
{
	if (!can_continue_if_user_dirty(_("Add"))) {
		return;
	}

	VALIDATE(is_valid_user_role(curr_role_), null_str);
	user_.clear();

	int64_t t = time(nullptr);
	user_.create_time = t;
	user_.last_write_time = t;

	user_.uid = utils::unique_int64_id();
	user_.gender = SDL_GenderMale;

	if (landscape_) {
		user_.role_flags |= curr_role_;
		user_.nickname = utils::unique_untitle_name(std::set<std::string>(), null_str, 1);

		if (curr_role_ == truser::role_wkostudent) {
			user_.student.training_goals.push_back(get_first_wkotrain_goal());
		}
		std::string err_msg;
		VALIDATE(user_.is_valid2(err_msg), null_str);
	}

	tmp_user_ = user_;

	app_did_user_inserted(user_);

	// detail_key_.set_insert();
	// enter_top_detail_layer(true);
}

void thelper_usermgr::click_upload_user(tbutton& widget)
{
	if (user_dirty()) {
		gui2::show_message(null_str, _("You have unsaved changes. Cannot send the profile."));
		return;
	}

	utils::string_map symbols;
	if (!cwuser_.valid()) {
		std::string msg = i18n::freq_msgstr_1str(i18n::msgid_not_logged_in, _("Upload personal profile"));
		gui2::show_message(null_str, msg);
		return;
	}

	truser& user = tmp_user_;

	std::vector<gui2::tmenu::titem> items;
	int initial_sel = nposm;
	
	const pb2::tusers& users_pb = users_pb_;
	const int user_count = users_pb.users_size();

	struct treceiver {
		treceiver(const pb2::tuser& pb_user)
			: pb_user(pb_user)
		{}

		const pb2::tuser& pb_user;
	};
	std::vector<treceiver> receivers;

	std::map<std::string, std::string> data;
	for (int at = 0; at < user_count; at ++) {
		const pb2::tuser& pb_user = users_pb.users(at);
		uint32_t role_flags = pb_user.role_flags();
		if ((role_flags & truser::role_wkocoach) == 0) {
			continue;
		}
		int64_t cwa_uid = pb_user.cwa_uid();
		if (!is_valid_uid(cwa_uid)) {
			continue;
		}

		items.push_back(gui2::tmenu::titem(pb_user.nickname() + " | " + str_cast(pb_user.cwa_uid()), items.size()));
		receivers.push_back(treceiver(pb_user));
	}

	if (items.empty()) {
		std::string msg = _("upload user error: no role_coach or no valid cwa_uid");
		gui2::show_message(null_str, msg);
		return;
	}

	int cursel = nposm;
	{
		gui2::tmenu dlg(items, initial_sel, nullptr, true);
		dlg.show(widget.get_x(), widget.get_y() + widget.get_height() + 16 * twidget::hdpi_scale);
		if (dlg.get_retval() != gui2::twindow::OK) {
			return;
		}

		cursel = dlg.selected_val();
	}

	const pb2::tuser& receiver_pb = receivers[cursel].pb_user;
	int64_t receiver_cwa_uid = receiver_pb.cwa_uid();
	std::string warning_msg = i18n::freq_msgstr_1str(i18n::msgid_sent_xx_not_undone, _("Personal profile"));

	symbols["name"] = receiver_pb.nickname();
	symbols["cwa_uid"] = str_cast(receiver_cwa_uid);
	std::string receiver_info = vgettext2("Receiver: $name(cwa_uid: $cwa_uid)", symbols);
	warning_msg += "\n\n" + ht::generate_format(receiver_info, font::GRAY_COLOR, font::SIZE_SMALL);
	if (gui2::show_message2(null_str, warning_msg, gui2::tmessage::yes_no_buttons) != gui2::twindow::OK) {
		return;
	}

	upload_user(receiver_cwa_uid);
}

void thelper_usermgr::click_erase_user(tbutton& widget)
{
	tlistbox& list = *person_list_;

	const tperson_key* keys = person_keys_.data();
	int key_count = person_keys_.size();
	int checked_count = 0;

	std::set<int> desire_del_pb_ats;
	std::string first_nick;
	int NUM = 0;
	for (int at = 0; at < key_count; at ++) {
		const tperson_key& key = keys[at];
		if (!key.checked) {
			continue;
		}
		if (first_nick.empty()) {
			first_nick = users_pb_.users(key.pb_at).nickname();
		}
		NUM ++;
		desire_del_pb_ats.insert(key.pb_at);
	}
	VALIDATE(NUM > 0, null_str);

	utils::string_map symbols;
	std::string title = first_nick;

	if (NUM > 1) {
		symbols["name"] = first_nick;
		symbols["total"] = str_cast(NUM);
		symbols["others"] = str_cast(NUM - 1);
		title = vgettext2("$name and $others others, $total", symbols);
	}

	const std::string msg = i18n::freq_msgstr_2str(i18n::msgid_confirm_delete_2str, truser::role_name_from_role(curr_role_), title);
	if (gui2::show_message2(null_str, msg, gui2::tmessage::yes_no_buttons) != gui2::twindow::OK) {
		return;
	}

	ttoggle_panel* cursel = list.cursel();
	int prev_sel_at = cursel != nullptr? cursel->at(): nposm;

	for (std::set<int>::const_reverse_iterator rit = desire_del_pb_ats.rbegin(); rit != desire_del_pb_ats.rend(); ++ rit) {
		int pb_user_at = *rit;
		users_pb_.mutable_users()->DeleteSubrange(pb_user_at, 1);
	}

	write_users_pb2(nposm);

	reload_person_list();

	app_did_user_deleted(list, prev_sel_at);
}

bool thelper_usermgr::can_continue_if_user_dirty(const std::string& action) const
{
	VALIDATE(!action.empty(), null_str);

	if (disable_warning_row_change_) {
		return true;
	}

	if (warning_row_change_ && user_dirty()) {
		std::string msg = i18n::freq_msgstr_2str(i18n::msgid_confirm_unsaved_changes, user_.nickname, action);

		utils::string_map symbols;
		symbols["action"] = action;

		if (gui2::show_message2(i18n::freq_msgstr(i18n::msgid_unsaved_changes), msg, 
			gui2::tmessage::yes_no_buttons, null_str, null_str,
			vgettext2("Discard and $action", symbols), _("Continue Editing")) != gui2::twindow::OK) {
			return false;
		}
	}
	return true;
}

bool thelper_usermgr::did_person_list_row_pre_change(tlistbox& list, ttoggle_panel& row)
{
	if (!can_continue_if_user_dirty(_("Switch"))) {
		return false;
	}

	int pb_user_at = uint64_2_int(row.cookie());
	return app_did_person_list_row_pre_change(row.at(), pb_user_at);
}

void thelper_usermgr::did_person_list_row_changed(tlistbox& list, ttoggle_panel& row)
{
	int pb_user_at = uint64_2_int(row.cookie());

	user_.from_pb_user(users_pb_.users(pb_user_at));

	tmp_user_ = user_;
	// tmp_user_.role_flags |= curr_role_;

	app_did_person_list_row_changed(row.at(), pb_user_at);

	// detail_key_.set_edit(row.at(), pb_user_at, user_);
	// enter_top_detail_layer(false);
}

bool thelper_usermgr::did_person_check_pre_changed(ttoggle_button& widget, int row_at)
{
	const tperson_key* keys = person_keys_.data();
	int key_count = person_keys_.size();
	int checked_count = 0;

	const int max_allow_checked = 5;
	for (int at = 0; at < key_count; at ++) {
		const tperson_key& key = keys[at];
		if (at == row_at) {
			VALIDATE(!key.checked, null_str);
		}
		if (key.checked) {
			checked_count ++;
		}
	}
	if (checked_count >= max_allow_checked) {
		utils::string_map symbols;
		symbols["max"] = str_cast(max_allow_checked);
		std::string msg = vgettext2("You can select up to $max person", symbols);
		SDL_Point click_point = calc_rect_center(widget.get_rect());
		window_priv_->toast().start(click_point, nposm, msg);
		return false;
	}

	return true;
}

void thelper_usermgr::did_person_check_changed(ttoggle_button& widget, int row_at)
{
	person_keys_[row_at].checked = widget.get_value();
	
	did_check_changed();
}

void thelper_usermgr::did_check_changed()
{
	const tperson_key* keys = person_keys_.data();
	int key_count = person_keys_.size();
	int checked_count = 0;

	for (int at = 0; at < key_count; at ++) {
		const tperson_key& key = keys[at];
		if (key.checked) {
			checked_count ++;
		}
	}

	selecged_grid_->set_visible(checked_count != 0? twidget::VISIBLE: twidget::INVISIBLE);
	if (checked_count == 0) {
		return;
	}

	utils::string_map symbols;
	symbols["count"] = str_cast(checked_count);
	selected_label_->set_label(vgettext2("Selected $count persons", symbols));
}

void thelper_usermgr::handle_longpress_user(int row_at)
{
}

/*
void thelper_usermgr::did_gender_report_changed(treport& report, ttoggle_button& row)
{
	tmp_user_.gender = uint64_2_int(row.cookie());

	refresh_toolbar_ui();
}
*/

void thelper_usermgr::cgfield_pre(int cgid, const std::string& val_widget_id, const std::string& cg_widget_id, tpanel& panel)
{
	VALIDATE(cgfields_.count(cgid) != 0, null_str);
	tcgfield& field = cgfields_.find(cgid)->second;

	VALIDATE(field.cg_widget == nullptr, null_str);

	tgrid& grid = panel.grid();
	twindow& window = *window_priv_;
	tbutton* button = nullptr;

	int cg_mode = tchip_group::mode_button;
	if (cgid == cgid_training_goals) {
		cg_mode = tchip_group::mode_toggle;
	}

	panel.set_border("bg_12_ffffff_4caf50");
	field.panel_widget = &panel;
	{
		VALIDATE(!val_widget_id.empty(), null_str);

		ttoggle_panel* toggle_panel = find_widget<ttoggle_panel>(&grid, "_cg_toggle_panel", false, true);
		toggle_panel->set_did_state_changed(std::bind(&thelper_usermgr::cgfield_did_toggle_panel_state_changed, this, _1, std::ref(field)));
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
			VALIDATE(false, null_str);
/*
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
			field.copy_widget = button;
			field.copy_widget->set_icon("misc/copy.png");
*/

		} else {
			field.toolbar_grid->set_visible(twidget::INVISIBLE);
		}

		button = find_widget<tbutton>(&grid, "_cg_fold", false, true);
		connect_signal_mouse_left_click(
				*button
			, std::bind(
			&thelper_usermgr::cgfield_click_cg_fold
			, this, std::ref(*button), cgid));
		// button->set_label("misc/fold_expand.png");
		button->set_border(null_str);
		button->set_exclusive_text_font_color(color_to_uint32(font::LOBBY_COLOR));
		// button->set_visible(twidget::INVISIBLE);
		field.fold_widget = button;

		timage* image = find_widget<timage>(&grid, "_cg_folded_flag", false, true);
		field.folded_flag_widget = image;
	}

	bool show_add_chip_always = false;
	bool show_mgr_chip = true;
	tchip_group* chip_group = new tchip_group(window, *find_widget<ttrack>(&grid, cg_widget_id, false, true), cg_mode, 
		show_add_chip_always, show_mgr_chip);

	bool curr_pb_dirty = false;
	pb2::ttag_pool& pb_tags = *users_pb_.mutable_tags();

	int size = 0;
	std::string field_name_label;
	/* if (cgid == cgid_sleep_quality) {
		field_name_label = _("Sleep Quality");
		if (field.val_widget != nullptr) {
			field.val_widget->set_label(wkocoach.sleep_quality());
		}

		size = wkocoach.sleep_quality_tags_size();
		if (size != 0) {
			for (int at = 0; at < size; at ++) {
				chip_group->insert_chip(wkocoach.sleep_quality_tags(at), false);
			}

		} else {
			// auto* sleep_quality_tags = curr_mutable_wkocoach.mutable_sleep_quality_tags();
			const aplt::tchip_tpl& tpl = aplt::freq_chip_tpls.find(aplt::chip_sleep_quality)->second;
			for (std::vector<std::string>::const_iterator it = tpl.vec.begin(); it != tpl.vec.end(); ++ it) {
				const std::string& name = *it;
				chip_group->insert_chip(name, false);
				wkocoach.add_sleep_quality_tags(name);
			}
			curr_pb_dirty = true;
		}
		VALIDATE(wkocoach.sleep_quality_tags_size() == chip_group->chip_size(), null_str);

	} else*/ if (cgid == cgid_training_goals) {
		field_name_label = field.name; // _("Body parts (Multi-select)")
/*
		if (field.val_widget != nullptr) {
			field.val_widget->set_label(cgfield_join_repeated(wkocoach, cgid));
		}
*/
		size = pb_tags.training_goals_size();
		if (size != 0) {
			for (int at = 0; at < size; at ++) {
				chip_group->insert_chip(pb_tags.training_goals(at), false);
			}

		} else {
			std::vector<std::string> goals_vec;
			collect_wkotrain_goals(&goals_vec, nullptr);
			for (std::vector<std::string>::const_iterator it = goals_vec.begin(); it != goals_vec.end(); ++ it) {
				const std::string& name = *it;
				chip_group->insert_chip(name, false);
				pb_tags.add_training_goals(name);
			}
			curr_pb_dirty = true;
		}
		VALIDATE(pb_tags.training_goals_size() == chip_group->chip_size(), null_str);
/*
		// sel body_parts-chip in current value.
		size = wkocoach.body_parts_size();
		const std::map<std::string, int>& chip_label_map = chip_group->chip_label_map();
		for (int at = 0; at < size; at ++) {
			std::string part = wkocoach.body_parts(at);
			if (chip_label_map.count(part) != 0) {
				chip_group->set_chip_sel(chip_label_map.find(part)->second, true);
			}
		}
*/
	} else {
		VALIDATE(false, null_str);
	}

	if (field.field_name_widget != nullptr) {
		field.field_name_widget->set_label(field_name_label);
	}

	chip_group->set_did_chip_clicked(std::bind(&thelper_usermgr::cgfield_did_chip_clicked, this, _1, _2, _3, cgid));
	chip_group->set_did_chip_sel_changed(std::bind(&thelper_usermgr::cgfield_did_chip_sel_changed, this, _1, _2, _3, cgid));
	chip_group->set_did_chip_will_erase(std::bind(&thelper_usermgr::cgfield_did_chip_will_erase, this, _1, _2, _3, cgid));
	field.cg_widget = chip_group;

	// VALIDATE(val_widget_id.empty(), null_str);
	// field.cg_widget->enter_or_exit_editable(true);

	if (curr_pb_dirty) {
		saver_set_changed(saver_tags_chip);
	}

	VALIDATE(cgid == cgid_training_goals, null_str);
	cgfield_handle_fold(cgid, true, false);
}

void thelper_usermgr::cgfield_reload(int cgid)
{
	truser& user = tmp_user_;

	VALIDATE(cgfields_.count(cgid) != 0, null_str);
	tcgfield& field = cgfields_.find(cgid)->second;
	field.validate_valid();

	tchip_group* chip_group = field.cg_widget;
	chip_group->set_chips_sel(false);
	// chip_group->clear(false);

	int size;
	if (cgid == cgid_training_goals) {
		if (field.val_widget != nullptr) {
			field.val_widget->set_label(user.cgfield_join_repeated(cgid));
		}

		// sel body_parts-chip in current value.
		size = user.student.training_goals.size();
		const std::map<std::string, int>& chip_label_map = chip_group->chip_label_map();
		for (int at = 0; at < size; at ++) {
			std::string goal = user.student.training_goals[at];
			if (chip_label_map.count(goal) != 0) {
				chip_group->set_chip_sel(chip_label_map.find(goal)->second, true, false);
			}
		}

	} else {
		VALIDATE(false, null_str);
	}
}

bool thelper_usermgr::verify_new_chip_label(const std::string& label, const std::map<std::string, int>& chip_label_map, int cgid) const
{
	if (label.empty()) {
		return false;
	}
	if (chip_label_map.count(label) != 0) {
		return false;
	}
	return true;
}

void thelper_usermgr::cgfield_did_chip_clicked(tchip_group& widget, const tchip_group::tchip& chip, int chip_at, int cgid)
{
	if (chip_at != tchip_group::add_chip_at) {
		// cgfield_did_label_clicked(wkocoach, widget, chip.label, cgid);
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

	/* if (cgid == cgid_sleep_quality) {
		const aplt::tchip_tpl& tpl = aplt::freq_chip_tpls.find(aplt::chip_sleep_quality)->second;
		for (std::vector<std::string>::const_iterator it = tpl.vec.begin(); it != tpl.vec.end(); ++ it) {
			const std::string& name = *it;
			if (chip_label_map.count(name) != 0) {
				continue;
			}
			freq_vals.push_back(std::make_pair(name, null_str));
		}

	} else if (cgid == cgid_pain) {
		const aplt::tchip_tpl& tpl = aplt::freq_chip_tpls.find(aplt::chip_pain)->second;
		for (std::vector<std::string>::const_iterator it = tpl.vec.begin(); it != tpl.vec.end(); ++ it) {
			const std::string& name = *it;
			if (chip_label_map.count(name) != 0) {
				continue;
			}
			freq_vals.push_back(std::make_pair(name, null_str));
		}

	} else */if (cgid == cgid_training_goals) {
		std::vector<std::string> goals_vec;
		collect_wkotrain_goals(&goals_vec, nullptr);
		for (std::vector<std::string>::const_iterator it = goals_vec.begin(); it != goals_vec.end(); ++ it) {
			const std::string& name = *it;
			if (chip_label_map.count(name) != 0) {
				continue;
			}
			freq_vals.push_back(std::make_pair(name, null_str));
		}

	} /*else if (cgid == cgid_target_muscles) {
		for (std::vector<std::string>::const_iterator it = aplt::target_muscles_vec.begin(); it != aplt::target_muscles_vec.end(); ++ it) {
			const std::string& id = *it;
			const std::string& name = aplt::target_muscles.find(id)->second.name;
			if (chip_label_map.count(name) != 0) {
				continue;
			}
			freq_vals.push_back(std::make_pair(name, null_str));
		}

	} else if (cgid == cgid_prep_note) {
		const aplt::tchip_tpl& tpl = aplt::freq_chip_tpls.find(aplt::chip_prep_note)->second;
		for (std::vector<std::string>::const_iterator it = tpl.vec.begin(); it != tpl.vec.end(); ++ it) {
			const std::string& name = *it;
			if (chip_label_map.count(name) != 0) {
				continue;
			}
			freq_vals.push_back(std::make_pair(name, null_str));
		}

	} else if (cgid == cgid_summary_note) {
		const aplt::tchip_tpl& tpl = aplt::freq_chip_tpls.find(aplt::chip_summary_note)->second;
		for (std::vector<std::string>::const_iterator it = tpl.vec.begin(); it != tpl.vec.end(); ++ it) {
			const std::string& name = *it;
			if (chip_label_map.count(name) != 0) {
				continue;
			}
			freq_vals.push_back(std::make_pair(name, null_str));
		}

	} else if (cgid == cgid_ex_note) {
		const aplt::tchip_tpl& tpl = aplt::freq_chip_tpls.find(aplt::chip_ex_note)->second;
		for (std::vector<std::string>::const_iterator it = tpl.vec.begin(); it != tpl.vec.end(); ++ it) {
			const std::string& name = *it;
			if (chip_label_map.count(name) != 0) {
				continue;
			}
			freq_vals.push_back(std::make_pair(name, null_str));
		}

	} */else {
		VALIDATE(false, null_str);
	}

	std::string new_label;
	{
		gui2::tedit_box_param param(title, prefix, placeholder, initial, remark, null_str, _("OK"), max_chars, gui2::tedit_box_param::show_cancel);
		param.freq_vals = freq_vals;
		param.did_text_changed = std::bind(&thelper_usermgr::verify_new_chip_label, this, _1, std::ref(chip_label_map), cgid);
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
	/* if (cgid == cgid_sleep_quality) {
		wkocoach.add_sleep_quality_tags(new_label);
		VALIDATE(widget.chip_size() == wkocoach.sleep_quality_tags_size(), null_str);

	} else if (cgid == cgid_pain) {
		wkocoach.add_pain_tags(new_label);
		VALIDATE(widget.chip_size() == wkocoach.pain_tags_size(), null_str);

	} else */ if (cgid == cgid_training_goals) {
		users_pb_.mutable_tags()->add_training_goals(new_label);
		VALIDATE(widget.chip_size() == users_pb_.tags().training_goals_size(), null_str);

	} /* else if (cgid == cgid_target_muscles) {
		wkocoach.add_target_muscles_tags(new_label);
		VALIDATE(widget.chip_size() == wkocoach.target_muscles_tags_size(), null_str);

	} else if (cgid == cgid_prep_note) {
		wkocoach.add_prep_note_tags(new_label);
		VALIDATE(widget.chip_size() == wkocoach.prep_note_tags_size(), null_str);

	} else if (cgid == cgid_summary_note) {
		wkocoach.add_summary_note_tags(new_label);
		VALIDATE(widget.chip_size() == wkocoach.summary_note_tags_size(), null_str);

	} else if (cgid == cgid_ex_note) {
		VALIDATE(curr_layer_ == phase_workout, null_str);

		pb2::texercise* ex = aplt::mutable_ex_from_ex_at(wkocoach, curr_layer_, curr_ex_at_);
		ex->add_ex_note_tags(new_label);
		VALIDATE(widget.chip_size() == ex->ex_note_tags_size(), null_str);

	} */ else {
		VALIDATE(false, null_str);
	}

	saver_set_changed(saver_tags_chip);
}

void thelper_usermgr::cgfield_did_chip_sel_changed(tchip_group& widget, const tchip_group::tchip& chip, int chip_at, int cgid)
{
	truser& user = tmp_user_;

	VALIDATE(cgfields_.count(cgid) != 0, null_str);
	tcgfield& field = cgfields_.find(cgid)->second;
	field.validate_valid();

	{
		const std::string label = field.val_widget->label();
		if (game_config::os == os_windows) {
			VALIDATE(label == user.cgfield_join_repeated(cgid), null_str);
		}
	}

	bool erased = false;
	bool inserted = chip.sel();
	int size = 0;
	std::string value;
	if (cgid == cgid_training_goals) {
		size = user.student.training_goals.size();
		for (int at = 0; at < size; ++ at) {
			if (user.student.training_goals[at] == chip.label) {
				if (!chip.sel()) {
					user.student.training_goals.erase(user.student.training_goals.begin() + at);
					erased = true;
				} else {
					inserted = false;
				}
				break;
			}
		}
		if (inserted) {
			VALIDATE(chip.sel(), null_str);
			user.student.training_goals.push_back(chip.label);
		}

	} /* else if (cgid == cgid_target_muscles) {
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

	} */ else {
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
		value = user.cgfield_join_repeated(cgid);
		field.val_widget->set_label(value);
		
		refresh_toolbar_ui();
	}
}

bool thelper_usermgr::cgfield_did_chip_will_erase(tchip_group& widget, const tchip_group::tchip& chip, int chip_at, int cgid)
{
	VALIDATE(cgfields_.count(cgid) != 0, null_str);
	tcgfield& field = cgfields_.find(cgid)->second;
	field.validate_valid();

	// VALIDATE(detail_key_.valid(), null_str);

	const std::string& label = chip.label;
	utils::string_map symbols;
	truser& user = tmp_user_;

	bool val_label_dirty = false;
	int size = 0;
	bool erased = false;
	/* if (cgid == cgid_sleep_quality) {
		size = wkocoach.sleep_quality_tags_size();
		for (int at = 0; at < size; ++ at) {
			if (wkocoach.sleep_quality_tags(at) == label) {
				wkocoach.mutable_sleep_quality_tags()->DeleteSubrange(at, 1);
				erased = true;
				break;
			}
		}
		VALIDATE(wkocoach.sleep_quality_tags_size() == widget.chip_size(), null_str);

	} else if (cgid == cgid_pain) {
		size = wkocoach.pain_tags_size();
		for (int at = 0; at < size; ++ at) {
			if (wkocoach.pain_tags(at) == label) {
				wkocoach.mutable_pain_tags()->DeleteSubrange(at, 1);
				erased = true;
				break;
			}
		}
		VALIDATE(wkocoach.pain_tags_size() == widget.chip_size(), null_str);

	} else */ if (cgid == cgid_training_goals) {
		// 1/2: body_parts
		size = user.student.training_goals.size();
		for (int at = 0; at < size; ++ at) {
			if (user.student.training_goals[at] == label) {
				symbols["label"] = label;
				std::string msg = vgettext2("erase a chip, do erase $label in val?", symbols);
				if (gui2::show_message2(null_str, msg, gui2::tmessage::yes_no_buttons) != gui2::twindow::OK) {
					return false;
				} else {
					user.student.training_goals.erase(user.student.training_goals.begin() + at);
					val_label_dirty = true;
				}
				break;
			}
		}

		// 2/2: body_parts_tags
		pb2::ttag_pool* tags = users_pb_.mutable_tags();
		size = tags->training_goals_size();
		for (int at = 0; at < size; ++ at) {
			if (tags->training_goals(at) == label) {
				tags->mutable_training_goals()->DeleteSubrange(at, 1);
				erased = true;
				break;
			}
		}
		VALIDATE(tags->training_goals_size() == widget.chip_size() - 1, null_str);

	} /* else if (cgid == cgid_target_muscles) {
		// 1/2: target_muscles
		if (update_val) {
			size = wkocoach.target_muscles_size();
			for (int at = 0; at < size; ++ at) {
				if (wkocoach.target_muscles(at) == label) {
					wkocoach.mutable_target_muscles()->DeleteSubrange(at, 1);
					val_label_dirty = true;
					break;
				}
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
		VALIDATE(wkocoach.target_muscles_tags_size() == widget.chip_size(), null_str);

	} else if (cgid == cgid_prep_note) {
		size = wkocoach.prep_note_tags_size();
		for (int at = 0; at < size; ++ at) {
			if (wkocoach.prep_note_tags(at) == label) {
				wkocoach.mutable_prep_note_tags()->DeleteSubrange(at, 1);
				erased = true;
				break;
			}
		}
		VALIDATE(wkocoach.prep_note_tags_size() == widget.chip_size(), null_str);

	} else if (cgid == cgid_summary_note) {
		size = wkocoach.summary_note_tags_size();
		for (int at = 0; at < size; ++ at) {
			if (wkocoach.summary_note_tags(at) == label) {
				wkocoach.mutable_summary_note_tags()->DeleteSubrange(at, 1);
				erased = true;
				break;
			}
		}
		VALIDATE(wkocoach.summary_note_tags_size() == widget.chip_size(), null_str);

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
		VALIDATE(ex->ex_note_tags_size() == widget.chip_size(), null_str);

	} */ else {
		VALIDATE(false, null_str);
	}
	VALIDATE(erased, null_str);

	if (val_label_dirty) {
		std::string value = user.cgfield_join_repeated(cgid);
		field.val_widget->set_label(value);
	}

	saver_set_changed(saver_tags_chip);

	refresh_toolbar_ui();
	return true;
}

void thelper_usermgr::cgfield_handle_fold(int cgid, bool fold, bool validate_toggle_panel)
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

void thelper_usermgr::cgfield_click_cg_fold(tbutton& widget, int cgid)
{
	VALIDATE(cgfields_.count(cgid) != 0, null_str);
	tcgfield& field = cgfields_.find(cgid)->second;

	bool desire_fold = !field.is_folded;
	cgfield_handle_fold(cgid, desire_fold);

	if (desire_fold) {
		return;
	}
/*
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
	}
*/
}

void thelper_usermgr::cgfield_did_toggle_panel_state_changed(ttoggle_panel& widget, tcgfield& field)
{
	// VALIDATE(is_coach_, null_str);
	VALIDATE(field.is_folded, null_str);

	cgfield_click_cg_fold(*field.fold_widget, field.id);
}

/*
std::string thelper_usermgr::cgfield_join_repeated(const truser& user, int cgid) const
{
	const std::string dunhao_msgstr = utils::UCS2_to_UTF8(CN_PUNCT_DUNHAO);
	std::string result;

	int size = 0;
	if (cgid == cgid_training_goals) {
		const truser::tstudent& student = user.student;
		size = student.training_goals.size();
		for (int at = 0; at < size; at ++) {
			if (at != 0) {
				result.append(dunhao_msgstr);
			}
			result.append(student.training_goals[at]);
		}

	} else {
		VALIDATE(false, null_str);
	}
	return result;
}
*/
void thelper_usermgr::longpress_widget(bool& halt, const tpoint& coordinate, ttoggle_panel& row)
{
	halt = true;

	tmsg_data_longpress_user* pdata = new tmsg_data_longpress_user(row.at());
	rtc::Thread::Current()->Post(RTC_FROM_HERE, &phandler_, MSG_LONGPRESS_USER, pdata);
/*

	const aplt::twkoscript& script = candidate_scripts_[row.at()];

	surface surf = font::get_rendered_text(script.title, INT_MAX, font::SIZE_DEFAULT, font::BLACK_COLOR);

	twindow& window = *window_;
	window.set_drag_surface(surf, false);

	// longpress_shape_ = &shape;

	tpoint new_coordinate(coordinate.x - surf->w / 2, coordinate.y - surf->h / 2);

	SDL_Point custom_xy_formula{- surf->w / 2, - surf->h / 2};
	// longpress_custom_xy_formula_ = custom_xy_formula;
	window.start_drag(&custom_xy_formula, coordinate, std::bind(&thelper_usermgr::did_drag_mouse_motion, this, _1, _2, std::ref(window), row.at()),
		std::bind(&thelper_usermgr::did_drag_mouse_leave, this, _1, _2, _3, row.at()));
*/
}

bool thelper_usermgr::did_drag_mouse_motion(const int x, const int y, gui2::twindow& window, int row_at)
{
/*
	SDL_Rect list_rect = day_workout_list_->get_rect();
	const bool allow = point_in_rect(x, y, list_rect);

	cursor::set(allow? cursor::NORMAL: cursor::ILLEGAL_DRAG);
*/
	return true;
}

void thelper_usermgr::did_drag_mouse_leave(const int x, const int y, bool up_result, int row_at)
{
/*
	tclear_drag_candidate_lock lock(*this);

	if (up_result) {
		SDL_Rect list_rect = day_workout_list_->get_rect();
		const bool allow = point_in_rect(x, y, list_rect);

		const aplt::twkoscript& script = candidate_scripts_[row_at];
		const std::string candidate_id2 = utils::join_app_prefix_id(working_aplt_.bundleid, script.id);
		if (allow) {
			aplt::twkocourse::tday& day = tmp_course_.days[day_at_];

			bool found = false;
			bool dirty = false;
			for (std::vector<aplt::twkocourse::tworkout>::iterator it = day.workouts.begin(); it != day.workouts.end(); ++ it) {
				aplt::twkocourse::tworkout& workout = *it;
				if (workout.get_id2(working_aplt_.bundleid) != candidate_id2) {
					continue;
				}
				found = true;
				if (workout.rounds >= WKO_MAX_ROUNDS_PER_WORKOUT) {
					continue;
				}
				workout.rounds ++;

				dirty = true;
			}
			if (!found) {
				day.workouts.push_back(aplt::twkocourse::tworkout());
				aplt::twkocourse::tworkout& workout = day.workouts.back();
				workout.id = script.id;
				workout.rounds = 1;

				dirty = true;
			}

			if (dirty) {
				reload_day_workout_list(*day_workout_list_);

				refresh_toolbar_ui();
			}
		}
	}
*/
}

void thelper_usermgr::update_insert_person_label()
{
	std::string label = add_role_msgstr(curr_role_);
	insert_person_widget_->set_label(label);
}

bool thelper_usermgr::user_dirty() const
{
	return !tmp_user_.equal(user_);
}

void thelper_usermgr::refresh_toolbar_ui()
{
	bool dirty = user_dirty();
	save_widget_->set_active(dirty);
}

void thelper_usermgr::upload_user(int64_t receiver_cwa_uid)
{
	VALIDATE(is_valid_uid(receiver_cwa_uid), null_str);

	app_pre_upload_user();

	const pb2::tusers& users_pb = users_pb_;
	const int user_count = users_pb.users_size();

	std::vector<std::string> nicknames;
	std::vector<timage_pair> images;

	telem_array_C tmp_data(sizeof(uint8_t));

	const tperson_key* keys = person_keys_.data();
	int key_count = person_keys_.size();
	int checked_count = 0;

	for (int at = 0; at < key_count; at ++) {
		const tperson_key& key = keys[at];
		if (!key.checked) {
			continue;
		}
		const pb2::tuser& pb_user = users_pb.users(key.pb_at);
		uint32_t role_flags = pb_user.role_flags();
/*
		if ((role_flags & truser::role_wkostudent) == 0) {
			continue;
		}
*/
		const std::string nickname = pb_user.nickname();
		nicknames.push_back(nickname);

		tmp_data.clear();

		int size = pb_user.ByteSizeLong();
		tmp_data.resize_data(size, 0);
		pb_user.SerializePartialToArray(tmp_data.data, size);

		images.push_back(timage_pair(nickname, (const uint8_t* )tmp_data.data, size));
	}


	aplt::twkorevise revise;
	int64_t evt_ts = time(nullptr);
	revise.set_upload_user(evt_ts, cwuser_.uid, cwuser_.username, cwuser_.deviceid, nicknames);

	// 11263: cwa_133696802123
	// 11112: ancientcc
	int64_t receiver_uid = receiver_cwa_uid;
	Json::Value json_event;
	revise.to_json(json_event);
	int image_format = nposm;

	bool ret = net::cswamp_addevent2(cwuser_, evt_ts, net::cswamp_evttype_courseup_to_fan, receiver_uid, json_event, image_format, images, false);
	if (!ret) {
		return;
	}
/*
	std::string log = revise.to_string();
*/
	std::string log = "send user: " + revise.msg;
	aplt::tb_api& b_api = aplt::get_b_api();
	b_api.aplt_add_msg_log(time(nullptr), log, 0, false);

	gui2::show_message(null_str, _("Sent"));
}

// true: no error, can save.
// false: has error, cannot save.
bool thelper_usermgr::save_or_back_can_continue(bool save)
{
	const truser& user = tmp_user_;

	// tdraw_item_C* err_item = nullptr;
	std::string err_msg;

	uint64_t res = user.is_valid2(err_msg);
	if (res != TCOOKIE3F_CHECK_OK) {
		err_msg = truser::fomrat_is_valid2_result(res, err_msg);

	} else {
		VALIDATE(err_msg.empty(), null_str);
	}

	if (!err_msg.empty()) {
		std::stringstream err;
		err << err_msg;

		err << "\n\n";
		if (save) {
			err << _("There is a data error, and cannot save.");
			gui2::show_message(null_str, err.str());

			return false;

		} else {
			err << _("There is a data error, and cannot save. Do you want to keep exiting without saving?");
			if (gui2::show_message2(null_str, err.str(), gui2::tmessage::yes_no_buttons) != gui2::twindow::OK) {
				return false;
			}
		}
	}
	return true;
}

void thelper_usermgr::click_save()
{
	VALIDATE(user_dirty(), null_str);
	bool no_error = save_or_back_can_continue(true);
	if (!no_error) {
		return;
	}

	tmp_user_.last_write_time = time(nullptr);
	app_handle_save();

	user_ = tmp_user_;

	refresh_toolbar_ui();
}

void thelper_usermgr::app_timer_handler2(uint32_t now)
{
	int saver_threshold_ms = 3000;
	if ((int)(now - last_write_curr_pb_ticks_) >= saver_threshold_ms) {
		// SDL_Log("%u {dbg_saver}check savers...", SDL_GetTicks());
		do_sync_edit_savers();
	}
}

void thelper_usermgr::app_OnMessage2(rtc::Message* msg)
{
	switch (msg->message_id) {
	case MSG_LONGPRESS_USER:
		{
			tmsg_data_longpress_user* pdata = static_cast<tmsg_data_longpress_user*>(msg->pdata);
			handle_longpress_user(pdata->row_at);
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

