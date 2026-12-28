#ifndef GUI_DIALOGS_USERMGR_HPP
#define GUI_DIALOGS_USERMGR_HPP

#include "gui/dialogs/helper_usermgr.hpp"

namespace gui2 {

class tusermgr: public thelper_usermgr, public tdialog
{
public:
	enum {TOP_LIST_LAYER, TOP_DETAIL_LAYER};
	tusermgr(std::map<aplt::taplt_key, aplt::tapplet>& applets,
		const aplt::tapplet& working_aplt, pb2::tusers& users_pb, net::tcwuser& cwuser);

private:
	/** Inherited from tdialog. */
	void pre_show() override;

	/** Inherited from tdialog. */
	void post_show() override;

	/** Inherited from tdialog, implemented by REGISTER_DIALOG. */
	virtual const std::string& window_id() const;

	void app_first_drawn() override;
	void app_resize_screen() override;

	void pre_top_list(tgrid& grid);
	void pre_top_detail(tgrid& grid);

	// void did_fid_text_changed(ttext_box& widget, const tfield3& field3);
	// void set_did_text_changed(ttext_box& widget, const tfield3& field3);

	void enter_top_list_layer();
	void enter_top_detail_layer(bool add);
	void did_gender_report_changed(treport& report, ttoggle_button& row); 

	void click_detail_back(tbutton& widget);

	void app_did_person_list_row_changed(int row_at, int pb_user_at) override;
	void app_did_user_inserted(truser& new_user) override;
	void app_pre_basic_fields(tgrid& grid) override;
	void app_handle_save() override;

	void app_timer_handler(uint32_t now) override;

	void app_OnMessage(rtc::Message* msg) override;

private:
	int curr_top_layer_;

	tstack* top_stack_;
	// top list layer
	tbutton* list_back_widget_;

	// top detail layer
	tlabel* detail_title_widget_;
	treport* gender_report_;
	tgrid* age3_grid_;

		struct tdetail_key
	{
		tdetail_key()
		{
			clear();
		}

		bool valid() const { return is_insert || row_at != nposm; }

		void set_insert()
		{
			validate_nposm();

			is_insert = true;
		}

		void set_edit(int _row_at, int _pb_at, const truser& _user)
		{
			validate_nposm();
			VALIDATE(_row_at >= 0, null_str);
			VALIDATE(_pb_at >= 0, null_str);
			VALIDATE(_user.valid(), null_str);

			row_at = _row_at;
			pb_at = _pb_at;
			user = _user;
		}

		void clear()
		{
			is_insert = false;
			row_at = nposm;
			pb_at = nposm;
			user.clear();
		}

		void validate_nposm()
		{
			VALIDATE(!is_insert, null_str);
			VALIDATE(row_at == nposm, null_str);
			VALIDATE(pb_at == nposm, null_str);
			VALIDATE(!user.valid(), null_str);
		}

		bool is_insert;
		int row_at;
		int pb_at;
		truser user;
	};
	tdetail_key detail_key_;
};

} // namespace gui2

#endif

