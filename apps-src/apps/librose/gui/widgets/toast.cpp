/* $Id$ */
/*
   Copyright (C) 2011 Sergey Popov <loonycyborg@gmail.com>


   This program is free software; you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation; either version 2 of the License, or
   (at your option) any later version.
   This program is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY.

   See the COPYING file for more details.
*/

#define GETTEXT_DOMAIN "rose-lib"

#include "gui/widgets/toast.hpp"

#include "gettext.hpp"
#include "formula_string_utils.hpp"
#include "gui/widgets/button.hpp"
#include "gui/widgets/label.hpp"
#include "gui/widgets/track.hpp"
#include "gui/widgets/settings.hpp"
#include "gui/widgets/window.hpp"
#include "gui/dialogs/message.hpp"
#include "base_instance.hpp"
#include "cairo2.hpp"

using namespace std::placeholders;

#include "font.hpp"

namespace gui2 {


ttoast* ttoast::top_instance = nullptr;

//
// ttoast
//
ttoast::ttoast(twindow& window)
	: window_(window)
	, float_track_(window.float_toast_track())
	, widget_(*static_cast<ttrack*>(float_track_.widget.get()))
	, slot_(new ttoast_default_slot())
	, threshold_ms_(nposm)
	, timer_interval_(100)
	, started_(false)
	, start_ticks_(0)
	, track_direct_rect_(empty_rect)
	, last_frameTexture_size_(SDL_Point{nposm, nposm})
{
	VALIDATE(!float_track_.is_visible(), null_str);
	widget_.set_did_draw(std::bind(&ttoast::did_draw_bar, this, _1, _2, _3));
}

ttoast::~ttoast()
{
	VALIDATE(!is_started(), null_str);
	VALIDATE(slot_ != nullptr, null_str);
	delete slot_;
	slot_ = nullptr;
}

void ttoast::pre_show()
{
	VALIDATE(!started_, null_str);

	// Although float_track is currently not visible, it is also necessary to prepare toast_. 
	// Like when set_message/set_percentage, required that toast_ must be nullptr.

	VALIDATE(percentage_ >= PROGRESS_MIN_PERCENTAGE && percentage_ <= PROGRESS_MAX_PERCENTAGE, null_str);

	ttrack& track = widget_;
	set_track_rect();

	// if set need_layut to true, old dirty background may appear after be invisible.
	// reference to "canvas = widget.get_canvas_tex();" in twindow::draw_float_widgets().
	float_track_.need_layout = true;
/*
	track.set_did_left_button_down(std::bind(&ttoast::did_left_button_down, this, _1, _2));
	track.set_did_mouse_motion(std::bind(&ttoast::did_mouse_motion_paper, this, _1, _2, _3));
	track.set_did_mouse_leave(std::bind(&ttoast::did_mouse_leave_paper, this, _1, _2, _3));
*/
}

void ttoast::post_show()
{
	if (is_started()) {
		stop();
	}
}

void ttoast::set_slot(tslot& slot)
{
	VALIDATE(slot_ != nullptr, null_str);
	delete slot_;

	slot_ = &slot;
}

void ttoast::start(const SDL_Point& click_point, int ts_type, const std::string& msg, int threshold_ms, const SDL_Rect& _rect)
{
	VALIDATE(ts_type == nposm || (ts_type >= 0 && ts_type < ts_type_count), null_str);
	VALIDATE(_rect.x == nposm && _rect.y == nposm && _rect.w == nposm && _rect.h == nposm, null_str);

	if (started_) {
		stop();
	}

	VALIDATE(!started_, null_str);
	VALIDATE(!is_visible(), null_str);
	VALIDATE(!timer_.valid(), null_str);

	VALIDATE(ttoast::top_instance == nullptr, "only allows a maximum of one toast-widget");
	ttoast::top_instance = this;

	click_point_pct_.x = click_point.x != nposm? click_point.x * 100 / gui2::settings::screen_width: nposm;
	click_point_pct_.y = click_point.y != nposm? click_point.y * 100 / gui2::settings::screen_height: nposm;

	std::string title;
	slot_->set_title(title);
	ts_type_ = ts_type;
	msg_ = msg;

	threshold_ms_ = threshold_ms;
	track_direct_rect_ = _rect;
	percentage_ = PROGRESS_MIN_PERCENTAGE;
	start_ticks_ = SDL_GetTicks();

	pre_show();
	started_ = true;

	VALIDATE(timer_interval_ != 0, null_str);
	timer_.reset(timer_interval_, window_, std::bind(&ttoast::timer_handler, this));
	
	set_visible(true);
}

void ttoast::stop()
{
	VALIDATE(started_, null_str);
	VALIDATE(is_visible(), null_str);

	bool terminating = instance->terminating();
	if (!terminating) {
		VALIDATE(timer_.valid(), null_str);
	}

	VALIDATE(ttoast::top_instance == this, null_str);
	ttoast::top_instance = nullptr;

	started_ = false;

	if (!terminating) {
		timer_.reset();
		set_visible(false);
	}
}

void ttoast::did_left_button_down(ttrack& widget, const tpoint& coordinate)
{
/*
	VALIDATE(!maybe_cancel_, null_str);
	if (!slot_->has_cancel()) {
		return;
	}
	
	const SDL_Rect rect = slot_->get_cancel_rect(widget.get_rect());
	if (point_in_rect(coordinate.x, coordinate.y, rect)) {
		maybe_cancel_ = true;
	}
*/
}

void ttoast::did_mouse_motion_paper(ttrack& widget, const tpoint& first, const tpoint& last)
{
/*
	if (is_null_coordinate(first)) {
		return;
	}
	if (maybe_cancel_) {
		const SDL_Rect rect = slot_->get_cancel_rect(widget.get_rect());
		maybe_cancel_ = point_in_rect(last.x, last.y, rect);

		if (maybe_cancel_) {
			SDL_Point delta{last.x - first.x, last.y - first.y};
			const int threshold = 3 * twidget::hdpi_scale; // moving_bar_->size / 4
			maybe_cancel_ = posix_abs(delta.x) <= threshold && posix_abs(delta.y) <= threshold;
		}
	}
*/
}

void ttoast::did_mouse_leave_paper(ttrack& widget, const tpoint& first, const tpoint& last)
{
/*
	const bool cancel = maybe_cancel_;
	maybe_cancel_ = false;
	if (is_null_coordinate(last)) {
		return;
	}

	if (!require_cancel_) {
		if (cancel) {
			cancel_task();
		}
	}
*/
}

void ttoast::did_draw_bar(ttrack& widget, const SDL_Rect& widget_rect, const bool bg_drawn)
{
	if (window_.get_visible() != twidget::VISIBLE) {
		return;
	}

	SDL_Renderer* renderer = get_renderer();
	slot_->did_draw_bar(widget, widget_rect, start_ticks_, ts_type_, msg_, percentage_);
}

void ttoast::timer_handler()
{
	VALIDATE(started_, null_str);
	if ((int)(SDL_GetTicks() - start_ticks_) >= threshold_ms_) {
		stop();
		return;
	}

	/* if (!require_cancel_ && ::instance->terminating()) {
		cancel_task();

	} else */ if (float_track_.is_visible() && (last_frameTexture_size_.x != gui2::settings::screen_width || last_frameTexture_size_.y != gui2::settings::screen_height)) {
		set_track_rect();
	}

	widget_.timer_handler();
}

void ttoast::set_percentage(int percentage)
{
	if (percentage < PROGRESS_MIN_PERCENTAGE) {
		percentage = PROGRESS_MIN_PERCENTAGE;
	} else if (percentage > PROGRESS_MAX_PERCENTAGE) {
		percentage = PROGRESS_MAX_PERCENTAGE;
	}

	if (percentage == percentage_) {
		return;
	}

	percentage_ = percentage;

	if (widget_.get_visible() == twidget::VISIBLE) {
		widget_.immediate_draw();
	}
/*
	if (changed) {
		timer_handler(false);
		absolute_draw_float_widgets();
	}
*/
}

void ttoast::set_message(const std::string& msg)
{
	bool changed = false;

	if (msg == msg_) {
		return;
	}

	msg_ = msg;

	if (widget_.get_visible() == twidget::VISIBLE) {
		widget_.immediate_draw();
	}

/*
	if (changed) {
		timer_handler(false);
		absolute_draw_float_widgets();
	}
*/
}

bool ttoast::is_visible() const
{
	return float_track_.is_visible();
}

void ttoast::set_visible(bool visible)
{
	if (visible) {
		VALIDATE(!float_track_.is_visible(), null_str);
	} else {
		VALIDATE(float_track_.is_visible(), null_str);
	}

	// window_.release_mouse_focus();

	float_track_.set_visible(visible);
	absolute_draw_float_widgets();
}

void ttoast::set_track_rect()
{
	const SDL_Rect track_rect = slot_->adjust_rect(click_point_pct_, msg_, track_direct_rect_);

	ttrack& track = widget_;
	float_track_.set_ref_widget(&window_, tpoint(track_rect.x, track_rect.y));
	track.set_layout_size(tpoint(track_rect.w, track_rect.h));
	last_frameTexture_size_.x = frameTexture_width();
	last_frameTexture_size_.y = frameTexture_height();
}

ttoast_default_slot::ttoast_default_slot(int align)
	: /* board_size(cfg_2_os_size(8))
	, font_size(font::SIZE_DEFAULT)
	, title_bottom_gap_height(cfg_2_os_size(8))
	, */ rounded_margin_{(int)(twidget::hdpi_scale * 12), (int)(twidget::hdpi_scale * 8)}
	, radius_(16 * gui2::twidget::hdpi_scale)
/*
	, blue_(0)
	, increase_(false)
	, align_(align != nposm? align: tgrid::HORIZONTAL_ALIGN_CENTER)
	, title_text_height_(nposm)
*/
{
	VALIDATE(align == nposm, null_str);
	// VALIDATE(align_ == tgrid::HORIZONTAL_ALIGN_CENTER || align_ == tgrid::HORIZONTAL_ALIGN_LEFT || align_ == tgrid::HORIZONTAL_ALIGN_RIGHT, null_str);
}

int ttoast_default_slot::calc_maximum_width() const
{
	return gui2::settings::screen_width - 2 * rounded_margin_.w - 8 * twidget::hdpi_scale;
}

SDL_Rect ttoast_default_slot::adjust_rect(const SDL_Point& click_point_pct, const std::string& msg, const SDL_Rect& rect)
{	
	bool on_bottom = true;
	if (click_point_pct.y != nposm) {
		// if (click_point.y * 100 / gui2::settings::screen_height > 70) {
		if (click_point_pct.y > 70) {
			on_bottom = false;
		}
	}

	cairo::ticon* icon = nullptr;
	int cr_radius = nposm;
	bool at_rtop = false;

	surface msg_surf = font::get_rendered_text(msg, calc_maximum_width(), font::SIZE_DEFAULT); 

	SDL_Size s = cairo::get_rounded_rectangle_bg_size_for_text_surf(msg_surf, rounded_margin_, 
		icon, cr_radius, at_rtop);

	SDL_Rect result{0, 0, s.w, s.h};
	result.x = (gui2::settings::screen_width - result.w) / 2;
	if (on_bottom) {
		result.y = (int)(gui2::settings::screen_height * 0.9) - result.h;

	} else {
		result.y = (gui2::settings::screen_height - result.h) / 2;
	}
	return result;
}

/*
SDL_Rect ttoast_default_slot::get_cancel_rect(const SDL_Rect& widget_rect) const
{
	VALIDATE(has_cancel(), null_str);

	SDL_Rect progress_rect = widget_rect;

	if (!title_.empty()) {
		progress_rect.x += board_size;
		progress_rect.w -= 2 * board_size;

		const int title_full_height = board_size + title_text_height_ + title_bottom_gap_height;
		progress_rect.y += title_full_height;
		progress_rect.h -= title_full_height + board_size;
	}
	progress_rect.w = progress_rect.w - progress_rect.h;

	SDL_Rect cancel_rect = progress_rect;
	cancel_rect.x += cancel_rect.w;
	cancel_rect.w = cancel_rect.h;

	return cancel_rect;
}
*/

void ttoast_default_slot::did_draw_bar(ttrack& widget, const SDL_Rect& widget_rect, 
	uint32_t start_ticks, int ts_type, const std::string& msg, int percentage)
{
	SDL_Renderer* renderer = get_renderer();

	const SDL_DColor fill_color{0, 0, 0, 0.8};
	// const SDL_DColor& line_color = {0, 0, 0, 0};
	// double line_width = float_nposm;
	const SDL_DColor line_color{0, 0, 0, 0};
	double line_width = 1.5;

	cairo::ticon* icon = nullptr;
	int cr_radius = nposm;
	bool at_rtop = false;

	surface msg_surf = font::get_rendered_text(msg, calc_maximum_width(), font::SIZE_DEFAULT, font::BIGMAP_COLOR); 
	surface surf = cairo::draw_rounded_rectangle_for_text_surf(msg_surf, rounded_margin_, 
		icon, fill_color, line_color, line_width, radius_,
		true, true, true, true, cr_radius, at_rtop);

	SDL_Rect dstrect = widget_rect;
	render_surface(renderer, surf, nullptr, &dstrect);

/*
	// render_rect(renderer, widget_rect, 0x80ffffff);
	render_rect(renderer, widget_rect, 0xffffffff);

	if (!title_.empty()) {
		render_rect_frame(renderer, widget_rect, 0x801883d7, 1);
		if (title_tex_.get() == nullptr) {
			surface surf = font::get_rendered_text(title_, 0, font_size, uint32_to_color(0xff000000));
			title_tex_ = SDL_CreateTextureFromSurface2(renderer, surf);
		}
	}
	if (title_tex_.get() != nullptr) {
		int width2, height2;
		SDL_QueryTexture(title_tex_.get(), NULL, NULL, &width2, &height2);
		VALIDATE(title_text_height_ == height2, null_str);
		SDL_Rect rect = ::create_rect(widget_rect.x + board_size, widget_rect.y + board_size, width2, height2);
		SDL_RenderCopy(renderer, title_tex_.get(), nullptr, &rect);
	}

	SDL_Rect progress_rect = widget_rect;
	if (!title_.empty()) {
		progress_rect.x += board_size;
		progress_rect.w -= 2 * board_size;

		const int title_full_height = board_size + title_text_height_ + title_bottom_gap_height;
		progress_rect.y += title_full_height;
		progress_rect.h -= title_full_height + board_size;
	}

	if (has_cancel()) {
		progress_rect.w = progress_rect.w - progress_rect.h;
	}

	render_rect_frame(renderer, progress_rect, 0x8000ff00, 2);

	if (percentage != PROGRESS_MAX_PERCENTAGE) {
		render_rect(renderer, SDL_Rect{progress_rect.x, progress_rect.y, progress_rect.w * percentage / 100, progress_rect.h}, 0xff00ff00);
	} else {
		if (increase_) {
			blue_ += 2;
		} else {
			blue_ -= 2;
		}
		if (blue_ < 0xb0) {
			increase_ = true;
			blue_ = 0xc0;

		} else if (blue_ > 0xff) {
			increase_ = false;
			blue_ = 0xff;
		}

		const uint32_t color = 0xff000000 | ((blue_ & 0xff) << 8);
		render_rect(renderer, SDL_Rect{progress_rect.x, progress_rect.y, progress_rect.w, progress_rect.h}, color);
	}

	if (!message.empty()) {
		surface surf = font::get_rendered_text(message, 0, font::SIZE_SMALL, uint32_to_color(0xff000000));
		SDL_Rect dest_rect {progress_rect.x + (progress_rect.w - surf->w) / 2, progress_rect.y + (progress_rect.h - surf->h) / 2, surf->w, surf->h};
		const int gap = 2 * twidget::hdpi_scale;

		if (align_ == tgrid::HORIZONTAL_ALIGN_LEFT) {
			dest_rect.x = progress_rect.x + gap;

		} else if (align_ == tgrid::HORIZONTAL_ALIGN_RIGHT) {
			dest_rect.x = progress_rect.x + progress_rect.w - gap - surf->w;
		}

		render_surface(renderer, surf, nullptr, &dest_rect);
	}

	//
	// cancel 
	//
	if (has_cancel()) {
		SDL_Rect cancel_rect = get_cancel_rect(widget_rect);

		if (cancel_tex_.get() == nullptr) {
			VALIDATE(!cancel_img_.empty(), null_str);
			surface surf = image::get_image(cancel_img_);
			VALIDATE(surf.get() != nullptr, null_str);
			cancel_tex_ = SDL_CreateTextureFromSurface2(renderer, surf);
		}
		if (cancel_tex_.get() != nullptr) {
			SDL_RenderCopy(renderer, cancel_tex_.get(), nullptr, &cancel_rect);
		}
	}
*/
}

} // namespace gui2

