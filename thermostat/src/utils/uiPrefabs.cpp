#include "utils/uiPrefabs.h"
#include "modules/ui/screens/Screen.h"

lv_obj_t* createButton(lv_obj_t* parent, const char* text, int32_t width, int32_t height, const lv_font_t* font, lv_event_cb_t event_cb, void* user_data, lv_obj_t** outLabel) {
    lv_obj_t* button = lv_btn_create(parent);
    lv_obj_set_size(button, width > 0 ? width : lv_pct(100), height > 0 ? height : lv_pct(100));
    lv_obj_set_style_bg_opa(button, LV_OPA_TRANSP, 0);
    lv_obj_set_style_shadow_width(button, 0, 0);
    lv_obj_add_event_cb(button, event_cb, LV_EVENT_CLICKED, user_data);

    lv_obj_t* label = lv_label_create(button);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_center(label);

    if (outLabel) {
        *outLabel = label;
    }

    return button;
}

lv_obj_t* createTopbar(lv_obj_t* parent, const char* title, lv_obj_t* leftButton, lv_obj_t* rightButton) {
    lv_obj_t* topbar = lv_obj_create(parent);
    lv_obj_set_size(topbar, LV_PCT(100), MENU_TOPBAR_HEIGHT);
    lv_obj_set_pos(topbar, 0, 0);
    lv_obj_set_style_layout(topbar, LV_LAYOUT_FLEX, 0);
    lv_obj_set_style_flex_flow(topbar, LV_FLEX_FLOW_ROW, 0);
    lv_obj_set_style_flex_main_place(topbar, leftButton && rightButton ? LV_FLEX_ALIGN_SPACE_BETWEEN :
                                     rightButton ? LV_FLEX_ALIGN_END : LV_FLEX_ALIGN_START, 0);
    lv_obj_set_style_flex_cross_place(topbar, LV_FLEX_ALIGN_CENTER, 0);
    lv_obj_set_style_flex_track_place(topbar, LV_FLEX_ALIGN_CENTER, 0);
    lv_obj_set_style_pad_all(topbar, 15, 0);
    lv_obj_set_style_bg_opa(topbar, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(topbar, 0, 0);
    lv_obj_set_style_radius(topbar, 0, 0);
    lv_obj_remove_flag(topbar, LV_OBJ_FLAG_SCROLLABLE);

    if (leftButton) lv_obj_set_parent(leftButton, topbar);
    if (rightButton) lv_obj_set_parent(rightButton, topbar);

    lv_obj_t* titleLabel = lv_label_create(topbar);
    lv_label_set_text(titleLabel, title);
    lv_obj_set_style_text_font(titleLabel, &lv_font_montserrat_32, 0);
    lv_obj_set_style_text_color(titleLabel, lv_color_hex(COLOR_TEXT_MAIN), 0);
    lv_obj_add_flag(titleLabel, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_center(titleLabel);

    return topbar;
}

lv_obj_t* createOption(lv_obj_t* parent, const char* title, const char* value, lv_obj_t** outLabel) {
    lv_obj_t* option = lv_obj_create(parent);
    lv_obj_set_style_size(option, LV_PCT(100), 100, 0);
    lv_obj_set_style_pad_all(option, 0, 0);
    lv_obj_set_style_pad_left(option, 25, 0);
    lv_obj_set_style_pad_right(option, 25, 0);
    lv_obj_set_style_border_width(option, 2, 0);
    lv_obj_set_style_border_side(option, LV_BORDER_SIDE_BOTTOM | LV_BORDER_SIDE_TOP, 0);
    lv_obj_set_flex_flow(option, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(option, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_add_flag(option, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_opa(option, LV_OPA_TRANSP, 0);
    lv_obj_t* optionTitleSubtitleContainer = lv_obj_create(option);
    lv_obj_set_style_size(optionTitleSubtitleContainer, LV_PCT(60), LV_PCT(100), 0);
    lv_obj_set_style_pad_all(optionTitleSubtitleContainer, 0, 0);
    lv_obj_set_style_border_width(optionTitleSubtitleContainer, 0, 0);
    lv_obj_set_flex_flow(optionTitleSubtitleContainer, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(optionTitleSubtitleContainer, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_bg_opa(optionTitleSubtitleContainer, LV_OPA_TRANSP, 0);
    lv_obj_set_align(optionTitleSubtitleContainer, LV_ALIGN_LEFT_MID);
    lv_obj_t* titleLabel = lv_label_create(optionTitleSubtitleContainer);
    lv_label_set_text(titleLabel, title);
    lv_obj_set_style_text_font(titleLabel, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(titleLabel, lv_color_hex(COLOR_TEXT_MAIN), 0);
    lv_obj_t* valueLabel = lv_label_create(optionTitleSubtitleContainer);
    lv_label_set_text(valueLabel, value);
    lv_obj_set_style_text_font(valueLabel, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(valueLabel, lv_color_hex(COLOR_TEXT_MAIN), 0);
    lv_obj_t* optionArrow = lv_label_create(option);
    lv_label_set_text(optionArrow, LV_SYMBOL_RIGHT);
    lv_obj_set_style_text_font(optionArrow, &lv_font_montserrat_32, 0);
    lv_obj_set_style_text_color(optionArrow, lv_color_hex(COLOR_TEXT_MAIN), 0);
    if (outLabel) {
        *outLabel = valueLabel;
    }
    return option;
}