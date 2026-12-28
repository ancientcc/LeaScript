/* $Id: scroll_label.cpp 52533 2012-01-07 02:35:17Z shadowmaster $ */
/*
   Copyright (C) 2008 - 2012 by Mark de Wever <koraq@xs4all.nl>


   This program is free software; you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation; either version 2 of the License, or
   (at your option) any later version.
   This program is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY.

   See the COPYING file for more details.
*/

#define GETTEXT_DOMAIN "rose-lib"

#include "gui/widgets/chip_group.hpp"

#include "gui/widgets/settings.hpp"
#include "gui/widgets/image.hpp"
#include "gui/widgets/text_box.hpp"
#include "gui/widgets/button.hpp"
#include "gui/widgets/window.hpp"
#include "gui/dialogs/dialog.hpp"

#include "gettext.hpp"
#include "font.hpp"
#include "cairo2.hpp"

using namespace std::placeholders;

namespace gui2 {

void tchip_group::tchip::calc_label_surf()
{
	int font_size = font::SIZE_SMALL;
	const SDL_Color& font_color = sel_? sel_font_color: normal_font_color;

	std::string label2 = utils::truncate_to_max_chars2(label, gui_max_chars, true);
	label_surf = font::get_rendered_text(label2, 0, font_size, font_color);
}

tchip_group::tchip_group(twindow& window, ttrack& widget, int mode, bool show_add_chip_always, bool show_mgr_chip)
	: tbase_tpl_widget(window, widget)
	, widget_(widget)
	, mode_(mode)
	, chip_gap_({(int)(8 * twidget::hdpi_scale), (int)(8 * twidget::hdpi_scale)})
	, manager_chips_msgstr_(_("Manage chips"))
	, finish_editing_msgstr_(_("Finish editing"))
	, normal_font_color_({5, 5, 5, 255})
	, sel_font_color_({255, 255, 255, 255})
	, sel_fill_color_{13 / 255.0, 62 / 255.0, 43 / 255.0, 1.0}
	, chip_gui_max_chars_(12)
	, min_height_(nposm)
	, last_coordinate_(construct_null_coordinate())
	, editable_(false)
	, del_cr_radius_(9 * twidget::hdpi_scale)
	, del_at_rtop_(true)
	, add_chip_(_("+ Add"), false, false, normal_font_color_, sel_font_color_, chip_gui_max_chars_)
	, add_chip_rect_(empty_rect)
	, show_add_chip_always_(show_add_chip_always)
	, mgr_chip_(manager_chips_msgstr_, false, false, normal_font_color_, sel_font_color_, chip_gui_max_chars_)
	, mgr_chip_rect_(empty_rect)
	, show_mgr_chip_(show_mgr_chip)
	, icon_mgr_chip_(nullptr)
	, immediate_draw_pending_(false)
	, chip_sel_changed_pending_(false)
	, report_item_changed_pending_(false)
	, chip_will_erase_pending_(false)
	, chip_clicked_pending_(false)
{
	VALIDATE(mode_ >= 0 && mode_ < mode_count, null_str);
	VALIDATE(chip_gap_.w > cairo::calc_del_cr_extra_height(del_cr_radius_), null_str);
	VALIDATE(chip_gap_.h > cairo::calc_del_cr_extra_height(del_cr_radius_), null_str);

	VALIDATE((int)sizeof(chip_rects_) / sizeof(chip_rects_[0]) == CHIP_GROUP_MAX_CHIPS, null_str);
	for (int at = 0; at < CHIP_GROUP_MAX_CHIPS; at ++) {
		chip_rects_[at] = SDL_Rect{nposm, nposm, nposm, nposm};
	}

	widget.set_did_draw(std::bind(&tchip_group::did_draw_paper, this, _1, _2, _3));
	widget.set_did_left_button_down(std::bind(&tchip_group::did_left_button_down_paper, this, _1, _2));
	widget.set_did_mouse_motion(std::bind(&tchip_group::did_mouse_motion_paper, this, _1, _2, _3));
	widget.set_did_mouse_leave(std::bind(&tchip_group::did_mouse_leave_paper, this, _1, _2, _3));
	widget.connect_signal<event::LONGPRESS>(
			std::bind(
				&tchip_group::signal_handler_longpress_paper
				, this
				, _4, _5)
			, event::tdispatcher::back_child);
	// widget.disable_rose_draw_bg();

	if (widget.get_best_height_2th_str_param_not_empty()) {
		min_height_ = widget.calculate_best_height_2th(window_);
	}

	icon_mgr_chip_ = new cairo::ticon;
}

tchip_group::~tchip_group()
{
	VALIDATE(icon_mgr_chip_ != nullptr, null_str);
	delete icon_mgr_chip_;
}

void tchip_group::set_misc_vars(int chip_gui_max_chars)
{
	// Immediately following the tchip_group::tchip_group() call.

	VALIDATE(chips_.empty(), null_str);
	if (chip_gui_max_chars != nposm) {
		VALIDATE(chip_gui_max_chars > 0, null_str);
		chip_gui_max_chars_ = chip_gui_max_chars;
	}
}

void tchip_group::insert_chip(const std::string& label, bool sel)
{
	VALIDATE(!label.empty(), null_str);
	bool dirty = false;
	if (chip_label_map_.count(label) == 0) {
		chips_.push_back(tchip(label, sel, editable_, normal_font_color_, sel_font_color_, chip_gui_max_chars_));
		chip_label_map_.insert(std::make_pair(label, chips_.size() - 1));
		dirty = true;

	} else {
		int chip_at = chip_label_map_.find(label)->second;
		tchip& chip = chips_[chip_at];
		dirty = chip.set_sel(sel);
	}
	VALIDATE(chip_label_map_.size() == chips_.size(), null_str);

	if (dirty) {
		post_immediate_draw();
	}
}

void tchip_group::erase_chip(int chip_at, bool immediate_draw)
{
	VALIDATE(chip_at >= 0 && chip_at < (int)chips_.size(), null_str);

	const tchip& chip = chips_[chip_at];
	VALIDATE(chip_label_map_.count(chip.label) != 0, null_str);
	chip_label_map_.erase(chip_label_map_.find(chip.label));

	std::vector<tchip>::iterator erase_it = chips_.begin();
	if (chip_at != 0) {
		std::advance(erase_it, chip_at);
	}
	chips_.erase(erase_it);

	VALIDATE(chips_.size() == chip_label_map_.size(), null_str);

	if (immediate_draw) {
		post_immediate_draw();
	}
}

void tchip_group::clear(bool immediate_draw)
{
	if (chips_.empty()) {
		VALIDATE(chip_label_map_.empty(), null_str);
		return;
	}

	chips_.clear();
	chip_label_map_.clear();

	if (immediate_draw) {
		post_immediate_draw();
	}
}

void tchip_group::set_chip_sel(int chip_at, bool sel, bool trigger_did)
{
	VALIDATE(chip_at >= 0 && (int)chip_at < chips_.size(), null_str);
	VALIDATE(mode_ == mode_toggle, null_str);
	tchip& chip = chips_[chip_at];
	if (chip.sel() != sel) {
		chip.set_sel(sel);

		if (mode_ == mode_toggle && trigger_did) {
			post_chip_sel_changed(chip_at);
		}
		post_immediate_draw();
	}
}

void tchip_group::set_chips_sel(bool sel)
{
	VALIDATE(mode_ == mode_toggle, null_str);
	bool has_changed = false;
	int NUM = chips_.size();
	for (int at = 0; at < NUM; at ++) {
		tchip& chip = chips_[at];
		if (chip.sel() != sel) {
			chip.set_sel(sel);
			has_changed = true;
		}
	}

	if (has_changed) {
		post_immediate_draw();
	}
}

void tchip_group::set_chip_label(int chip_at, const std::string& new_label)
{
	VALIDATE(chip_at >= 0 && (int)chip_at < chips_.size(), null_str);
	VALIDATE(!new_label.empty(), null_str);
	VALIDATE(chip_label_map_.count(new_label) == 0, "use swap_chip(...)");

	tchip& chip = chips_[chip_at];

	if (chip.label != new_label) {
		std::map<std::string, int>::iterator hit_it = chip_label_map_.find(chip.label);
		VALIDATE(hit_it != chip_label_map_.end(), null_str);
		chip_label_map_.erase(hit_it);
		chip_label_map_.insert(std::make_pair(new_label, chip_at));

		chip.set_label(new_label);
		post_immediate_draw();
	}
	VALIDATE(chip_label_map_.size() == chips_.size(), null_str);
}

void tchip_group::swap_chip(int at1, int at2)
{
	VALIDATE(at1 >= 0 && (int)at1 < chips_.size(), null_str);
	VALIDATE(at2 >= 0 && (int)at2 < chips_.size(), null_str);

	std::map<std::string, int>::iterator hit_it = chip_label_map_.find(chips_[at1].label);
	VALIDATE(hit_it != chip_label_map_.end(), null_str);
	hit_it->second = at2;

	hit_it = chip_label_map_.find(chips_[at2].label);
	VALIDATE(hit_it != chip_label_map_.end(), null_str);
	hit_it->second = at1;

	std::iter_swap(chips_.begin() + at1, chips_.begin() + at2);

	VALIDATE(chip_label_map_.size() == chips_.size(), null_str);
	VALIDATE(chip_label_map_.find(chips_[at1].label)->second == at1, null_str);
	VALIDATE(chip_label_map_.find(chips_[at2].label)->second == at2, null_str);

	post_immediate_draw();
}

const tchip_group::tchip& tchip_group::get_chip(int chip_at) const
{
	VALIDATE(chip_at >= 0 && (int)chip_at < chips_.size(), null_str);
	return chips_[chip_at];
}

const SDL_Rect& tchip_group::get_chip_rect(int chip_at) const
{
	if (chip_at == add_chip_at) {
		return add_chip_rect_;
	} else if (chip_at == mgr_chip_at) {
		return mgr_chip_rect_;
	}

	VALIDATE(chip_at >= 0 && chip_at < chips_.size(), null_str);
	return chip_rects_[chip_at];
}

void tchip_group::report_select_item(int chip_at)
{
	// if @from_app is true, will throw exception.
	report_select_item_internal(chip_at, false);
}

void tchip_group::report_select_item_internal(int chip_at, bool from_app)
{
	// if @from_app is true, will throw exception.
	VALIDATE(!from_app, null_str);

	VALIDATE(mode_ == mode_report, null_str);
	VALIDATE(chip_at >= 0 && chip_at < (int)chips_.size(), null_str);
	tchip& chip = chips_[chip_at];

	VALIDATE(!chip.sel(), null_str);

	chip.set_sel(true);
	for (int at = 0; at < (int)chips_.size(); at ++) {
		if (at != chip_at) {
			tchip& that = chips_[at];
			if (that.sel()) {
				that.set_sel(false);
			}
		}
	}

	if (from_app) {
		VALIDATE(false, null_str);
		VALIDATE(!report_item_changed_pending_, null_str);
		report_item_changed_pending_ = true;
		do_report_item_changed(chip_at);

	} else {
		post_immediate_draw();
		post_report_item_changed(chip_at);
	}
}

void tchip_group::report_erase_item(int chip_at)
{
	VALIDATE(mode_ == mode_report, null_str);
	VALIDATE(chip_at >= 0 && chip_at < (int)chips_.size(), null_str);
	tchip& chip = chips_[chip_at];

	bool trigger_item_changed = chip.sel() && chips_.size() > 1;

	erase_chip(chip_at, true);
	if (trigger_item_changed) {
		if (chip_at == (int)chips_.size()) {
			chip_at --;
		}
		report_select_item_internal(chip_at, false);
	}
}

void tchip_group::enter_or_exit_editable(bool enter)
{
	VALIDATE_IN_MAIN_THREAD();
	
	if (enter) {
		VALIDATE(!editable_, null_str);
		editable_ = true;
		mgr_chip_.label = finish_editing_msgstr_;

	} else {
		VALIDATE(editable_, null_str);
		editable_ = false;
		mgr_chip_.label = manager_chips_msgstr_;
	}
	mgr_chip_.calc_label_surf();

	int chip_count = chips_.size();
	for (int at = 0; at < chip_count; at ++) {
		tchip& chip = chips_[at];
		chip.set_sel(chip.sel());
	}

	post_immediate_draw();
}

void tchip_group::post_immediate_draw()
{
	VALIDATE_IN_MAIN_THREAD();

	if (!window_.layouted()) {
		return;
	}

	bool has_not_visible = false;
	twidget* tmp = &widget_;
	while (tmp != &window_) {
		if (tmp->get_visible() != twidget::VISIBLE) {
			return;
		}
		tmp = tmp->parent();
	}

	if (!immediate_draw_pending_) {
		tdialog::tmsg_data_chip_group_immediate_draw* pdata = new tdialog::tmsg_data_chip_group_immediate_draw(window_, *this);
			rtc::Thread::Current()->Post(RTC_FROM_HERE, widget_.dialog(), tdialog::POST_MSG_CHIP_GROUP_IMMEDIATE_DRAW, pdata);
		immediate_draw_pending_ = true;
	}
}

void tchip_group::do_immediate_draw()
{
	VALIDATE(immediate_draw_pending_, null_str);
	immediate_draw_pending_ = false;

	widget_.immediate_draw();
}

void tchip_group::do_chip_clicked(int chip_at)
{
	if (chip_at != add_chip_at) {
		VALIDATE(chip_at >= 0 && chip_at < (int)chips_.size(), null_str);
	}

	const tchip& chip = chip_at == add_chip_at? add_chip_: chips_[chip_at];

	VALIDATE(chip_clicked_pending_, null_str);
	chip_clicked_pending_ = false;

	if (did_chip_clicked_ != NULL) {
		did_chip_clicked_(*this, chip, chip_at);
	}
}

void tchip_group::post_chip_clicked(int chip_at)
{
	VALIDATE_IN_MAIN_THREAD();

	if (chip_at != add_chip_at) {
		VALIDATE(chip_at >= 0 && chip_at < (int)chips_.size(), null_str);
	}
	if (did_chip_clicked_ == NULL) {
		return;
	}

	if (!chip_clicked_pending_) {
		tdialog::tmsg_data_chip_group_chip_clicked* pdata = new tdialog::tmsg_data_chip_group_chip_clicked(*this, chip_at);
			rtc::Thread::Current()->Post(RTC_FROM_HERE, widget_.dialog(), tdialog::POST_MSG_CHIP_GROUP_CHIP_CLICKED, pdata);
		chip_clicked_pending_ = true;
	}
}

void tchip_group::do_chip_sel_changed(int chip_at)
{
	VALIDATE(chip_at >= 0 && chip_at < (int)chips_.size(), null_str);

	VALIDATE(chip_sel_changed_pending_, null_str);
	chip_sel_changed_pending_ = false;

	const tchip& chip = chips_[chip_at];
	if (did_chip_sel_changed_ != NULL) {
		did_chip_sel_changed_(*this, chip, chip_at);
	}
}

void tchip_group::post_chip_sel_changed(int chip_at)
{
	VALIDATE_IN_MAIN_THREAD();

	VALIDATE(chip_at >= 0 && chip_at < (int)chips_.size(), null_str);

	if (did_chip_sel_changed_ == NULL) {
		return;
	}
	if (!chip_sel_changed_pending_) {
		tdialog::tmsg_data_chip_group_chip_sel_changed* pdata = new tdialog::tmsg_data_chip_group_chip_sel_changed(*this, chip_at);
			rtc::Thread::Current()->Post(RTC_FROM_HERE, widget_.dialog(), tdialog::POST_MSG_CHIP_GROUP_CHIP_SEL_CHANGED, pdata);
		chip_sel_changed_pending_ = true;
	}
}

void tchip_group::do_report_item_changed(int chip_at)
{
	VALIDATE(chip_at >= 0 && chip_at < (int)chips_.size(), null_str);

	VALIDATE(report_item_changed_pending_, null_str);
	report_item_changed_pending_ = false;

	const tchip& chip = chips_[chip_at];
	if (did_report_item_changed_ != NULL) {
		did_report_item_changed_(*this, chip, chip_at);
	}
}

void tchip_group::post_report_item_changed(int chip_at)
{
	VALIDATE_IN_MAIN_THREAD();

	VALIDATE(chip_at >= 0 && chip_at < (int)chips_.size(), null_str);

	if (did_report_item_changed_ == NULL) {
		return;
	}
	if (!report_item_changed_pending_) {
		tdialog::tmsg_data_chip_group_report_item_changed* pdata = new tdialog::tmsg_data_chip_group_report_item_changed(*this, chip_at);
			rtc::Thread::Current()->Post(RTC_FROM_HERE, widget_.dialog(), tdialog::POST_MSG_CHIP_GROUP_REPORT_ITEM_CHANGED, pdata);
		report_item_changed_pending_ = true;
	}
}

void tchip_group::do_chip_will_erase(int chip_at)
{
	VALIDATE(chip_at >= 0 && chip_at < (int)chips_.size(), null_str);

	VALIDATE(chip_will_erase_pending_, null_str);
	chip_will_erase_pending_ = false;

	bool erase = true;
	const tchip& chip = chips_[chip_at];
	if (did_chip_will_erase_ != NULL) {
		erase = did_chip_will_erase_(*this, chip, chip_at);
	}
	if (erase) {
		erase_chip(chip_at, true);
	}
}

void tchip_group::post_chip_will_erase(int chip_at)
{
	VALIDATE_IN_MAIN_THREAD();

	VALIDATE(chip_at >= 0 && chip_at < (int)chips_.size(), null_str);

	if (did_chip_will_erase_ == NULL) {
		erase_chip(chip_at, true);
		return;
	}
	if (!chip_will_erase_pending_) {
		tdialog::tmsg_data_chip_group_chip_will_erase* pdata = new tdialog::tmsg_data_chip_group_chip_will_erase(*this, chip_at);
			rtc::Thread::Current()->Post(RTC_FROM_HERE, widget_.dialog(), tdialog::POST_MSG_CHIP_GROUP_CHIP_WILL_ERASE, pdata);
		chip_will_erase_pending_ = true;
	}
}

SDL_Size tchip_group::render_chips(SDL_Renderer* renderer, const SDL_Rect& widget_rect)
{
	const SDL_Size original_rounded_margin{(int)(twidget::hdpi_scale * 12), (int)(twidget::hdpi_scale * 4)};
	cairo::ticon* icon = nullptr;
	double radius = 20;
	const int min_chip_width = 38 * twidget::hdpi_scale; // 36
	const int min_chip_height = 34 * twidget::hdpi_scale; // 34
	const int min_chip_width_editable = min_chip_width + cairo::calc_del_cr_extra_height(del_cr_radius_);
	const int min_chip_height_editable = min_chip_height + cairo::calc_del_cr_extra_height(del_cr_radius_);

	const int NUM = chips_.size();
	int NUM2 = NUM;
	int add_chip_at2 = nposm;
	if (editable_ || show_add_chip_always_) {
		add_chip_at2 = NUM2;
		NUM2 ++;
	}
	int mgr_chip_at2 = nposm;
	if (show_mgr_chip_) {
		mgr_chip_at2 = NUM2;
		NUM2 ++;
	}

	double s = mgr_chip_.label_surf->h * 2 / 4;
	int padding = 2 * twidget::hdpi_scale;
	if (icon_mgr_chip_->shape_type == nposm) {
		surface surf = image::get_image("misc/settings.png");
		surf = scale_surface(surf, s, s);
		icon_mgr_chip_->set_surf(surf, padding);
	}

	cairo::ticon icon_mgr_chip_editable;
	SDL_DColor icon_color = SDL_DColor{0.0, 0.0, 1.0, 1.0};
	if (editable_) {
		// 0x4CAF50
		icon_color = font::SDL_Color_to_SDL_DColor(font::SUCCESS_COLOR);
		icon_mgr_chip_editable.set_cairo_shape(cairo::shapetype_circle_solid, icon_color, SDL_DSize{s, s}, 0, padding);
	}
	cairo::ticon& icon_mgr_chip = editable_? icon_mgr_chip_editable: *icon_mgr_chip_;

	int top_gap_h = cairo::calc_del_cr_extra_height(del_cr_radius_);
	// int chip_gap_w = chip_gap_.w;
	int chip_gap_h = chip_gap_.h;
	if (editable_) {
		top_gap_h = 0;
		// chip_gap_w = chip_gap_.w - cairo::calc_del_cr_extra_height(del_cr_radius_);
		chip_gap_h = chip_gap_.h - cairo::calc_del_cr_extra_height(del_cr_radius_);
	}

	SDL_Rect dstrect = {widget_rect.x, widget_rect.y, nposm, nposm};
	SDL_Point chip_offset = {0, top_gap_h};
	int max_line_height = 0;

	for (int at = 0; at < NUM2; at ++) {
		const bool is_add_chip = at == add_chip_at2;
		const bool is_mgr_chip = at == mgr_chip_at2;
		const tchip& chip = is_add_chip? add_chip_: (is_mgr_chip? mgr_chip_: chips_[at]);
		bool chip_sel = chip.sel();

		VALIDATE(chip.label_surf.get() != nullptr, null_str);

		const SDL_DColor no_color{240 / 255.0, 242 / 255.0, 245 / 255.0, 1.0};
		const SDL_DColor white_color{255 / 255.0, 255 / 255.0, 255 / 255.0, 1.0};
		// const SDL_DColor black_color{128 / 255.0, 128 / 255.0, 128 / 255.0, 1.0};

		const SDL_DColor& fill_color = is_add_chip? white_color: (chip_sel? sel_fill_color_: no_color);
		const SDL_DColor& line_color = chip_sel? sel_fill_color_: no_color;
		// const SDL_DColor& line_color = chip_sel? sel_fill_color_: black_color;
		double line_width = 1.5; // 1.5

		SDL_Size rounded_margin = original_rounded_margin;
		int cr_radius = nposm;
		if (editable_ && !is_add_chip && !is_mgr_chip) {
			// if (mode_ != mode_report || chip.sel()) {
				// when report mode, allow delete only 'sel_ == true'.
				cr_radius = del_cr_radius_;
			// }
		}

		int chip_gap_w = chip_gap_.w;
		if (cr_radius != nposm) {
			chip_gap_w = chip_gap_.w - cairo::calc_del_cr_extra_height(del_cr_radius_);
		}

		if (!is_mgr_chip) {
			icon = nullptr;
		} else {
			icon = &icon_mgr_chip;
		}
		bool at_rtop = del_at_rtop_;
		SDL_Size chip_size = cairo::get_rounded_rectangle_bg_size_for_text_surf(chip.label_surf, 
			rounded_margin, icon, cr_radius, at_rtop);
		int min_chip_width2 = cr_radius == nposm? min_chip_width: min_chip_width_editable;
		if (chip_size.w < min_chip_width2) {
			rounded_margin.w += (min_chip_width2 - chip_size.w) / 2;
		}
		int min_chip_height2 = cr_radius == nposm? min_chip_height: min_chip_height_editable;
		if (chip_size.h < min_chip_height2) {
			rounded_margin.h += (min_chip_height2 - chip_size.h) / 2;
		}

		surface surf = cairo::draw_rounded_rectangle_for_text_surf(chip.label_surf, rounded_margin, 
			icon, fill_color, line_color, line_width, radius,
			true, true, true, true, cr_radius, at_rtop);

		if (chip_offset.x + chip_gap_w + surf->w > widget_rect.w) {
			chip_offset.x = 0;
			chip_offset.y += max_line_height + chip_gap_h;
		}

		dstrect = SDL_Rect{widget_rect.x + chip_offset.x, widget_rect.y + chip_offset.y, surf->w, surf->h};
		if (is_add_chip || is_mgr_chip) {
			if (editable_ && dstrect.h < max_line_height) {
				dstrect.y += cairo::calc_del_cr_extra_height(del_cr_radius_);
			}
			if (is_add_chip) {
				add_chip_rect_ = dstrect;
			} else {
				mgr_chip_rect_ = dstrect;
			}
		} else {
			chip_rects_[at] = dstrect;
		}
		render_surface(renderer, surf, NULL, &dstrect);

		chip_offset.x += chip_gap_w + surf->w;
		if (surf->h > max_line_height) {
			max_line_height = surf->h;
		}
	}
	if (NUM < CHIP_GROUP_MAX_CHIPS) {
		chip_rects_[NUM] = SDL_Rect{nposm, nposm, nposm, nposm};
	}

	// SDL_Log("%u tchip_group::did_draw_paper called, id: %s, chip_count: %i", SDL_GetTicks(), widget_.id().c_str(), (int)chips_.size());

	int desire_height = 0;
	if (!chips_.empty()) {
		desire_height = chip_offset.y + max_line_height + chip_gap_h;
	}
	return SDL_Size{widget_rect.w, desire_height};
}

void tchip_group::did_draw_paper(gui2::ttrack& widget, const SDL_Rect& widget_rect, const bool bg_drawn)
{
	SDL_Renderer* renderer = get_renderer();

	if (!bg_drawn) {
		SDL_RenderCopy(renderer, widget.background_texture().get(), NULL, &widget_rect);
	}

	const SDL_Size desire_size = render_chips(renderer, widget_rect);
	int desire_h = desire_size.h;
	if (min_height_ != nposm) {
		VALIDATE(widget_rect.h >= min_height_, null_str);
		if (desire_h < min_height_) {
			desire_h = min_height_;
		}
	}

	int diff = SDL_abs(widget_rect.h - desire_h);
	int threshold = 4 * twidget::hdpi_scale;

	if (diff > threshold) {
		widget.set_best_size_1th(nposm, widget.get_width_is_max(), desire_h, widget.get_height_is_max());
	}
}

void tchip_group::did_left_button_down_paper(gui2::ttrack& widget, const tpoint& coordinate)
{
	last_coordinate_ = coordinate;
}

void tchip_group::did_mouse_motion_paper(gui2::ttrack& widget, const tpoint& first, const tpoint& last)
{
	if (is_null_coordinate(first)) {
		return;
	}

	last_coordinate_ = last;
}

void tchip_group::did_mouse_leave_paper(gui2::ttrack& widget, const tpoint& first, const tpoint& last)
{
	if (is_null_coordinate(last)) {
		return;
	}

	const int NUM = chips_.size();
	int NUM2 = NUM;
	int add_chip_at2 = nposm;
	if (editable_ || show_add_chip_always_) {
		add_chip_at2 = NUM2;
		NUM2 ++;
	}
	int mgr_chip_at2 = nposm;
	if (show_mgr_chip_) {
		mgr_chip_at2 = NUM2;
		NUM2 ++;
	}
	for (int at = 0; at < NUM2; at ++) {
		const bool is_add_chip = at == add_chip_at2;
		const bool is_mgr_chip = at == mgr_chip_at2;
		const tchip& chip = is_add_chip? add_chip_: (is_mgr_chip? mgr_chip_: chips_[at]);
		const SDL_Rect& chip_rect = is_add_chip? add_chip_rect_: (is_mgr_chip? mgr_chip_rect_: chip_rects_[at]);

		if (point_in_rect(first.x, first.y, chip_rect) && point_in_rect(last.x, last.y, chip_rect)) {
			if (is_mgr_chip) {
				enter_or_exit_editable(!editable_);

			} else if (is_add_chip) {
				post_chip_clicked(add_chip_at);

			} else if (editable_) {
				SDL_Rect del_rect = {0, chip_rect.y, del_cr_radius_ * 2, del_cr_radius_ * 2};
				del_rect.x = chip_rect.x + chip_rect.w - del_rect.w;

				if (point_in_rect(first.x, first.y, del_rect) && point_in_rect(last.x, last.y, del_rect)) {
					const std::string label = chips_[at].label;
					post_chip_will_erase(at);
				}

			} else if (mode_ == mode_toggle) {
				VALIDATE(!is_add_chip, null_str);
				tchip& chip = chips_[at];
				bool changed = chip.set_sel(!chip.sel());
				VALIDATE(changed, null_str);
				post_immediate_draw();
				post_chip_sel_changed(at);

			} else if (mode_ == mode_button) {
				VALIDATE(!is_add_chip, null_str);
				post_chip_clicked(at);

			} else if (mode_ == mode_report) {
				VALIDATE(!is_add_chip, null_str);
				tchip& chip = chips_[at];
				if (!chip.sel()) {
					report_select_item_internal(at, false);
				}
			}

			// texture& tex = widget_.background_texture();
			// imwrite(tex, "1.png");
			break;
		}
	}
}

void tchip_group::signal_handler_longpress_paper(bool& halt, const tpoint& coordinate)
{
	halt = true;
/*
	std::pair<const aplt::tbase_scene*, int> curr_scene = b_api_.aplt_curr_base_scene();
	bool scene_tasking = curr_scene.first != nullptr;
	if (!vlog_mode_) {
		if (scene_tasking) {
			change_vlog_mode(true);

		} else {
			SDL_Log("receive longpress event, but not in scene tasking, do nothing.");
		}

	} else {
		change_vlog_mode(false);
	}
*/
}

void tcgfield::update_not_empty_undo_label() const
{
	VALIDATE(!undo_labels.empty(), null_str);

	std::string label = utils::truncate_to_max_chars2(undo_labels.back(), 4, true);
	undo_widget->set_label(ht::generate_format(label, font::BAD_COLOR));
}

void tcgfield::push_undo_label(const std::string& label)
{
	VALIDATE(!label.empty(), null_str);
	undo_labels.push_back(label);
	update_not_empty_undo_label();
	undo_widget->set_active(true);
}

void tcgfield::clear_undo_labels()
{
	undo_labels.clear();
	undo_widget->set_label(_("Undo"));
	undo_widget->set_active(false);
}

} // namespace gui2

