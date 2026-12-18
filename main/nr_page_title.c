// main/nr_page_title.c —— 标题页：开机第一屏。
//
// 复古收音机的「铭牌」：大字台标 + 一排装饰刻度 + 联网状态。
//   确定 短按 = 开始收听（进收音机页，不自动开播）
//   确定 长按 = Wi-Fi 配网页
#include "nr_app.h"

#include <stdio.h>

#include "lvgl.h"

#include "nr_sfx.h"
#include "nr_station.h"
#include "nr_ui.h"
#include "nr_city.h"
#include "nr_directory.h"

static lv_timer_t *s_tick;
static lv_obj_t *s_wifi_label;
static lv_obj_t *s_city_label;
static lv_obj_t *s_sub_label;
static nr_topbar_t s_bar;

static void wifi_refresh(void)
{
    if (!s_wifi_label) return;
    if (nr_app_wifi_connected()) {
        lv_label_set_text(s_wifi_label, "已联网");
        lv_obj_set_style_text_color(s_wifi_label, lv_color_hex(NR_C_OK), 0);
    } else {
        lv_label_set_text(s_wifi_label, "未联网 · 长按确定配网");
        lv_obj_set_style_text_color(s_wifi_label, lv_color_hex(NR_C_MUTED), 0);
    }
}

static void tick_cb(lv_timer_t *timer)
{
    (void)timer;
    wifi_refresh();
    nr_topbar_set_wifi(&s_bar, nr_app_wifi_connected(), true);
    if (s_city_label && nr_directory_has_city())
        lv_label_set_text(s_city_label, NR_CITIES[nr_directory_city()].name);
    if (s_sub_label) {
        nr_dir_state_t ds = nr_directory_state();
        if (ds == NR_DIR_READY) {
            char b[48]; unsigned local = 0;
            for (unsigned i = 0; i < nr_station_count; ++i)
                if (NR_STATIONS[i].cat == NR_CAT_NEWS) ++local;
            if (local == nr_station_count)
                snprintf(b, sizeof b, "本地%u个台 · OK收听", local);
            else
                snprintf(b, sizeof b, "本地%u · 省内%u · OK收听", local, (unsigned)nr_station_count - local);
            lv_label_set_text(s_sub_label, b);
        } else lv_label_set_text(s_sub_label, nr_directory_message());
    }
}

