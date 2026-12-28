/* $Id: scroll_label.hpp 52533 2012-01-07 02:35:17Z shadowmaster $ */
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

#ifndef GUI_WIDGETS_CHIP_GROUD_HPP
#define GUI_WIDGETS_CHIP_GROUD_HPP

#include "gui/widgets/track.hpp"

namespace cairo {
struct ticon;
}

namespace gui2 {

class tlabel;
class tbutton;
class ttoggle_panel;
class timage;

class tchip_group : public tbase_tpl_widget
{
public:
	enum {mode_toggle, // Selection toggle (checkbox): Tap to select, tap again to deselect.
		mode_report, // Single selection (radio button)/same as treport widget: Tap one to select, deselecting the others.
		mode_button, // Action trigger (button): Tap to send the text to the parent layer; the button itself does not change color. 
		mode_count
	};

#define CHIP_GROUP_MAX_CHIPS		50
	enum {add_chip_at = CHIP_GROUP_MAX_CHIPS, mgr_chip_at};

	struct tchip
	{
	public:
		tchip(const std::string& _label, bool _sel, bool _editable, const SDL_Color& normal_font_color, const SDL_Color& sel_font_color,
			int gui_max_chars)
			: label(_label)
			, normal_font_color(normal_font_color)
			, sel_font_color(sel_font_color)
			, gui_max_chars(gui_max_chars)
			, sel_(_sel)
		{
			VALIDATE(!label.empty(), null_str);
			calc_label_surf();
		}

		bool set_sel(bool _sel)
		{
			if (_sel == sel_) {
				return false;
			}

			sel_ = _sel;
			calc_label_surf();
			return true;
		}

		bool set_label(const std::string& _label)
		{
			if (_label == label) {
				return false;
			}

			label = _label;
			calc_label_surf();
			return true;
		}

		bool sel() const { return sel_; }

	// private:
		void calc_label_surf();

	public:
		std::string label;
		SDL_Color normal_font_color;
		SDL_Color sel_font_color;
		int gui_max_chars;
		surface label_surf;

	private:
		bool sel_;
	};

	tchip_group(twindow& window, ttrack& widget, int mode, bool show_add_chip_always = false, bool show_mgr_chip = true);
	~tchip_group();

	// Immediately following the tchip_group::tchip_group() call.
	void set_misc_vars(int chip_gui_max_chars);

	const ttrack& track() const { return widget_; }
	ttrack& mutable_track() { return widget_; }
	int mode() const { return mode_; }

	std::vector<std::string> sel_chip_labels() const
	{
		std::vector<std::string> result;
		for (std::vector<tchip>::const_iterator it = chips_.begin(); it != chips_.end(); ++ it) {
			const tchip& chip = *it;
			if (chip.sel()) {
				result.push_back(chip.label);
			}
		}
		return result;
	}

	// MUST call 'chips_.push_back(...)' directly, use 'insert_chip(...)'
	void insert_chip(const std::string& label, bool sel);
	void clear(bool immediate_draw);
	void set_chip_sel(int chip_at, bool sel, bool trigger_did = true);
	void set_chips_sel(bool sel);
	void set_chip_label(int chip_at, const std::string& label);
	void swap_chip(int at1, int at2);
	bool is_chips_empty() const { return chips_.empty(); }
	int chip_size() const { return chips_.size(); }
	const tchip& get_chip(int chip_at) const;
	const SDL_Rect& get_chip_rect(int chip_at) const;
	const std::map<std::string, int>& chip_label_map() const { return chip_label_map_; }

	void report_select_item(int chip_at);
	void report_erase_item(int chip_at);

	void enter_or_exit_editable(bool enter);
	bool editable() const { return editable_; }

	void set_did_chip_clicked(const std::function<void (tchip_group& widget, const tchip& chip, int chip_at) >& did)
	{
		did_chip_clicked_ = did;
	}

	void set_did_chip_sel_changed(const std::function<void (tchip_group& widget, const tchip& chip, int chip_at) >& did)
	{
		did_chip_sel_changed_ = did;
	}

	void report_set_did_item_changed(const std::function<void (tchip_group& widget, const tchip& chip, int chip_at) >& did)
	{
		did_report_item_changed_ = did;
	}

	// only trigger by mouse/finger remove and duraion 'editable == true'.
	void set_did_chip_will_erase(const std::function<bool (tchip_group& widget, const tchip& chip, int chip_at) >& did)
	{
		did_chip_will_erase_ = did;
	}

