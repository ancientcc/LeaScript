#define GETTEXT_DOMAIN "kdesktop-lib"

#include "gui/dialogs/home.hpp"

#include "gui/widgets/label.hpp"
#include "gui/widgets/button.hpp"
#include "gui/widgets/toggle_button.hpp"
#include "gui/widgets/text_box.hpp"
#include "gui/widgets/listbox.hpp"
#include "gui/widgets/report.hpp"
#include "gui/widgets/stack.hpp"
#include "gui/widgets/scroll_text_box.hpp"
#include "gui/widgets/window.hpp"
#include "gui/dialogs/menu.hpp"
#include "gui/dialogs/message.hpp"
#include "gui/dialogs/edit_box.hpp"
#include "gui/dialogs/dlg_utils.hpp"
#include "gui/dialogs/messagefs.hpp"
#include "gettext.hpp"
#include "rose_version.hpp"
#include "formula_string_utils.hpp"
#include "config_cache.hpp"
#include <SDL_peripheral.h>
#include "base_driver_core.hpp"
#include "drivers_core.hpp"
#include "cfg_cpp_api_core.hpp"

#include <net/base/ip_endpoint.h>

#include "sound.hpp"
#include "net.hpp"
#include "base_instance.hpp"
#include "wkoscript.hpp"
#include "wkocourse.hpp"
#include "health.hpp"

#include "chinese.hpp"

using namespace std::placeholders;

extern bool will_enter_landscape_module(tbase_driver_core& base_driver, const std::string& module);

extern void wkocourse_enrolls_to_pref(const std::map<std::string, aplt::twkocourse_enroll>& enrolls);
extern std::string wkocourse_enroll_miss_course_msg(const std::map<aplt::taplt_key, aplt::tapplet>& applets, const std::string& enroll_id2);

