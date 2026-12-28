/* $Id: message.cpp 48440 2011-02-07 20:57:31Z mordante $ */
/*
   Copyright (C) 2008 - 2011 by Mark de Wever <koraq@xs4all.nl>


   This program is free software; you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation; either version 2 of the License, or
   (at your option) any later version.
   This program is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY.

   See the COPYING file for more details.
*/

#define GETTEXT_DOMAIN "rose-lib"

#include "gui/dialogs/messagefs.hpp"

#include "gettext.hpp"
#include "gui/widgets/button.hpp"
#include "gui/widgets/label.hpp"
#include "gui/widgets/settings.hpp"
#include "gui/widgets/toast.hpp"
#include "gui/widgets/listbox.hpp"
#include "gui/widgets/window.hpp"
#include "rose_config.hpp"
#include "font.hpp"


using namespace std::placeholders;

namespace gui2 {

REGISTER_DIALOG(rose, messagefs)

tmessagefs::tmessagefs(const std::string& msg, int msg_halign, const std::vector<tmessagefs::titem>& items, const std::string& cancel_caption)
	: msg_(msg)
	, msg_halign_(msg_halign)
	, items_(items)
	, cancel_caption_(cancel_caption.empty()? _("Cancel"): cancel_caption)
	, item_list_(nullptr)
	, selected_val_(titem::val_nposm)
{
	VALIDATE(msg_halign_ == halign_left || msg_halign_ == halign_center, null_str);
	validate_unique_val();
}

void tmessagefs::pre_show()
{
	// window_->set_canvas_variable("border", variant("default_border"));
	// window_->set_label("misc/translucent54_background.png");

	find_widget<tpanel>(window_, "bottom_panel", false, true)->set_border("bg_12_f2f2f7");
	// find_widget<tpanel>(window_, "bottom_panel", false, true)->set_border("bg_12_e74c3c");

	find_widget<tpanel>(window_, "items_panel", false, true)->set_border("bg_12_ffffff");
	find_widget<tpanel>(window_, "cancel_panel", false, true)->set_border("bg_12_ffffff");

	// ***** ***** ***** ***** Set up the widgets ***** ***** ***** *****
	tlabel* label_widget = nullptr;
	if (msg_.empty()) {
		find_widget<tlabel>(window_, "left_label", false, true)->set_visible(twidget::INVISIBLE);
		find_widget<tlabel>(window_, "center_label", false, true)->set_visible(twidget::INVISIBLE);

	} else if (msg_halign_ == halign_left) {
		label_widget = find_widget<tlabel>(window_, "left_label", false, true);
		find_widget<tlabel>(window_, "center_label", false, true)->set_visible(twidget::INVISIBLE);

	} else {
		// When using 'halign_center', the caller must ensure that msg_ can fits on a single line.
		find_widget<tlabel>(window_, "left_label", false, true)->set_visible(twidget::INVISIBLE);
		label_widget = find_widget<tlabel>(window_, "center_label", false, true);
	}

	if (label_widget != nullptr) {
		label_widget->set_label(msg_);
	}

	// The label might not always be a scroll_label but the capturing
	// shouldn't hurt.
	// window_->keyboard_capture(label_widget);

	tlistbox& list = find_widget<tlistbox>(window_, "item_list", false);
	list.enable_select(false);
	item_list_ = &list;

	tbutton& cancel = find_widget<tbutton>(window_, "cancel", false);
	cancel.set_label(cancel_caption_);

	reload_item_list();
}

int tmessagefs::selected_val() const 
{ 
	VALIDATE(selected_val_ != titem::val_nposm, null_str);
	return selected_val_;
}

void tmessagefs::reload_item_list()
{
	tlistbox& list = *item_list_;
	list.clear();

	utils::string_map symbols;

	std::map<std::string, std::string> data;
	int item_count = items_.size();
	for (int at = 0; at < item_count; at ++) {
		const titem& item = items_[at];
		
		data["label"] = item.is_danger? ht::generate_format(item.str, font::BAD_COLOR): item.str;
		
		ttoggle_panel& row = list.insert_row(data);

		if (at == item_count - 1) {
			find_widget<tcontrol>(&row, "line_image", false, true)->set_visible(twidget::INVISIBLE);
		}

		tbutton* button = find_widget<tbutton>(&row, "label", false, true);
		connect_signal_mouse_left_click(
				*button
			, std::bind(
			&tmessagefs::click_item_label
			, this, std::ref(*button), std::ref(row)));
	}
}

void tmessagefs::click_item_label(tbutton& widget, ttoggle_panel& row)
{
	selected_val_ = items_[row.at()].val;
	window_->set_retval(twindow::OK);
}

void tmessagefs::validate_unique_val() const
{
	std::set<int> vals;
	for (std::vector<titem>::const_iterator it = items_.begin(); it != items_.end(); ++ it) {
		const titem& item = *it;
		VALIDATE(item.val != titem::val_nposm, null_str);
		VALIDATE(vals.find(item.val) == vals.end(), str_cast(item.val));
		vals.insert(item.val);
	}
}

SDL_Point show_messagefs(const std::string& msg, const std::vector<tmessagefs::titem>& items, const std::string& cancel_caption, int msg_halign)
{
	tmessagefs dlg(msg, msg_halign, items, cancel_caption);
	dlg.show();

	int retval = dlg.get_retval();

	SDL_Point result{retval, tmessagefs::titem::val_nposm};
	if (result.x != twindow::CANCEL) {
		result.y = dlg.selected_val();
	}
	return result;
}

int show_messagefs(const std::string& msg, const std::string& ok_caption, const std::string& cancel_caption, int msg_halign)
{
	std::vector<tmessagefs::titem> items;
	int dlft_ok_val = 0;
	items.push_back(tmessagefs::titem(ok_caption, dlft_ok_val));
	return show_messagefs(msg, items, cancel_caption, msg_halign).x;
}


} // namespace gui2