lv_obj_t *nr_page_title_enter(void)
{
    s_wifi_label = NULL;
    s_city_label = NULL;
    s_sub_label = NULL;
    s_tick = NULL;

    lv_obj_t *card = NULL;
    lv_obj_t *screen = nr_page_create(&card);
    if (!card) return screen;

    s_bar = nr_topbar_create(card, "");
    nr_topbar_add_battery(&s_bar);
    nr_topbar_set_wifi(&s_bar, nr_app_wifi_connected(), true);

    // 铭牌区。
    lv_obj_t *title = nr_label_create(card, "网络电台", &nr_font_32, NR_C_AMBER);
    lv_obj_set_width(title, NR_PAGE_W - 20);
    lv_obj_set_height(title, 42);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(title, 10, 78);

    s_city_label = nr_label_create(card, "正在定位…", &nr_font_16, NR_C_AMBER);
    lv_obj_set_width(s_city_label, NR_PAGE_W - 20);
    lv_obj_set_height(s_city_label, NR_LINE_H_SMALL);
    lv_obj_set_style_text_align(s_city_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(s_city_label, 10, 122);
    s_sub_label = nr_label_create(card, "请稍候", &nr_font_16, NR_C_MUTED);
    lv_obj_set_width(s_sub_label, NR_PAGE_W - 20);
    lv_obj_set_height(s_sub_label, NR_LINE_H_SMALL);
    lv_obj_set_style_text_align(s_sub_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(s_sub_label, 10, 142);

    // 装饰刻度带（迷你刻度盘：只有主刻度与指针，静止）。
    lv_obj_t *band = lv_obj_create(card);
    lv_obj_remove_flag(band, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(band, 150, 26);
    lv_obj_set_pos(band, (NR_PAGE_W - 150) / 2, 170);
    lv_obj_set_style_radius(band, 8, 0);
    lv_obj_set_style_bg_color(band, lv_color_hex(NR_C_SCREEN), 0);
    lv_obj_set_style_bg_opa(band, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(band, 2, 0);
    lv_obj_set_style_border_color(band, lv_color_hex(NR_C_LINE), 0);
    lv_obj_set_style_pad_all(band, 0, 0);
    for (int f = NR_DIAL_FREQ_LO; f <= NR_DIAL_FREQ_HI; f += 4) {
        const int x = 10 + ((f - NR_DIAL_FREQ_LO) * 130) /
                               (NR_DIAL_FREQ_HI - NR_DIAL_FREQ_LO);
        lv_obj_t *tick = lv_obj_create(band);
        lv_obj_remove_flag(tick, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_size(tick, 2, 10);
        lv_obj_set_pos(tick, x, 8);
        lv_obj_set_style_radius(tick, 0, 0);
        lv_obj_set_style_border_width(tick, 0, 0);
        lv_obj_set_style_pad_all(tick, 0, 0);
        lv_obj_set_style_bg_color(tick, lv_color_hex(NR_C_AMBER_D), 0);
        lv_obj_set_style_bg_opa(tick, LV_OPA_COVER, 0);
    }
    lv_obj_t *deco = lv_obj_create(band);
    lv_obj_remove_flag(deco, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(deco, 3, 18);
    lv_obj_set_pos(deco, 72, 4);
    lv_obj_set_style_radius(deco, 1, 0);
    lv_obj_set_style_border_width(deco, 0, 0);
    lv_obj_set_style_pad_all(deco, 0, 0);
    lv_obj_set_style_bg_color(deco, lv_color_hex(NR_C_POINTER), 0);
    lv_obj_set_style_bg_opa(deco, LV_OPA_COVER, 0);

    s_wifi_label = nr_label_create(card, "", &nr_font_16, NR_C_MUTED);
    lv_obj_set_width(s_wifi_label, NR_PAGE_W - 20);
    lv_obj_set_height(s_wifi_label, NR_LINE_H_SMALL);
    lv_obj_set_style_text_align(s_wifi_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(s_wifi_label, 10, 216);

    (void)nr_hint_create(card, "上下换城 · 长按跳10 · OK收听");

    wifi_refresh();
    s_tick = lv_timer_create(tick_cb, 500, NULL);
    tick_cb(NULL);
    return screen;
}

void nr_page_title_leave(void)
{
    if (s_tick) {
        lv_timer_del(s_tick);
        s_tick = NULL;
    }
    s_wifi_label = NULL;
    s_city_label = NULL;
    s_sub_label = NULL;
}

void nr_page_title_key(const nr_key_t key)
{
    switch (key) {
        case NR_KEY_OK:
            nr_sfx_play(NR_TONE_ENTER);
            nr_app_goto_radio();
            break;
        case NR_KEY_BACK: // 标题页没有「返回」：长按确定 = 配网
            nr_sfx_play(NR_TONE_ENTER);
            nr_app_goto_wifi();
            break;
        case NR_KEY_UP:
            nr_directory_select(-1);
            nr_sfx_play(NR_TONE_MOVE);
            tick_cb(NULL);
            break;
        case NR_KEY_DOWN:
            nr_directory_select(1);
            nr_sfx_play(NR_TONE_MOVE);
            tick_cb(NULL);
            break;
        case NR_KEY_VOL_UP: // 标题页借用长按上：一次跳10个城市
            nr_directory_select(10);
            nr_sfx_play(NR_TONE_MOVE);
            tick_cb(NULL);
            break;
        case NR_KEY_VOL_DOWN: // 标题页借用长按下：一次回退10个城市
            nr_directory_select(-10);
            nr_sfx_play(NR_TONE_MOVE);
            tick_cb(NULL);
            break;
        default:
            break;
    }
}