	void do_immediate_draw();
	void do_chip_clicked(int chip_at);
	void do_chip_sel_changed(int chip_at);
	void do_report_item_changed(int chip_at);
	void do_chip_will_erase(int chip_at);

private:
	void erase_chip(int chip_at, bool immediate_draw);
	void report_select_item_internal(int chip_at, bool from_app);

	void did_draw_paper(gui2::ttrack& widget, const SDL_Rect& widget_rect, const bool bg_drawn);
	void did_left_button_down_paper(gui2::ttrack& widget, const tpoint& coordinate);
	void did_mouse_motion_paper(gui2::ttrack& widget, const tpoint& first, const tpoint& last);
	void did_mouse_leave_paper(gui2::ttrack& widget, const tpoint& first, const tpoint& last);
	void signal_handler_longpress_paper(bool& halt, const tpoint& coordinate);

	SDL_Size render_chips(SDL_Renderer* renderer, const SDL_Rect& widget_rect);
	void post_immediate_draw();
	void post_chip_clicked(int chip_at);
	void post_chip_sel_changed(int chip_at);
	void post_report_item_changed(int chip_at);
	void post_chip_will_erase(int chip_at);

private:
	ttrack& widget_;
	int mode_;
	const SDL_Size chip_gap_;
	const std::string manager_chips_msgstr_;
	const std::string finish_editing_msgstr_;
	SDL_Color normal_font_color_;
	SDL_Color sel_font_color_;
	SDL_DColor sel_fill_color_;
	int chip_gui_max_chars_;

	int min_height_;
	tpoint last_coordinate_;

	std::vector<tchip> chips_;

	bool editable_;
	const int del_cr_radius_;
	const bool del_at_rtop_;

	tchip add_chip_;
	SDL_Rect add_chip_rect_;
	const bool show_add_chip_always_;

	tchip mgr_chip_;
	SDL_Rect mgr_chip_rect_;
	const bool show_mgr_chip_;

	cairo::ticon* icon_mgr_chip_;

	SDL_Rect chip_rects_[CHIP_GROUP_MAX_CHIPS];
	std::map<std::string, int> chip_label_map_;

	std::function<void (tchip_group&, const tchip& chip, int chip_at)> did_chip_clicked_;
	std::function<void (tchip_group&, const tchip& chip, int chip_at)> did_chip_sel_changed_;
	std::function<void (tchip_group&, const tchip& chip, int chip_at)> did_report_item_changed_;
	// true: continue erase 
	// false: cancel erase
	std::function<bool (tchip_group&, const tchip& chip, int chip_at)> did_chip_will_erase_;
	bool immediate_draw_pending_;
	bool chip_clicked_pending_;
	bool chip_sel_changed_pending_;
	bool report_item_changed_pending_;
	bool chip_will_erase_pending_;
};

// cg: Chip_Group
struct tcgfield
{
	tcgfield(int id, const std::string& name, int max_chars)
		: id(id)
		, name(name)
		, max_chars(max_chars)
		, val_widget(nullptr)
		, cg_widget(nullptr)
		, panel_widget(nullptr)
		, toggle_panel_widget(nullptr)
		, field_name_widget(nullptr)
		, undo_widget(nullptr)
		, edit_widget(nullptr)
		, paste_widget(nullptr)
		, copy_widget(nullptr)
		, fold_widget(nullptr)
		, folded_flag_widget(nullptr)
		, toolbar_grid(nullptr)
		, is_folded(false)
	{}

	void validate_valid(bool use_val_widget = false)
	{
		if (!use_val_widget) {
			VALIDATE(cg_widget != nullptr, null_str);
		} else {
			VALIDATE(val_widget != nullptr, null_str);
		}
	}

	void update_not_empty_undo_label() const;
	void push_undo_label(const std::string& label);
	void clear_undo_labels();

	int id;
	std::string name;
	int max_chars;
	tlabel* val_widget;
	tchip_group* cg_widget;
	tpanel* panel_widget;
	ttoggle_panel* toggle_panel_widget;
	tlabel* field_name_widget;
	tbutton* undo_widget;
	tbutton* edit_widget;
	tbutton* paste_widget;
	tbutton* copy_widget;
	tbutton* fold_widget;
	timage* folded_flag_widget;
	tgrid* toolbar_grid;

	bool is_folded;
	std::vector<std::string> undo_labels;
};

} // namespace gui2

#endif

