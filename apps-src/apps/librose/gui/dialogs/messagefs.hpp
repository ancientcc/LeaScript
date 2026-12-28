/* $Id: message.hpp 48440 2011-02-07 20:57:31Z mordante $ */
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

#ifndef GUI_DIALOGS_MESSAGE2_HPP_INCLUDED
#define GUI_DIALOGS_MESSAGE2_HPP_INCLUDED

#include "gui/dialogs/dialog.hpp"
#include "gui/widgets/control.hpp"


namespace gui2 {

class tbutton;
class tlistbox;
class ttoggle_panel;

/**
 * Main class to show messages to the user.
 *
 * It can be used to show a message or ask a result from the user. For the
 * most common usage cases there are helper functions defined.
 */
class tmessagefs : public tdialog
{
public:
	struct titem {
		static const int val_nposm = secondary_nposm;
		titem(const std::string& str, int val, const std::string& icon = "", bool is_danger = false)
			: str(str)
			, val(val)
			, icon(icon)
			, is_danger(is_danger)
		{}

		void validate_unique_val(std::set<int>& vals) const;

		std::string str;
		int val;
		std::string icon;
		bool is_danger;
	};

	tmessagefs(const std::string& msg, int msg_halign, const std::vector<tmessagefs::titem>& items, const std::string& cancel_caption);

	int selected_val() const;

protected:
	/** Inherited from tdialog. */
	void pre_show() override;

	/** Inherited from tdialog, implemented by REGISTER_DIALOG. */
	virtual const std::string& window_id() const override;

private:
	void validate_unique_val() const;

	void reload_item_list();
	void click_item_label(tbutton& widget, ttoggle_panel& row);

private:
	/** The message to show to the user. */
	std::string msg_;
	int msg_halign_;

	std::vector<titem> items_;
	std::string cancel_caption_;

	tlistbox* item_list_;

	int selected_val_;
};

// fullscreen style's show_message
SDL_Point show_messagefs(const std::string& msg, const std::vector<tmessagefs::titem>& items, 
	const std::string& cancel_caption = null_str, int msg_halign = halign_left);

int show_messagefs(const std::string& msg, const std::string& ok_caption = null_str, 
	const std::string& cancel_caption = null_str, int msg_halign = halign_left);

} // namespace gui2

#endif

