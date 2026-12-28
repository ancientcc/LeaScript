/* $Id$ */
/*
   Copyright (C) 2011 by Sergey Popov <loonycyborg@gmail.com>


   This program is free software; you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation; either version 2 of the License, or
   (at your option) any later version.
   This program is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY.

   See the COPYING file for more details.
*/

#ifndef GUI_WIDGETS_TOAST_HPP
#define GUI_WIDGETS_TOAST_HPP

#include "gui/widgets/track.hpp"


namespace gui2 {

class tbutton;

class ttoast
{
public:
	enum {ts_type_auto, ts_type_count};
	struct tslot {
	public:
		tslot()
		{}

		virtual ~tslot() {}

		virtual SDL_Rect adjust_rect(const SDL_Point& click_point, const std::string& msg, const SDL_Rect& rect) = 0;
		// virtual SDL_Rect get_cancel_rect(const SDL_Rect& widget_rect) const { return empty_rect; }
		virtual void did_draw_bar(ttrack& widget, const SDL_Rect& widget_rect, 
			uint32_t start_ticks, int ts_type, const std::string& msg, int percentage) = 0;

		void set_title(const std::string& title) { title_ = title; }

	protected:
		std::string title_;
	};

	// top_instance always points to the newest one.
	static ttoast* top_instance;

	ttoast(twindow& window);
	~ttoast();

	void set_slot(tslot& slot);
	void start(const SDL_Point& click_point, int ts_type, const std::string& msg, int threshold_ms = 3000, const SDL_Rect& _rect = SDL_Rect{nposm, nposm, nposm, nposm});
	void stop2()
	{
		if (is_started()) {
			stop();
		}
	}

	void set_percentage(int percentage);
	void set_message(const std::string& msg);
	bool is_started() const { return started_; }

	// util
	ttrack& track() { return widget_; }
	int get_percentage() const { return percentage_; }

	void post_show();

private:
	void stop();
	void pre_show();
	void set_visible(bool visible);
	bool is_visible() const;
	void set_track_rect();

	void did_left_button_down(ttrack& widget, const tpoint& coordinate);
	void did_mouse_motion_paper(ttrack& widget, const tpoint& first, const tpoint& last);
	void did_mouse_leave_paper(ttrack& widget, const tpoint&, const tpoint& /*last_coordinate*/);

	void did_draw_bar(ttrack& widget, const SDL_Rect& widget_rect, const bool bg_drawn);
	void timer_handler();

private:
	twindow& window_;
	tfloat_widget& float_track_;
	ttrack& widget_;
	tslot* slot_;
	int threshold_ms_;
	const int timer_interval_;
	ttimer timer_;

	bool started_;
	
	Uint32 start_ticks_;
	SDL_Rect track_direct_rect_;

	// bool maybe_cancel_;
	SDL_Point last_frameTexture_size_;

	SDL_Point click_point_pct_;
	int ts_type_;
	std::string msg_;
	int percentage_;
};

class ttoast_default_slot: public ttoast::tslot
{
public:
	ttoast_default_slot(int align = nposm);

private:
	int calc_maximum_width() const;
	SDL_Rect adjust_rect(const SDL_Point& click_point, const std::string& msg, const SDL_Rect& rect) override;
	void did_draw_bar(ttrack& widget, const SDL_Rect& widget_rect, 
			uint32_t start_ticks, int ts_type, const std::string& msg, int percentage) override;

public:
/*
	int board_size;
	int font_size;
	int title_bottom_gap_height;
*/
private:
	const SDL_Size rounded_margin_;
	double radius_;
/*
	uint32_t blue_;
	bool increase_;
	const int align_;
	texture title_tex_;
	texture cancel_tex_;
	int title_text_height_;
*/
};

} // namespace gui2

#endif