namespace gui2 {

REGISTER_DIALOG(kdesktop, home)


thome::thome(gui2::trstore::tslot& slot, tpbremotes& pbremotes, tble2& ble, std::map<aplt::taplt_key, aplt::tapplet>& applets,
	tbase_driver_core& base_driver, tdrivers_core& drivers, aplt::tcfg_cpp_api_core& cfg_cpp_api,
	std::map<std::string, aplt::twkocourse_enroll>& wkocourse_enrolls, std::map<std::string, aplt::twkocourse>& wkocourses, 
	aplt::thealth& health, int startup_layer)
	: tscan(ble)
	, aplt::tdesktop(*this, slot, applets, APPLET0)
	, tkeepalive(base_driver, wkocourse_enrolls, wkocourses)
	, trcswamp_login(current_user, wkocourse_enrolls, wkocourses)
	// , pbremotes_(pbremotes)
	, applets_(applets)
	, base_driver_(base_driver)
	, drivers_(drivers)
	, cfg_cpp_api_(cfg_cpp_api)
	, wkocourse_enrolls_(wkocourse_enrolls)
	, wkocourses_(wkocourses)
	, health_(health)
	, startup_layer_(startup_layer)
	, current_layer_(nposm)
	, visible_rdp_widget_(nullptr)
	, body_widget_(nullptr)
	, navigation_report_(nullptr)
	, curr_rdp_at_(nposm)
	, ipaddr_(nullptr)
	, rdp_report_(nullptr)
	, rdp_stack_(nullptr)
	, day_label_widget_(nullptr)
	, day_btn_widget_(nullptr)
	, enroll_more_widget_(nullptr)
	, workout_list_(nullptr)
	, scene_list_(nullptr)
	, battery_widget_(nullptr)
	, start_base_node_widget_(nullptr)
	, scroll_logs_to_bottom_(true)
	, event_list_(nullptr)
	, devel_widget_(nullptr)
{
	set_timer_interval(800);
}

thome::~thome()
{
}

void thome::pre_show()
{
	window_->set_escape_disabled(true);
	window_->set_label("misc/bg_ffffff.png");

	find_widget<tlabel>(window_, "title", false).set_label(game_config::get_app_msgstr(null_str));

	tbutton* button = find_widget<tbutton>(window_, "visible_rdp", false, true);
	connect_signal_mouse_left_click(
				*button
			, std::bind(
			&thome::click_visible_rdp
			, this));
	visible_rdp_widget_ = button;

	body_widget_ = find_widget<tstack>(window_, "body", false, true);
	pre_rdp(*body_widget_->layer(RDP_LAYER));
	pre_scan(*body_widget_->layer(SCAN_LAYER), *this);
	pre_applet(*body_widget_->layer(APPLET_LAYER));
	pre_event(*body_widget_->layer(EVENT_LAYER));
	pre_me(*body_widget_->layer(ME_LAYER));

	treport* report = find_widget<treport>(window_, "navigation", false, true);
	// tcontrol* item = &report->insert_item(null_str, _("Remote desktop"));
	tcontrol* item;
	// const bool english_error = false;
	item = &report->insert_item(null_str, _("home^rdp_layer"));
	item->set_icon("misc/home.png");

	item = &report->insert_item(null_str, _("home^apps_layer"));
	item->set_icon("misc/applet.png");

	item = &report->insert_item(null_str, _("Event"));
	item->set_icon("misc/event.png");

	item = &report->insert_item(null_str, _("Me"));
	item->set_icon("misc/me.png");

	// item = &report->insert_item(null_str, _("Remote IP"));
	// item->set_icon("misc/scan.png");

	report->set_did_item_pre_change(std::bind(&thome::did_navigation_pre_change, this, _1, _2, _3));
	report->set_did_item_changed(std::bind(&thome::did_navigation_changed, this, _1, _2));
	report->select_item(startup_layer_);
	navigation_report_ = report;

	// At first, invisible 'rdp_grid'.
	toggle_visible_rdp();
}

void thome::post_show()
{
	scan_post_show();
	rdpcookie_.landscape = preferences::landscape();
}


void thome::app_first_drawn()
{
	// event_list in in event_layer, place it here is no effect.
/*
	if (event_list_->rows() > 0) {
		tmsg_data_listbox_scroll_to_bottom* pdata = new tmsg_data_listbox_scroll_to_bottom(*window_, *event_list_);
		rtc::Thread::Current()->Post(RTC_FROM_HERE, this, POST_MSG_LOGS_SCROLL_TO_BOTTOM, pdata);
	}
*/
}

void thome::pre_rdp(tgrid& grid)
{
	std::stringstream ss;
	utils::string_map symbols;

	//
	// rdp panel
	//
	const int max_ipv4_str_chars = 3 + 1 + 3 + 1 + 3 + 1 + 3;
	// ip addr
	ipaddr_ = find_widget<ttext_box>(&grid, "ipaddr", false, true);
	ipaddr_->set_did_text_changed(std::bind(&thome::did_text_box_changed, this, std::ref(grid), _1));
	ipaddr_->set_maximum_chars(max_ipv4_str_chars);
	ipaddr_->set_placeholder("192.168.1.109");
	ipaddr_->set_label(preferences::currentremote());

	tbutton* button = find_widget<tbutton>(&grid, "orientation", false, true);
	connect_signal_mouse_left_click(
				*button
			, std::bind(
			&thome::click_orientation
			, this, std::ref(*button)));
	button->set_label(preferences::landscape()? _("Landscape"): _("Portrait"));

	button = find_widget<tbutton>(&grid, "desktop", false, true);
	connect_signal_mouse_left_click(
				*button
			, std::bind(
			&thome::click_rdp
			, this, std::ref(*button)));
	button->set_active(can_rdp());


	ttoggle_button* toggle = find_widget<ttoggle_button>(&grid, "ratio_switchable", false, true);
	toggle->set_value(preferences::ratioswitchable());
	toggle->set_did_state_changed(std::bind(&thome::did_ratio_switchable_changed, this, _1));
	symbols.clear();
	symbols["item"] = game_config::screen_modes.find(screenmode_ratio)->second;
	toggle->set_label(vgettext2("When switching mode, can select '$item'", symbols));

	tlabel* label = nullptr;
	if (game_config::os == os_ios) {
		symbols["desktop"] = _("Enter desktop");
		symbols["applet"] = _("Applet");
		symbols["store"] = aplt::all_fake_applets.find(aplt::builtinid_store)->second.name;
		label = find_widget<tlabel>(&grid, "remark", false, true);
		label->set_label(vgettext2("If '$desktop', and connect fails, you may enter the '$store' in '$applet' and let connect to network. Then come back to this interface.", symbols));
	}

	//
	// workout relative
	//
	treport* report = find_widget<treport>(&grid, "rdp_report", false, true);
	// aplt::twkocourse course;
	for (std::map<std::string, aplt::twkocourse_enroll>::const_iterator it = wkocourse_enrolls_.begin(); it != wkocourse_enrolls_.end(); ++ it) {
		const aplt::twkocourse_enroll& enroll = it->second;
		VALIDATE(enroll.valid(), null_str);
		std::string label;

		if (wkocourses_.count(enroll.id2) != 0) {
			label = wkocourses_.find(enroll.id2)->second.title;
		} else {
			label = enroll.id;
		}

		report->insert_item(null_str, label);
	}
	report->insert_item(null_str, _("Single workout"));

	// report->set_did_item_pre_change(std::bind(&twko_settings::did_main_report_pre_change, this, _1, _2, _3));
	report->set_did_item_changed(std::bind(&thome::did_rdp_report_changed, this, _1, _2));
	rdp_report_ = report;

	tstack* stack = find_widget<tstack>(&grid, "rdp_stack", false, true);
	rdp_stack_ = stack;

	pre_rdp_course(*rdp_stack_->layer(RDP_COURSE_LAYER));
	pre_rdp_single(*rdp_stack_->layer(RDP_SINGLE_LAYER));

	rdp_report_->select_item(0);
}

void thome::pre_applet(tgrid& grid)
{
	treport* report = find_widget<treport>(&grid, "applets", false, true);
	tlabel* label = find_widget<tlabel>(window_, "pinyin_label", false, true);
	tbutton* button = find_widget<tbutton>(window_, "upgrade_pinyin", false, true);
	rapplets_pre_show(*window_, *report, label, button);

	battery_widget_ = find_widget<tlabel>(window_, "battery_info", false, true);
	button = find_widget<tbutton>(window_, "install_base_driver", false, true);
	connect_signal_mouse_left_click(
			  *button
			, std::bind(
			&thome::click_install_base_driver
			, this, std::ref(*button)));
	button->set_label(_("Install"));
	start_base_node_widget_ = button;
	refresh_battery_label();
}

void thome::pre_event(tgrid& grid)
{
	tkeepalive::pre_show(*window_, *find_widget<tlabel>(&grid, "network_status", false, true));

	utils::string_map symbols;
	symbols["days"] = str_cast(LOGS_PB_MAX_DAYS);
	symbols["max_logs"] = str_cast(LOGS_PB_MAX_LOGS);
	std::string msg = vgettext2("A maximum of $days days of logs can be stored, and no more than $max_logs logs can be stored", symbols);
	find_widget<tlabel>(&grid, "remark", false, true)->set_label(msg);

	tlistbox* list = find_widget<tlistbox>(&grid, "event_list", false, true);
	list->enable_select(false);
	list->set_did_pullrefresh(cfg_2_os_size(48), std::bind(&thome::did_keepalive_pullrefresh_refresh, this, _1, _2, std::ref(grid)));

	event_list_ = list;
	reload_log_list(*event_list_);
}

void thome::pre_me(tgrid& grid)
{
	std::stringstream ss;

	trcswamp_login::pre_show(*window_, grid);
	{
		tstack* stack = find_widget<tstack>(&grid, "login_stack", false, true);
		// stack->set_visible(twidget::INVISIBLE);
	}


	tbutton* button = find_widget<tbutton>(&grid, "syncapplet", false, true);
	connect_signal_mouse_left_click(
				*button
			, std::bind(
			&thome::click_syncapplets
			, this, std::ref(*button)));
	button->set_visible(twidget::INVISIBLE);

	utils::string_map symbols;

	symbols["apps_layer"] = _("home^apps_layer");
	const std::string help_msg = vgettext2("workout help, $apps_layer", symbols);
	
	// tlabel* label = find_widget<tlabel>(&grid, "help", false, true);
	// label->set_label(help_msg);
	// label->set_visible(twidget::INVISIBLE);

	ttoggle_button* toggle = find_widget<ttoggle_button>(&grid, "startup_from_kcoach", false, true);
	toggle->set_value(preferences::startupfromkcoach());
	toggle->set_did_state_changed(std::bind(&thome::did_startup_from_kcoach_changed, this, _1));

	button = find_widget<tbutton>(&grid, "upgrade", false, true);
	connect_signal_mouse_left_click(
				*button
			, std::bind(
			&thome::click_me_upgrade
			, this, std::ref(*button)));
	if (game_config::os == os_ios) {
		find_widget<tbutton>(&grid, "upgrade", false, true)->set_visible(twidget::INVISIBLE);
	}

	ss.str("");
	ss << "hdpi: " << str_cast(twidget::hdpi_scale);
	ss << " statusbar: " << str_cast(game_config::statusbar_height);
	ss << " navigationbar: " << str_cast(game_config::navigation_height);
	ss << " fullscreen_awlays: " << (game_config::fullscreen_awlays? "true": "fasle");
	SDL_Rect rect = video_.bound();
	ss << " video_.bound: (" << rect.x << ", " << rect.y << ", " << rect.w << ", " << rect.h << ")";
	tlabel* label = find_widget<tlabel>(&grid, "devel", false, true);
	label->set_label(ss.str());
	label->set_visible(twidget::INVISIBLE);
	devel_widget_ = label;

	button = find_widget<tbutton>(&grid, "icon", false, true);
	connect_signal_mouse_left_click(
				*button
			, std::bind(
			&thome::click_me_icon
			, this, std::ref(*button)));

	ss.str("");
	ss << " V" << game_config::version.str(true) << (game_config::b64? "-b64": "-b32");
	if (game_config::os == os_windows) {
		SDL_OsInfo info;
		SDL_GetOsInfo(&info);
		ss << " model: " << info.model << " S/N: " << info.serialnumber << "(" << info.cpuid << ")";
	}
	find_widget<tlabel>(&grid, "version", false).set_label(ss.str());
}

bool thome::did_navigation_pre_change(treport& report, ttoggle_button& from, ttoggle_button& to)
{
	if (from.at() == SCAN_LAYER) {
		scan_navigation_pre_change();

	} else if (from.at() == ME_LAYER) {
		// tgrid& grid = *body_widget_->layer(ME_LAYER);
		// find_widget<tgrid>(&grid, "generate_grid", false, true)->set_visible(twidget::INVISIBLE);
	}
	return true;
}

void thome::did_navigation_changed(treport& report, ttoggle_button& row)
{
	tgrid* current_layer = body_widget_->layer(row.at());
	body_widget_->set_radio_layer(row.at());

	current_layer_ = row.at();

	visible_rdp_widget_->set_visible(current_layer_ == RDP_LAYER? twidget::VISIBLE: twidget::HIDDEN);

	if (row.at() == RDP_LAYER) {
		int rdp_layer = is_rdp_course_layer()? RDP_COURSE_LAYER: RDP_SINGLE_LAYER;
		tgrid* grid = rdp_stack_->layer(rdp_layer);

		if (rdp_layer == RDP_COURSE_LAYER) {
			update_course_ui(*grid);
		}
		reload_scene_list(*scene_list_);

	} else if (row.at() == SCAN_LAYER) {
		scan_navigation_changed();

	} else if (row.at() == EVENT_LAYER) {
		tcontrol& item = navigation_report_->item(EVENT_LAYER);
		item.set_icon("misc/event.png");

		instance->adjust_logs_pb();
		if (scroll_logs_to_bottom_ && event_list_->rows() > 0) {
			scroll_logs_to_bottom_ = false;

			tmsg_data_listbox_scroll_to_bottom* pdata = new tmsg_data_listbox_scroll_to_bottom(*window_, *event_list_);
			rtc::Thread::Current()->Post(RTC_FROM_HERE, this, POST_MSG_LOGS_SCROLL_TO_BOTTOM, pdata);
		}

	} else if (row.at() == ME_LAYER) {
		set_login_layer();
	}
}

//
// rdp layer
//

std::string get_day_msg(int course_day_at, int total_days)
{
	char buf[128];
	SDL_snprintf(buf, sizeof(buf), "Day %i/%i", course_day_at + 1, total_days);

	return buf;
}
/*
bool enroll_can_erase(const aplt::twkocourse_enroll& enroll, int total_days)
{
	if (enroll.price == WKO_PRICE_0) {
		return true;
	}

	if (enroll.active != nposm) {
		int64_t expire_ts = enroll.calc_expire(total_days);
		return time(nullptr) > expire_ts;
	}
	return false;
}
*/

std::string get_enroll_msg(bool detials, const aplt::twkocourse_enroll& enroll, const aplt::twkocourse* wkocourse, 
	const std::map<aplt::taplt_key, aplt::tapplet>& applets, bool& is_unactive, bool& is_expired,
	int* pcourse_day_at, bool* pcourse_day_at_is_valid)
{
	VALIDATE(enroll.valid(), null_str);
/*
	const aplt::twkocourse* wkocourse = nullptr;
	if (wkocourses.count(enroll.id2) != 0) {
		wkocourse = &wkocourses.find(enroll.id2)->second;
	}
*/
	// std::string day_msg;
	// std::string day_title_msg;
	std::string enroll_msg;

	// bool is_unactive = false;
	// bool is_expired = false;

	int course_day_at = nposm;
	bool course_day_at_is_valid = false;
	if (wkocourse != nullptr) {
		if (enroll.active != nposm) {
			course_day_at = aplt::today_day_at_to_course_day_at(enroll.active, wkocourse->total_days);

		} else {
			// Allow practicing the workout on the first day, so that it can be activated.
			course_day_at = 0;
			if (!wkocourse->prerequisite.empty()) {
				course_day_at = enroll.active_day_at;
			}
			is_unactive = true;
		}
		course_day_at_is_valid = course_day_at >= 0 && course_day_at < wkocourse->total_days;
	}

	utils::string_map symbols;
	if (wkocourse != nullptr) {
		if (course_day_at_is_valid) {
/*		
			day_msg = get_day_msg(course_day_at, wkocourse->total_days);
			day_title_msg = wkocourse->days[course_day_at].title;
*/
		}

		symbols["purchase"] = utils::format_time_ymdhms(enroll.purchase);
		symbols["price"] = utils::format_fen_to_yuan(enroll.price, true, true);
		if (enroll.active != nposm) {
			int64_t expire_ts = enroll.calc_expire(wkocourse->total_days);

			symbols["active"] = utils::format_time_ymdhms(enroll.active);
			symbols["expire"] = utils::format_time_ymdhms(expire_ts);

			if (course_day_at_is_valid) {
				if (detials) {
					enroll_msg = vgettext2("Expires on $expire. Purchase time: $purchase, $price, Active time: $active.", symbols);

				} else {
					enroll_msg = vgettext2("Expires on $expire . Activated", symbols);
				}

			} else if (time(nullptr) > expire_ts) {
				enroll_msg = vgettext2("Expired (expiration time: $expire). Purchase time: $purchase, $price, Active time: $active.", symbols);
				is_expired = true;
			}

		} else {
			int64_t force_acive_ts = enroll.calc_force_active(wkocourse->grace_period_days);
			symbols["force_active"] = utils::format_time_ymdhms(force_acive_ts);
			symbols["first_day"] = utils::format_time_ymd3(force_acive_ts + 1);
			if (detials) {
				enroll_msg = vgettext2("Not activated. $purchase, $price", symbols);
			} else {
				enroll_msg = vgettext2("Not activated. $force_active, $first_day", symbols);
			}
		}
	} else {
		enroll_msg = wkocourse_enroll_miss_course_msg(applets, enroll.id2);
	}

	if (pcourse_day_at != nullptr) {
		*pcourse_day_at = course_day_at;
	}

	if (pcourse_day_at_is_valid != nullptr) {
		*pcourse_day_at_is_valid = course_day_at_is_valid;
	}

	return enroll_msg;
}

void thome::update_course_ui(tgrid& grid)
{
	VALIDATE(curr_rdp_at_ < (int)wkocourse_enrolls_.size(), null_str);
	course_workout_names_.clear();

	std::map<std::string, aplt::twkocourse_enroll>::const_iterator curr_it = wkocourse_enrolls_.begin();
	if (curr_rdp_at_ != 0) {
		std::advance(curr_it, curr_rdp_at_);
	}
	const aplt::twkocourse_enroll& enroll = curr_it->second;
	VALIDATE(enroll.valid(), null_str);

	utils::string_map symbols;

	bool clear_list = true;
	tlistbox& list = *workout_list_;
	const aplt::twkocourse* wkocourse = nullptr;
	if (wkocourses_.count(enroll.id2) != 0) {
		wkocourse = &wkocourses_.find(enroll.id2)->second;
	}

	// std::string enroll_msg;

	bool is_unactive = false; 
	bool is_expired = false;
	int course_day_at = nposm;
	bool course_day_at_is_valid = false;
	std::string enroll_msg = get_enroll_msg(false, enroll, wkocourse, applets_, is_unactive, is_expired, 
		&course_day_at, &course_day_at_is_valid);

	std::string day_msg;
	std::string day_title_msg;
	if (wkocourse != nullptr && course_day_at_is_valid) {
		day_msg = get_day_msg(course_day_at, wkocourse->total_days);
		day_title_msg = wkocourse->days[course_day_at].title;
	}

/*
	bool is_unactive = false;
	bool is_expired = false;

	int course_day_at = nposm;
	bool course_day_at_is_valid = false;
	if (wkocourse != nullptr) {
		if (enroll.active != nposm) {
			course_day_at = aplt::today_day_at_to_course_day_at(enroll.active, wkocourse->total_days);

		} else {
			// Allow practicing the workout on the first day, so that it can be activated.
			course_day_at = 0;
			if (!wkocourse->prerequisite.empty()) {
				course_day_at = enroll.active_day_at;
			}
			is_unactive = true;
		}
		course_day_at_is_valid = course_day_at >= 0 && course_day_at < wkocourse->total_days;
	}

	if (wkocourse != nullptr) {
		if (course_day_at_is_valid) {
			// day_msg = buf;
			day_msg = get_day_msg(course_day_at, wkocourse->total_days);
			day_title_msg = wkocourse->days[course_day_at].title;
		}

		symbols["purchase"] = utils::format_time_ymdhms(enroll.purchase);
		symbols["price"] = utils::format_fen_to_yuan(enroll.price, true, true);
		if (enroll.active != nposm) {
			int64_t expire_ts = enroll.calc_expire(wkocourse->total_days);

			symbols["active"] = utils::format_time_ymdhms(enroll.active);
			symbols["expire"] = utils::format_time_ymdhms(expire_ts);

			if (course_day_at_is_valid) {
				enroll_msg = vgettext2("Expires on $expire. Purchase time: $purchase, $price, Active time: $active.", symbols);

			} else if (time(nullptr) > expire_ts) {
				enroll_msg = vgettext2("Expired (expiration time: $expire). Purchase time: $purchase, $price, Active time: $active.", symbols);
				is_expired = true;
			}

		} else {
			int64_t force_acive_ts = enroll.calc_force_active(wkocourse->grace_period_days);
			symbols["force_active"] = utils::format_time_ymdhms(force_acive_ts);
			symbols["first_day"] = utils::format_time_ymd3(force_acive_ts + 1);
			enroll_msg = vgettext2("Not activated. $purchase, $price, $force_active, $first_day", symbols);
		}
	} else {
		enroll_msg = wkocourse_enroll_miss_course_msg(applets_, enroll.id2);
	}
*/
	bool in_extension_unactive = enroll.active == nposm && wkocourse != nullptr && !wkocourse->prerequisite.empty();
	if (!in_extension_unactive) {
		day_label_widget_->set_label(day_msg);
	} else {
		day_btn_widget_->set_label(day_msg);
	}
	day_label_widget_->set_visible(in_extension_unactive? twidget::INVISIBLE: twidget::VISIBLE);
	day_btn_widget_->set_visible(in_extension_unactive? twidget::VISIBLE: twidget::INVISIBLE);
	day_btn_widget_->set_active(base_driver_.scene_id().empty());

	find_widget<tlabel>(&grid, "day_title", false, true)->set_label(day_title_msg);
	find_widget<tlabel>(&grid, "enroll", false, true)->set_label(enroll_msg);

	// bool allow_erase = wkocourse == nullptr || is_expired || enroll.price == WKO_PRICE_0;
	bool allow_erase = wkocourse == nullptr || enroll.can_erase(wkocourse->total_days);
	// wkocourse_erase_enroll_widget_->set_visible(allow_erase? twidget::VISIBLE: twidget::INVISIBLE);

	if (course_day_at_is_valid) {
		VALIDATE(wkocourse != nullptr, null_str);
		reload_course_workout_list(list, enroll, wkocourse->days[course_day_at]);

	} else {
		list.clear();
	}
}

void thome::click_course_workout_start(tlistbox& list, tbutton& widget, const std::string& course_id2, const aplt::twkocourse::tday& wkoday, int wokrout_at)
{
	VALIDATE(wokrout_at < (int)wkoday.workouts.size(), null_str);

	const std::string wkocourse_id2 = course_id2;
	const aplt::twkocourse::tworkout& workout = wkoday.workouts[wokrout_at];
	start_wkocourse_script(wkocourse_id2, wkoday, workout);
}

void thome::pre_rdp_course(tgrid& grid)
{
	day_label_widget_ = find_widget<tlabel>(&grid, "day_label", false, true);

	tbutton* button = find_widget<tbutton>(&grid, "day_btn", false, true);
	connect_signal_mouse_left_click(
			*button
		, std::bind(
		&thome::click_day_btn
		, this, std::ref(*button)));
	button->set_icon("misc/edit.png");
	day_btn_widget_ = button;

	button = find_widget<tbutton>(&grid, "enroll_more", false, true);
	connect_signal_mouse_left_click(
			*button
		, std::bind(
		&thome::click_enroll_more
		, this, std::ref(*button)));
	enroll_more_widget_ = button;
/*
	button = find_widget<tbutton>(&grid, "erase", false, true);
	connect_signal_mouse_left_click(
			*button
		, std::bind(
		&thome::click_erase_enroll
		, this, std::ref(*button)));
	wkocourse_erase_enroll_widget_ = button;
*/

	tlistbox* list = find_widget<tlistbox>(&grid, "workout_list", false, true);
	list->enable_select(false);
	// list->set_did_can_drag(std::bind(&thelper_klink::did_scene_can_drag, this, _1, _2));
	workout_list_ = list;
}

void thome::pre_rdp_single(tgrid& grid)
{
	utils::string_map symbols;
	tlabel* label;

	if (cfg_cpp_api_.base_scenes().empty()) {
		// find_widget<tbutton>(&grid, "workout_help", false, true)->set_visible(twidget::INVISIBLE);

		symbols["rdp_layer"] = _("home^rdp_layer");
		symbols["apps_layer"] = _("home^apps_layer");
		symbols["import_cfg"] = "klink_phone(default)(zh_CN).cfg";

		label = find_widget<tlabel>(&grid, "scene_list_remark", false, true);
		label->set_label(vgettext2("scene_list remark $rdp_layer, $apps_layer, $import_cfg", symbols));

		tbutton* button = find_widget<tbutton>(&grid, "vlog_example", false, true);
		button->set_icon("misc/start.png");
		connect_signal_mouse_left_click(
					*button
				, std::bind(
				&thome::click_open_url
				, this, std::ref(*button), true));

		button = find_widget<tbutton>(&grid, "user_guide", false, true);
		button->set_icon("misc/start.png");
		connect_signal_mouse_left_click(
					*button
				, std::bind(
				&thome::click_open_url
				, this, std::ref(*button), false));

		tpanel* panel = find_widget<tpanel>(&grid, "kcoach_remark_panel", false, true);
		panel->set_border("bg_12_ffffff_4caf50");

		label = find_widget<tlabel>(&grid, "kcoach_remark", false, true);
		label->set_label(_("wko^kcoach help guide"));

	} else {
		find_widget<tgrid>(&grid, "url_grid", false, true)->set_visible(twidget::INVISIBLE);

		find_widget<tpanel>(&grid, "kcoach_remark_panel", false, true)->set_visible(twidget::INVISIBLE);
	}

	tlistbox* list = find_widget<tlistbox>(&grid, "scene_list", false, true);
	list->enable_select(false);
	// list->set_did_can_drag(std::bind(&thelper_klink::did_scene_can_drag, this, _1, _2));
	scene_list_ = list;

	// reload_scene_list(*scene_list_);
}

bool thome::is_rdp_course_layer() const
{
	return curr_rdp_at_ < (int)wkocourse_enrolls_.size();
}

void thome::did_rdp_report_changed(treport& report, ttoggle_button& row)
{
	curr_rdp_at_ = row.at();

	int desire_rdp_layer = is_rdp_course_layer()? RDP_COURSE_LAYER: RDP_SINGLE_LAYER;
	rdp_stack_->set_radio_layer(desire_rdp_layer);
	tgrid* grid = rdp_stack_->layer(desire_rdp_layer);

	if (is_rdp_course_layer()) {
		update_course_ui(*grid);

	} else {
		reload_scene_list(*scene_list_);
	}
}

void thome::click_day_btn(tbutton& widget)
{
	std::vector<gui2::tmenu::titem> items;
	int initial_sel = nposm;
    
	VALIDATE(is_rdp_course_layer(), null_str);

	std::map<std::string, aplt::twkocourse_enroll>::iterator enroll_it = wkocourse_enrolls_.begin();
	if (curr_rdp_at_ != 0) {
		std::advance(enroll_it, curr_rdp_at_);
	}
	aplt::twkocourse_enroll& enroll = enroll_it->second;
	VALIDATE(enroll.active == nposm, null_str);

	VALIDATE(wkocourses_.count(enroll.id2) != 0, null_str);
	const aplt::twkocourse& wkocourse = wkocourses_.find(enroll.id2)->second;
	VALIDATE(!wkocourse.prerequisite.empty(), null_str);

	for (int at = 0; at < wkocourse.total_days; at ++) {
		std::string name = "Day ";
		name.append(str_cast(at + 1));
		items.push_back(gui2::tmenu::titem(name, at));
		if (at == enroll.active_day_at) {
			initial_sel = at;
		}
	}

	if (items.empty()) {
		return;
	}

	gui2::tmenu dlg(items, initial_sel, nullptr, true);
	dlg.show(widget.get_x(), widget.get_y() + widget.get_height() + 16 * twidget::hdpi_scale);
	if (dlg.get_retval() != gui2::twindow::OK) {
		return;
	}

	const int cursel = dlg.selected_val();
	enroll.active_day_at = cursel;

	// 2/3: update wkocourse_enrolls in pref.
	wkocourse_enrolls_to_pref(wkocourse_enrolls_);

	VALIDATE(is_rdp_course_layer(), null_str);
	tgrid* grid = rdp_stack_->layer(RDP_COURSE_LAYER);
	update_course_ui(*grid);

	const std::string day_msg = get_day_msg(enroll.active_day_at, wkocourse.total_days);
	day_btn_widget_->set_label(day_msg);
}

#define MAX_PROTRAIT_CHARS		16

void thome::click_enroll_more(tbutton& widget)
{
	std::map<std::string, aplt::twkocourse_enroll>::iterator enroll_it = wkocourse_enrolls_.begin();
	if (curr_rdp_at_ != 0) {
		std::advance(enroll_it, curr_rdp_at_);
	}
	aplt::twkocourse_enroll& enroll = enroll_it->second;

	std::string title = enroll.id2;
	const aplt::twkocourse* wkocourse = nullptr;
	if (wkocourses_.count(enroll.id2) != 0) {
		// VALIDATE(enroll.active != nposm, null_str);

		wkocourse = &wkocourses_.find(enroll.id2)->second;
		// int64_t expire_ts = enroll.calc_expire(wkocourse->total_days);
		// VALIDATE(time(nullptr) > expire_ts, null_str);
		// VALIDATE(enroll.can_erase(wkocourse->total_days), null_str);

		title = wkocourse->title;
	}

	bool is_unactive = false;
	bool is_expired = false;
	std::string enroll_msg = get_enroll_msg(true, enroll, wkocourse, applets_, is_unactive, is_expired, nullptr, nullptr);
	bool allow_erase = wkocourse == nullptr || enroll.can_erase(wkocourse->total_days);

	enum {course_detail, course_erase};
	std::string erase_msg;
	if (allow_erase) {
		erase_msg = ht::generate_format(_("wkocourse^Delete enroll"), color_to_uint32(font::BAD_COLOR));
	} else {
		erase_msg = ht::generate_format(_("wkocourse^Cannot delete enroll"), color_to_uint32(font::GRAY_COLOR));
	}

	std::vector<gui2::tmessagefs::titem> items;
	items.push_back(gui2::tmessagefs::titem(_("wkocourse^View enroll details"), course_detail));
	items.push_back(gui2::tmessagefs::titem(erase_msg, course_erase));

	std::string title2 = utils::truncate_to_max_chars2(title, MAX_PROTRAIT_CHARS, true);
	SDL_Point res = gui2::show_messagefs(title2, items, null_str, halign_center);
	if (res.x == gui2::twindow::CANCEL) {
		return;

	}
	if (res.y == course_detail) {
		gui2::show_message(null_str, enroll_msg);
		return;
	}

	if (!allow_erase) {
		return;
	}

	const std::string msg = i18n::freq_msgstr_2str(i18n::msgid_confirm_delete_2str, _("wkocourse^Enroll"), title);
	if (gui2::show_message2(null_str, msg, gui2::tmessage::yes_no_buttons) != gui2::twindow::OK) {
		return;
	}

	if (wkocourse != nullptr) {
		// VALIDATE(enroll.active != nposm, null_str);

		// int64_t expire_ts = enroll.calc_expire(wkocourse->total_days);
		// VALIDATE(time(nullptr) > expire_ts, null_str);
		VALIDATE(enroll.can_erase(wkocourse->total_days), null_str);
	}

	wkocourse_enrolls_.erase(enroll_it);
	wkocourse_enrolls_to_courses(applets_, wkocourse_enrolls_, wkocourses_);

	wkocourse_enrolls_to_pref(wkocourse_enrolls_);

	rdp_report_->erase_item(curr_rdp_at_);
}

void thome::click_erase_enroll(tbutton& widget)
{
	VALIDATE(is_rdp_course_layer(), null_str);

	std::map<std::string, aplt::twkocourse_enroll>::iterator enroll_it = wkocourse_enrolls_.begin();
	if (curr_rdp_at_ != 0) {
		std::advance(enroll_it, curr_rdp_at_);
	}
	aplt::twkocourse_enroll& enroll = enroll_it->second;

	std::string title = enroll.id2;
	const aplt::twkocourse* wkocourse = nullptr;
	if (wkocourses_.count(enroll.id2) != 0) {
		// VALIDATE(enroll.active != nposm, null_str);

		wkocourse = &wkocourses_.find(enroll.id2)->second;
		// int64_t expire_ts = enroll.calc_expire(wkocourse->total_days);
		// VALIDATE(time(nullptr) > expire_ts, null_str);
		VALIDATE(enroll.can_erase(wkocourse->total_days), null_str);

		title = wkocourse->title;
	}

	const std::string msg = i18n::freq_msgstr_2str(i18n::msgid_confirm_delete_2str, _("wkocourse^Enroll"), title);
	if (gui2::show_message2(null_str, msg, gui2::tmessage::yes_no_buttons) != gui2::twindow::OK) {
		return;
	}

	wkocourse_enrolls_.erase(enroll_it);
	wkocourse_enrolls_to_courses(applets_, wkocourse_enrolls_, wkocourses_);

	wkocourse_enrolls_to_pref(wkocourse_enrolls_);

	rdp_report_->erase_item(curr_rdp_at_);
}

bool to_scene(const std::string& name, const std::string& filename, const std::string& bundleid, const std::string& wkocourse_id2, aplt::tbase_scene& scene)
{
	// VALIDATE(!wkoscript_id.empty(), null_str);
	VALIDATE(is_bundleid(bundleid), null_str);
	VALIDATE(!wkocourse_id2.empty(), null_str);

	scene.clear();
/*
	const aplt::tapplet* aplt = aplt::aplt_from_bundleid(applets, bundleid);
	if (aplt == nullptr) {
		return false;
	}
	std::string filename = aplt::twkoscript::id_to_filename(wkoscript_id);
	aplt::twkoscript script;
	script.from_aplt_file(*aplt, filename);
	if (!script.valid()) {
		return false;
	}
*/
	scene.set_name(name);
	scene.aplt = bundleid;
	scene.task = aplt::reserved_tasks.find(aplt::taskid_workout)->second.id;
	scene.input_vars.insert(std::make_pair(scene.file_key, filename));
	scene.wkocourse_id2 = wkocourse_id2;
	return true;
}

uint32_t get_color(int actual, int plan)
{
	if (actual == 0) {
		return color_to_uint32(font::BAD_COLOR);
	} else if (actual < plan) {
		// return color_to_uint32(font::YELLOW_COLOR);
		return color_to_uint32(font::BLUE_COLOR);
	}
	return color_to_uint32(font::GOOD_COLOR);
}

void thome::reload_course_workout_list(tlistbox& list, const aplt::twkocourse_enroll& enroll, const aplt::twkocourse::tday& wkoday)
{
	list.clear();

	std::map<std::string, int> actual_workout_id2s;
	for (std::vector<aplt::twkocourse::tworkout>::const_iterator it = wkoday.workouts.begin(); it != wkoday.workouts.end(); ++ it) {
		const aplt::twkocourse::tworkout& workout = *it;
		const std::string id2 = workout.get_id2(enroll.aplt);
		VALIDATE(actual_workout_id2s.count(id2) == 0, null_str);
		actual_workout_id2s.insert(std::make_pair(id2, 0));
	}

	aplt::thealth::thealth_result2 result2;
	bool retbool = health_.load_health_data_4_report_me(time(nullptr), result2);
	for (int workout_at = 0; retbool && workout_at < (int)result2.workouts.size(); workout_at ++) {
		const aplt::thealth::tworkout_result2& workout = result2.workouts[workout_at];
		const std::string id2 = utils::join_app_prefix_id(workout.aplt, workout.id);
		if (actual_workout_id2s.count(id2) == 0) {
			continue;
		}
		// if (script.states.size() != workout.flow_states2.size()) {
		// If can be add 1, it must be completed.
		if (workout.history.final_state_at != (int)workout.flow_states2.size() - 1) {
			continue;
		}
		actual_workout_id2s.find(id2)->second ++;

	}

	const std::string& driver_scene_id = base_driver_.scene_id();

	const std::string& task =aplt::reserved_tasks.find(aplt::taskid_workout)->second.id;

	const std::vector<aplt::tbase_scene>& scenes = cfg_cpp_api_.base_scenes();
	std::stringstream ss;
	std::map<std::string, std::string> data;
	aplt::tbase_scene scene;
	char buf[256];
	aplt::twkoscript script;
	for (std::vector<aplt::twkocourse::tworkout>::const_iterator it = wkoday.workouts.begin(); it != wkoday.workouts.end(); ++ it) {
		const aplt::twkocourse::tworkout& workout = *it;
		const std::string id2 = workout.get_id2(enroll.aplt);

		const aplt::tapplet* aplt = aplt::aplt_from_bundleid(applets_, workout.aplt(enroll.aplt));
		scene.clear();
		if (aplt != nullptr) {
			std::string filename = aplt::twkoscript::id_to_filename(workout.id);
			script.from_aplt_file(*aplt, filename);
			if (script.valid()) {
				to_scene(script.title, filename, workout.aplt(enroll.aplt), enroll.id2, scene);
			}
		} else {
			VALIDATE(false, null_str);
		}
		course_workout_names_.insert(std::make_pair(id2, scene.name()));

		ss.str("");
		int actual_count = actual_workout_id2s.find(id2)->second;
		SDL_snprintf(buf, sizeof(buf), "(%i/%i)",
			actual_count, workout.rounds);
		ss << ht::generate_format(buf, get_color(actual_count, workout.rounds));
		ss << scene.name_for_gui(18);
		data["name"] = ss.str();
		ss.str("");
		ss << task_name2_from_3id(applets_, scene.aplt, task, null_str, true);
		data["task"] = ss.str();
		data["amp"] = aplt::amp_modes.find(scene.amp)->second.id;
		data["input_vars"] = scene.join_input_vars();

		std::string png = "misc/start.png";

		std::set<std::string> me_ids = {scene.get_id(), scene.get_id(true)};

		bool is_me = me_ids.count(driver_scene_id) != 0;
		if (is_me) {
			png = base_driver_.subtask_state() == aplt::sts_ing? "misc/stop.png": "misc/start.png";
		}

		data["start"] = png;
		
		ttoggle_panel& row = list.insert_row(data);

		find_widget<tlabel>(&row, "input_vars", false, true)->set_border("bg_12_f2f2f7");

		tbutton* button = find_widget<tbutton>(&row, "start", false, true);
		connect_signal_mouse_left_click(
			*button
			, std::bind(
				&thome::click_course_workout_start
				, this
				, std::ref(list), std::ref(*button), std::ref(enroll.id2), std::ref(wkoday), row.at()));
	}

	// find_widget<tgrid>(window_, "auto_enter_dcamera_grid", false, true)->set_visible(twidget::INVISIBLE);

}

void thome::reload_scene_list(tlistbox& list)
{
	list.clear();

	const std::string pref_scene_id = preferences::base_scene_id();
	const std::string& driver_scene_id = base_driver_.scene_id();

	const std::vector<aplt::tbase_scene>& scenes = cfg_cpp_api_.base_scenes();
	std::stringstream ss;
	std::map<std::string, std::string> data;
	for (std::vector<aplt::tbase_scene>::const_iterator it = scenes.begin(); it != scenes.end(); ++ it) {
		const aplt::tbase_scene& scene = *it;

		// data["id"] = scene.id;
		data["name"] = scene.name_for_gui(18);
		ss.str("");
		ss << task_name2_from_3id(applets_, scene.aplt, scene.task, null_str, true);
		ss << " . " << aplt::amp_modes.find(scene.amp)->second.id;
		data["task"] = ss.str();
		// data["amp"] = aplt::amp_modes.find(scene.amp)->second.id;
		data["input_vars"] = scene.join_input_vars();

		std::string png = "misc/start.png";
		bool is_me = scene.get_id() == driver_scene_id;
		if (is_me) {
			png = base_driver_.subtask_state() == aplt::sts_ing? "misc/stop.png": "misc/start.png";
		}
		data["start"] = png;
		
		ttoggle_panel& row = list.insert_row(data);

		find_widget<tlabel>(&row, "input_vars", false, true)->set_border("bg_12_f2f2f7");

		tbutton* button = find_widget<tbutton>(&row, "start", false, true);
		connect_signal_mouse_left_click(
			*button
			, std::bind(
				&thome::click_scene_start
				, this
				, std::ref(list), std::ref(*button), row.at()));
	}
}

void thome::start_wkocourse_script(const std::string& wkocourse_id2, const aplt::twkocourse::tday& wkoday, const aplt::twkocourse::tworkout& workout)
{
	VALIDATE(!workout.id.empty(), null_str);

	const std::string course_aplt = utils::split_app_prefix_id(wkocourse_id2).first;
	std::vector<aplt::tbase_scene>& scenes = cfg_cpp_api_.mutable_base_scenes();

	const std::string workout_id2 = utils::join_app_prefix_id(workout.aplt(course_aplt), workout.id);
	VALIDATE(course_workout_names_.count(workout_id2) != 0, null_str);

	aplt::tbase_scene scene;
	std::string name("(");
	name.append(_("Course")).append(")").append(course_workout_names_.find(workout_id2)->second);
	to_scene(name, aplt::twkoscript::id_to_filename(workout.id), workout.aplt(course_aplt), wkocourse_id2, scene);

	const std::string& driver_scene_id = base_driver_.scene_id();
	std::set<std::string> me_ids = {scene.get_id(), scene.get_id(true)};
	bool is_me = me_ids.count(driver_scene_id) != 0;


	std::string start_scene_id;
	const int sts = base_driver_.subtask_state();

	bool insert = false;
	if (sts == aplt::sts_ing) {
		// A scene-subtask is currently running; stop it.
		base_driver_.start_or_stop_subtask(*cfg_cpp_api_.base_scene_from_id(driver_scene_id, true), false);

		// If the task being ended belongs to me, then this start/stop can complete its work.
		insert = !is_me;

	} else if (sts != aplt::sts_nposm) {
		VALIDATE(sts == aplt::sts_idle, null_str);
		VALIDATE(!driver_scene_id.empty(), null_str);
		// VALIDATE(sts == aplt::sts_idle || sts == aplt::sts_preempted, null_str);

		if (is_me) {
			// It merely resumes the current task from a idle state.
			start_scene_id = driver_scene_id;

		} else {
			insert = true;
		}

	} else {
		insert = true;
	}

	if (insert) {
		scenes.push_back(scene);
		cfg_cpp_api_.save_klink_pb(aplt::tbg_task::misc_cfg_base_scene);

		start_scene_id = scenes.back().get_id();
	}

	if (!start_scene_id.empty()) {
		// start
		const aplt::tbase_scene& scene2 = *cfg_cpp_api_.base_scene_from_id(start_scene_id, true);
		base_driver_.start_or_stop_subtask(scene2, false);
	}

	VALIDATE(wkocourse_enrolls_.count(wkocourse_id2) != 0, null_str);
	reload_course_workout_list(*workout_list_, wkocourse_enrolls_.find(wkocourse_id2)->second, wkoday);

	if (base_driver_.subtask_state() == aplt::sts_ing) {
		window_->set_retval(APPLET0 + aplt::builtinid_dcamera);

	} else {
		day_btn_widget_->set_active(base_driver_.scene_id().empty());
	}
}

void thome::click_scene_start(tlistbox& list, tbutton& widget, int row_at)
{
	if (!base_driver_.installed()) {
		utils::string_map symbols;
		symbols["driver"] = aplt::aplt_drivers.find(apltsotype_base)->second.name;
		std::string msg = vgettext2("$driver not installed.", symbols);
		gui2::show_message(null_str, msg);
		return;
	}

	const std::string pref_scene_id = preferences::base_scene_id();
	const std::string& driver_scene_id = base_driver_.scene_id();

	const std::vector<aplt::tbase_scene>& scenes = cfg_cpp_api_.base_scenes();
	const aplt::tbase_scene& scene = scenes[row_at];

	base_driver_.start_or_stop_subtask(scene, false);

	reload_scene_list(*scene_list_);

	if (base_driver_.subtask_state() == aplt::sts_ing) {
		window_->set_retval(APPLET0 + aplt::builtinid_dcamera);
	}
}

void thome::toggle_visible_rdp()
{
	tpanel* rdp_panel = find_widget<tpanel>(window_, "rdp_panel", false, true);

	twidget::tvisible curr_visible = rdp_panel->get_visible();
	twidget::tvisible desire_visible = twidget::VISIBLE;

	if (curr_visible == twidget::VISIBLE) {
		desire_visible = twidget::INVISIBLE;

	} else if (curr_visible == twidget::INVISIBLE) {

	} else {
		VALIDATE(false, null_str);
	}
	rdp_panel->set_visible(desire_visible);
}

void thome::click_visible_rdp()
{
	VALIDATE(current_layer_ == RDP_LAYER, null_str);
	toggle_visible_rdp();
}

void thome::click_orientation(tbutton& widget)
{
/*
	{
		std::string filename = game_config::preferences_dir + "/saves/wkorevise.cfg";
		health_.wkorevise_import_from_file(filename);
		return;
	}
*/
	{
		std::string product_id = "com.leagor.kdesktop.course.level5";
		if (game_config::os == os_windows || game_config::os == os_android) {
			// product_id = "alipay_sdk=alipay-easysdk-java-2.1.2&app_id=2021007103661389&biz_content=%7B%22out_trade_no%22%3A%2225822783-5d0c-40f7-b582-380b0aa41c32%22%2C%22total_amount%22%3A%220.99%22%2C%22subject%22%3A%22%E6%B5%8B%E8%AF%951%22%7D&charset=UTF-8&format=json&method=alipay.trade.app.pay&notify_url=https%3A%2F%2Fwww.cswamp.com%2Fapp%2Falipay%2Fnotify&sign=McSmRLpVdd3SPGG0yplQFTkLIiaCL0UFmi%2FOLXbgsC1s7%2B50LwEQt7iSg7XUIJ0yLneUhyTdKxUxcVfJN5kB5DfDfx45Y3ZiyKc40cUBLieEfWNMCwWkGetx%2FL%2BqElPVWR3U2zgAHQoCFlRMWEgpUsWXWJtkb%2BpwDmAiJi5MqW0PRQcVERpa5LSagmPANUulHCIf6AL7qnsCw9UvghQuYY3ReqO%2Fw1SXs9KKzaga9xPWWtUQrDrTECYqjH0GXErwmAyY%2Bg8Lx5LpIyXwkrXGt1Av%2FJI94qlGQjReUaaRjQLcOaMM0vnWZeQlw%2BrY2Iwwpv%2FBr3RRxMYIRAF3uOAtPA%3D%3D&sign_type=RSA2&timestamp=2026-10-06+15%3A51%3A54&version=1.0";
			product_id = "alipay_sdk=alipay-easysdk-java-2.1.2&app_id=2021007103661389&biz_content=%7B%22out_trade_no%22%3A%221b7e8bdf-90f2-40a0-a122-d1389be07c0b%22%2C%22total_amount%22%3A%221.00%22%2C%22subject%22%3A%22%E6%B5%8B%E8%AF%952%22%7D&charset=UTF-8&format=json&method=alipay.trade.app.pay&notify_url=https%3A%2F%2Fwww.cswamp.com%2Fapp%2Falipay%2Fnotify&sign=a9ekK6RMRuaMITCmrH4bmelS0ZHIctmA5QzhVLKulZsp6ohKAfEbcwFvRQhDZfK%2F1rsa%2FTdn%2Bvafr1L%2Bg3Sy98Sly4djrWB%2FrGVsoUYy5b8jVBGbwolx1LF%2FhdxWIj6ndAGABmN0h6%2FHfVqoBfr7wUTrBz9PlkR5wkzNLw2kx%2FStGS0u7k6z8dLm%2FO9TrpNg%2B10mzZLgWaKgkOGKZGK3xx7pR8rn6jVy2lbnwzKThtxgwebXszSIe5SkBP0gyq0Z8996PMqoNUX4R1lw9RoJ1zIxt4tDyFtHMeuPR5Clvnqrb3glBRjRF9wiA5zbx4zu2sTv5yP4dSGegVeQM8qC0w%3D%3D&sign_type=RSA2&timestamp=2026-10-06+18%3A43%3A18&version=1.0";
		}
		SDL_IAP_Purchase(product_id.c_str(), 25);
		return;
	}

	preferences::set_landscape(!preferences::landscape());
	widget.set_label(preferences::landscape()? _("Landscape"): _("Portrait"));
}

void thome::click_rdp(tbutton& widget)
{
	if (!will_enter_landscape_module(base_driver_, _("Enter desktop")))  {
		return;
	}
	VALIDATE(can_rdp(), null_str);
	net::IPAddress address((const uint8_t*)&rdpcookie_.ipv4, 4);
	preferences::set_currentremote(address.ToString());
	window_->set_retval(DESKTOP);
}

void thome::click_open_url(tbutton& widget, bool vlog_example)
{
	std::string url;
	if (vlog_example) {
		url = "https://www.bilibili.com/video/BV1m2bh6VEv8";
	} else {
		// user guide
		url = "https://www.bilibili.com/video/BV19U3E6rEYc";
	}
	SDL_OpenUrl(url.c_str());
}

void thome::did_ratio_switchable_changed(ttoggle_button& widget)
{
	preferences::set_ratioswitchable(widget.get_value());
}

bool thome::can_rdp() const
{
	return rdpcookie_.valid();
}

void thome::did_text_box_changed(tgrid& grid, ttext_box& widget)
{
	rdpcookie_.ipv4 = utils::to_ipv4(widget.label());

	tbutton* button = find_widget<tbutton>(&grid, "desktop", false, true);
	button->set_active(can_rdp());
}

void thome::refresh_battery_label()
{
	std::string label;
	bool start_base_node_is_visible = false;

	utils::string_map symbols;
	symbols["driver"] = aplt::aplt_drivers.find(apltsotype_base)->second.name;
	if (base_driver_.installed()) {
		VALIDATE(base_driver_.node_started(), null_str);
		const aplt::tapplet& aplt = *aplt::aplt_from_id(applets_, base_driver_.aplt_id());
		symbols["aplt"] = aplt.name2();	
		label = vgettext2("$driver installed: $aplt", symbols);

	} else {
		label = vgettext2("$driver not installed.", symbols);
		label = ht::generate_format(label, 0xffff0000);
		start_base_node_is_visible = true;
	}
	
	battery_widget_->set_label(label);
	start_base_node_widget_->set_visible(start_base_node_is_visible? twidget::VISIBLE: twidget::INVISIBLE);
}

void thome::click_install_base_driver(tbutton& widget)
{
	VALIDATE(!base_driver_.installed(), null_str);

	const std::string bundleid = aplt::get_bundleid(aplt::bundleid_leagor_basiclua);
	const aplt::tapplet* aplt = aplt::aplt_from_bundleid(applets_, bundleid);

	if (aplt == nullptr) {
		utils::string_map symbols;
		symbols["name"] = "kHome Lua";
		std::string msg = vgettext2("Please go to the store and download '$name' first.", symbols);
		gui2::show_message(null_str, msg);
		return;
	}

	preferences::set_driver(apltsotype_base, aplt->id);
	// base_driver_.set_slot(null_str, nullptr);
	drivers_.refresh();

	refresh_battery_label();
}

std::vector<aplt::tbuildin> thome::rapplets_get_fake_applets()
{
	std::vector<aplt::tbuildin> ret;
	ret.push_back(aplt::all_fake_applets.find(aplt::builtinid_klink)->second);
	ret.push_back(aplt::all_fake_applets.find(aplt::builtinid_usermgr)->second);
	ret.push_back(aplt::all_fake_applets.find(aplt::builtinid_kcoach)->second);
	ret.push_back(aplt::all_fake_applets.find(aplt::builtinid_health)->second);
	ret.push_back(aplt::all_fake_applets.find(aplt::builtinid_dcamera)->second);
	// ret.push_back(aplt::all_fake_applets.find(aplt::builtinid_dnn)->second);
	ret.push_back(aplt::all_fake_applets.find(aplt::builtinid_store)->second);


	return ret;
}

void thome::rapplets_did_click_fake_applet(const aplt::tbuildin& applet)
{
	if (applet.id == aplt::builtinid_health) {
		if (!will_enter_landscape_module(base_driver_, aplt::all_fake_applets.find(aplt::builtinid_health)->second.name))  {
			return;
		}
	}
	tdesktop::rapplets_did_click_fake_applet(applet);
}

void thome::app_did_network_changed(bool connected)
{
	if (current_layer_ == ME_LAYER) {
		set_login_layer();
	}
/*
	if (connected && !current_user.update_version.empty()) {
		const version_info new_version(current_user.update_version);
		if (new_version > game_config::version) {
			rtc::Thread::Current()->Post(RTC_FROM_HERE, this, MSG_UPDATE_APP, nullptr);
		}
	}

	if (connected && !village_.valid()) {
		if (net::do_getlist(village_, false)) {
			set_copyright_label();
		}
	}
	set_login_active(mobile_->text_box()->label(), password_->text_box()->label());
*/
}

void thome::app_did_new_events(const std::set<aplt::twkoevent>& events)
{
	VALIDATE(!events.empty(), null_str);

	for (std::set<aplt::twkoevent>::const_reverse_iterator it = events.rbegin(); it != events.rend(); ++ it) {
		const aplt::twkoevent& e = *it;
		// instance->add_aplt_ts_msg_log(logtype_warn, e.devicename, e.ts, e.to_log_msg(), 0, false);

		aplt::tb_api& b_api = aplt::get_b_api();
		// b_api.aplt_add_msg_log(e.ts, e.to_log_msg(), 0, false);
		b_api.aplt_add_msg_log(time(nullptr), e.to_log_msg(), 0, false);
/*
		if (!e.images.empty()) {
			const timage_pair& pair = e.images[0];
			write_file(game_config::preferences_dir + "/1.dat", pair.image.ptr, pair.image.len);
		}
*/
	}
	// pb2::tlog new_log;
	// logs_pb_log_added(events.size(), new_log);

	if (current_layer_ != EVENT_LAYER) {
		tcontrol& item = navigation_report_->item(EVENT_LAYER);
		item.set_icon("misc/event_new.png");
	}
}

bool thome::app_disable_slice() const
{
	if (base_driver_.is_workout_task_ing()) {
		return true;
	}
	return is_busy(); 
}

//
// event layer
//
void thome::did_keepalive_pullrefresh_refresh(ttrack& widget, const SDL_Rect& rect, tgrid& layer)
{
	xmit_keepalive(rect);
/*
	VALIDATE(current_user.valid(), null_str);
	gui2::tprogress_default_slot slot(std::bind(&net::do_filelist, current_user.sessionid, std::ref(network_items_)));
	run_with_progress(slot, null_str, null_str, 0, rect);
*/
}

void thome::reload_log_list(tlistbox& list)
{
	instance->logs_reload_log_list(list, false);
}

void thome::logs_pb_log_added(int count, const pb2::tlog& log)
{
	instance->logs_pb_log_added2(*event_list_, count, log, false);
}

//
// more layer
//

void thome::click_syncapplets(tbutton& widget)
{
	VALIDATE(current_user.valid(), null_str);

	std::vector<std::string> adds;
	adds.push_back("aplt.leagor.blesmart");
	adds.push_back("aplt.leagor.iaccess123");
	// adds.push_back("aplt.leagor.iaccess");
	adds.push_back("aplt.leagor.key");

	std::vector<std::string> removes;
	removes.push_back("aplt.leagor.key123");
	removes.push_back("aplt.leagor.blesmart");

	gui2::tprogress_default_slot slot(std::bind(&net::cswamp_syncappletlist, _1, current_user.sessionid, aplt::app_launcher, std::ref(adds), std::ref(removes), false));
	bool ret = gui2::run_with_progress(slot, null_str, null_str, 1);
	if (!ret) {
		return;
	}
}

void thome::did_startup_from_kcoach_changed(ttoggle_button& widget)
{
	preferences::set_startupfromkcoach(widget.get_value());
}

void thome::click_me_upgrade(tbutton& widget)
{
	VALIDATE(game_config::os == os_windows || game_config::os == os_android, null_str);

	tdisable_idle_lock lock;
	const version_info curr_version = game_config::version;
	const version_info new_version;
	net::upgrade_app(aplt::file_kdesktop_android, curr_version, new_version, NULL, false);
}

void thome::click_me_icon(tbutton& widget)
{
	twidget::tvisible desire_visible = devel_widget_->get_visible() == twidget::VISIBLE? 
		twidget::INVISIBLE: twidget::VISIBLE;
	devel_widget_->set_visible(desire_visible);
}

// === magic section

void thome::app_timer_handler(uint32_t now)
{
	if (current_layer_ == SCAN_LAYER) {
		scan_timer_handler(now);

	} else if (current_layer_ == APPLET_LAYER) {
		// battery info
		refresh_battery_label();
	}
}

void thome::app_OnMessage(rtc::Message* msg)
{
	switch (msg->message_id) {
	case MSG_HOME_POPUP_WIFI_PASSWORD:
		scan_OnMessage(msg);
		break;
	case MSG_LONGPRESS_APPLET:
		rapplets_OnMessage(msg);
		break;
	}
	if (msg->pdata) {
		delete msg->pdata;
		msg->pdata = nullptr;
	}
}

} // namespace gui2

