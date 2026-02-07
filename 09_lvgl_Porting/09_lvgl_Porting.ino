#include <Arduino.h>
#include <esp_display_panel.hpp>

#include <lvgl.h>
#include "lvgl_v8_port.h"
#include <demos/lv_demos.h>

#include "waveshare_twai_port.h"
#include <set>
#include <tuple>

#include "esp_heap_caps.h"
#include "device_debug_ui.h"
#include "hbd_gif.h"
#include "danel_png.h"
#include "qr1_png.h"
#include "qr2_png.h"
#include "frame0_png.h"
#include "frame1_png.h"

//extern std::map<DeviceKey, std::vector<MessageEntry>> deviceMessages;


using namespace esp_panel::drivers;
using namespace esp_panel::board;

static bool driver_installed = false; 

extern std::set<std::tuple<uint8_t, uint8_t, uint8_t>> uniqueDevices;
static std::set<std::tuple<uint8_t, uint8_t, uint8_t>> uiDeviceCache;
//extern std::map<DeviceKey, std::vector<MessageEntry>> deviceMessages;
//DeviceKey key = std::make_tuple(dev_type, mfr_id, dev_num)

//std::vector<lv_obj_t*> all_device_buttons;




lv_obj_t* ctrl_label;
lv_obj_t* debug_btn_container = nullptr;

lv_obj_t* slider;
lv_obj_t* list1;
lv_obj_t* currentButton = nullptr;
lv_obj_t* device_list;
lv_obj_t* clear_btn;
lv_obj_t* hb_box;
lv_obj_t* hb_label;
lv_obj_t* hbd_gif_obj = nullptr;
lv_img_dsc_t hbd_gif_dsc;
lv_obj_t* qr_anim_img_obj = nullptr;
lv_img_dsc_t frame0_png_dsc;
lv_img_dsc_t frame1_png_dsc;
lv_timer_t* qr_anim_timer = nullptr;
bool qr_anim_show_frame0 = true;
lv_obj_t* danel_img_obj = nullptr;
lv_img_dsc_t danel_png_dsc;
lv_obj_t* media_hint_label = nullptr;
lv_obj_t* can_note_label = nullptr;
lv_obj_t* can_left_note_label = nullptr;
lv_obj_t* qr1_img_obj = nullptr;
lv_obj_t* qr2_img_obj = nullptr;
lv_obj_t* qr1_label = nullptr;
lv_obj_t* qr2_label = nullptr;
lv_obj_t* qr_gif_note_label = nullptr;
lv_img_dsc_t qr1_png_dsc;
lv_img_dsc_t qr2_png_dsc;
bool showing_hbd_gif = true;
bool condition_met = false;
bool debug_overwrite_requested = false;
uint32_t boot_time_ms = 0;
lv_obj_t* device_list_container = nullptr;
lv_obj_t* info_panel = nullptr;




DeviceKey* selectedDeviceKey = nullptr;
static DeviceKey lastRenderedKey = std::make_tuple(0xFF, 0xFF, 0xFF);  // Initially invalid

void qr_anim_timer_cb(lv_timer_t* timer) {
    LV_UNUSED(timer);
    if (!condition_met || qr_anim_img_obj == nullptr) return;

    qr_anim_show_frame0 = !qr_anim_show_frame0;
    if (qr_anim_show_frame0) {
        lv_img_set_src(qr_anim_img_obj, &frame0_png_dsc);
    } else {
        lv_img_set_src(qr_anim_img_obj, &frame1_png_dsc);
    }
}

void activate_qr_screen() {
    condition_met = true;

    if (hbd_gif_obj) lv_obj_add_flag(hbd_gif_obj, LV_OBJ_FLAG_HIDDEN);
    if (qr_anim_img_obj) {
        lv_obj_clear_flag(qr_anim_img_obj, LV_OBJ_FLAG_HIDDEN);
        lv_img_set_zoom(qr_anim_img_obj, 512); // smaller on QR screen
        lv_obj_align(qr_anim_img_obj, LV_ALIGN_CENTER, 0, -20);
        qr_anim_show_frame0 = true;
        lv_img_set_src(qr_anim_img_obj, &frame0_png_dsc);
    }
    if (qr_anim_timer) {
        lv_timer_resume(qr_anim_timer);
        lv_timer_reset(qr_anim_timer);
    }
    if (danel_img_obj) lv_obj_add_flag(danel_img_obj, LV_OBJ_FLAG_HIDDEN);
    if (media_hint_label) lv_obj_add_flag(media_hint_label, LV_OBJ_FLAG_HIDDEN);
    if (can_note_label) lv_obj_add_flag(can_note_label, LV_OBJ_FLAG_HIDDEN);
    if (can_left_note_label) lv_obj_add_flag(can_left_note_label, LV_OBJ_FLAG_HIDDEN);
    if (hb_box) lv_obj_add_flag(hb_box, LV_OBJ_FLAG_HIDDEN);

    if (qr1_img_obj) lv_obj_clear_flag(qr1_img_obj, LV_OBJ_FLAG_HIDDEN);
    if (qr2_img_obj) lv_obj_clear_flag(qr2_img_obj, LV_OBJ_FLAG_HIDDEN);
    if (qr1_label) lv_obj_clear_flag(qr1_label, LV_OBJ_FLAG_HIDDEN);
    if (qr2_label) lv_obj_clear_flag(qr2_label, LV_OBJ_FLAG_HIDDEN);
    if (qr_gif_note_label) {
        lv_obj_clear_flag(qr_gif_note_label, LV_OBJ_FLAG_HIDDEN);
        if (qr_anim_img_obj) {
            lv_obj_align_to(qr_gif_note_label, qr_anim_img_obj, LV_ALIGN_OUT_BOTTOM_MID, 0, 10);
        }
    }
}

void on_media_clicked(lv_event_t* e) {
    LV_UNUSED(e);
    if (condition_met) return;

    showing_hbd_gif = !showing_hbd_gif;
    if (showing_hbd_gif) {
        lv_obj_clear_flag(hbd_gif_obj, LV_OBJ_FLAG_HIDDEN);
        if (qr_anim_img_obj) lv_obj_add_flag(qr_anim_img_obj, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(danel_img_obj, LV_OBJ_FLAG_HIDDEN);
        if (media_hint_label) {
            lv_label_set_text(media_hint_label, "Please click on the image");
            lv_obj_align_to(media_hint_label, hbd_gif_obj, LV_ALIGN_OUT_BOTTOM_MID, -5, 12);
        }
        if (can_note_label) {
            lv_obj_add_flag(can_note_label, LV_OBJ_FLAG_HIDDEN);
        }
        if (can_left_note_label) {
            lv_obj_add_flag(can_left_note_label, LV_OBJ_FLAG_HIDDEN);
        }
    } else {
        lv_obj_add_flag(hbd_gif_obj, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(danel_img_obj, LV_OBJ_FLAG_HIDDEN);
        if (media_hint_label) {
            lv_label_set_text(media_hint_label, "connect to robot CAN to verify your identity");
            lv_obj_align_to(media_hint_label, danel_img_obj, LV_ALIGN_OUT_BOTTOM_MID, -5, 12);
        }
        if (can_note_label) {
            lv_obj_clear_flag(can_note_label, LV_OBJ_FLAG_HIDDEN);
            lv_obj_align_to(can_note_label, danel_img_obj, LV_ALIGN_OUT_RIGHT_MID, 8, 0);
        }
        if (can_left_note_label) {
            lv_obj_clear_flag(can_left_note_label, LV_OBJ_FLAG_HIDDEN);
            lv_obj_align_to(can_left_note_label, danel_img_obj, LV_ALIGN_OUT_LEFT_MID, -8, 0);
        }
    }
}



void setup()
{
    String title = "LVGL porting example";

    Serial.begin(115200);
    boot_time_ms = millis();

    Serial.println("Initializing board");
    Board *board = new Board();
    board->init();

    #if LVGL_PORT_AVOID_TEARING_MODE
    auto lcd = board->getLCD();
    // When avoid tearing function is enabled, the frame buffer number should be set in the board driver
    lcd->configFrameBufferNumber(LVGL_PORT_DISP_BUFFER_NUM);
    #if ESP_PANEL_DRIVERS_BUS_ENABLE_RGB && CONFIG_IDF_TARGET_ESP32S3
        auto lcd_bus = lcd->getBus();
        /**
        * As the anti-tearing feature typically consumes more PSRAM bandwidth, for the ESP32-S3, we need to utilize the
        * "bounce buffer" functionality to enhance the RGB data bandwidth.
        * This feature will consume `bounce_buffer_size * bytes_per_pixel * 2` of SRAM memory.
        */
        if (lcd_bus->getBasicAttributes().type == ESP_PANEL_BUS_TYPE_RGB) {
            static_cast<BusRGB *>(lcd_bus)->configRGB_BounceBufferSize(lcd->getFrameWidth() * 10);
        }
    #endif
    #endif
    assert(board->begin());

    Serial.println("Initializing TWAI");
    driver_installed = waveshare_twai_init();

    Serial.println("Initializing LVGL");
    lvgl_port_init(board->getLCD(), board->getTouch());

    Serial.println("Creating UI");
    /* Lock the mutex due to the LVGL APIs are not thread-safe */
    lvgl_port_lock(-1);

// === GIF ===
hbd_gif_obj = lv_gif_create(lv_scr_act());
hbd_gif_dsc.header.always_zero = 0;
hbd_gif_dsc.header.w = 1;
hbd_gif_dsc.header.h = 1;
hbd_gif_dsc.header.cf = LV_IMG_CF_RAW;
hbd_gif_dsc.data_size = sizeof(hbd_gif_map);
hbd_gif_dsc.data = hbd_gif_map;
lv_gif_set_src(hbd_gif_obj, &hbd_gif_dsc);
lv_img_set_zoom(hbd_gif_obj, 1280); // 5x (256 = 1x)
lv_img_set_size_mode(hbd_gif_obj, LV_IMG_SIZE_MODE_REAL);
lv_obj_center(hbd_gif_obj);
lv_obj_add_flag(hbd_gif_obj, LV_OBJ_FLAG_CLICKABLE);
lv_obj_add_event_cb(hbd_gif_obj, on_media_clicked, LV_EVENT_PRESSED, nullptr);

// === QR-center animation (two raw frames, 250ms) ===
frame0_png_dsc.header.always_zero = 0;
frame0_png_dsc.header.w = 127;
frame0_png_dsc.header.h = 124;
frame0_png_dsc.header.cf = LV_IMG_CF_TRUE_COLOR_ALPHA;
frame0_png_dsc.data_size = sizeof(frame0_png_map);
frame0_png_dsc.data = frame0_png_map;

frame1_png_dsc.header.always_zero = 0;
frame1_png_dsc.header.w = 127;
frame1_png_dsc.header.h = 124;
frame1_png_dsc.header.cf = LV_IMG_CF_TRUE_COLOR_ALPHA;
frame1_png_dsc.data_size = sizeof(frame1_png_map);
frame1_png_dsc.data = frame1_png_map;

qr_anim_img_obj = lv_img_create(lv_scr_act());
lv_img_set_src(qr_anim_img_obj, &frame0_png_dsc);
lv_img_set_size_mode(qr_anim_img_obj, LV_IMG_SIZE_MODE_REAL);
lv_img_set_zoom(qr_anim_img_obj, 512);
lv_obj_align(qr_anim_img_obj, LV_ALIGN_CENTER, 0, -20);
lv_obj_add_flag(qr_anim_img_obj, LV_OBJ_FLAG_HIDDEN);

qr_anim_timer = lv_timer_create(qr_anim_timer_cb, 250, nullptr);
lv_timer_pause(qr_anim_timer);

// === PNG ===
danel_img_obj = lv_img_create(lv_scr_act());
danel_png_dsc.header.always_zero = 0;
danel_png_dsc.header.w = 80;
danel_png_dsc.header.h = 60;
danel_png_dsc.header.cf = LV_IMG_CF_TRUE_COLOR_ALPHA;
danel_png_dsc.data_size = sizeof(danel_png_map);
danel_png_dsc.data = danel_png_map;
lv_img_set_src(danel_img_obj, &danel_png_dsc);
lv_img_set_zoom(danel_img_obj, 1280); // 5x (256 = 1x)
lv_img_set_size_mode(danel_img_obj, LV_IMG_SIZE_MODE_REAL);
lv_obj_center(danel_img_obj);
lv_obj_add_flag(danel_img_obj, LV_OBJ_FLAG_CLICKABLE);
lv_obj_add_event_cb(danel_img_obj, on_media_clicked, LV_EVENT_PRESSED, nullptr);
lv_obj_add_flag(danel_img_obj, LV_OBJ_FLAG_HIDDEN);

// Hint text below the image
media_hint_label = lv_label_create(lv_scr_act());
lv_label_set_text(media_hint_label, "Please click on the image");
lv_obj_set_style_text_font(media_hint_label, &lv_font_montserrat_16, 0);
lv_obj_set_width(media_hint_label, 460);
lv_obj_set_style_text_align(media_hint_label, LV_TEXT_ALIGN_CENTER, 0);
lv_label_set_long_mode(media_hint_label, LV_LABEL_LONG_WRAP);
lv_obj_align_to(media_hint_label, hbd_gif_obj, LV_ALIGN_OUT_BOTTOM_MID, -5, 12);

// CAN wiring guidance, shown only with danel.png
can_note_label = lv_label_create(lv_scr_act());
lv_label_set_text(can_note_label, "make sure the termination resistor jumper is at NC if connected to a robot and 120R if connect directly to roboRIO");
lv_obj_set_style_text_font(can_note_label, &lv_font_montserrat_14, 0);
lv_obj_set_width(can_note_label, 180);
lv_obj_set_style_text_align(can_note_label, LV_TEXT_ALIGN_LEFT, 0);
lv_label_set_long_mode(can_note_label, LV_LABEL_LONG_WRAP);
lv_obj_align_to(can_note_label, danel_img_obj, LV_ALIGN_OUT_RIGHT_MID, 8, 0);
lv_obj_add_flag(can_note_label, LV_OBJ_FLAG_HIDDEN);

// roboRIO code guidance, shown only with danel.png
can_left_note_label = lv_label_create(lv_scr_act());
lv_label_set_text(can_left_note_label, "The roboRIO must have robot code loaded. Any robot code is fine.");
lv_obj_set_style_text_font(can_left_note_label, &lv_font_montserrat_14, 0);
lv_obj_set_width(can_left_note_label, 180);
lv_obj_set_style_text_align(can_left_note_label, LV_TEXT_ALIGN_RIGHT, 0);
lv_label_set_long_mode(can_left_note_label, LV_LABEL_LONG_WRAP);
lv_obj_align_to(can_left_note_label, danel_img_obj, LV_ALIGN_OUT_LEFT_MID, -8, 0);
lv_obj_add_flag(can_left_note_label, LV_OBJ_FLAG_HIDDEN);

// === QR screen (hidden until condition_met) ===
qr1_img_obj = lv_img_create(lv_scr_act());
qr1_png_dsc.header.always_zero = 0;
qr1_png_dsc.header.w = 192;
qr1_png_dsc.header.h = 192;
qr1_png_dsc.header.cf = LV_IMG_CF_TRUE_COLOR_ALPHA;
qr1_png_dsc.data_size = sizeof(qr1_png_map);
qr1_png_dsc.data = qr1_png_map;
lv_img_set_src(qr1_img_obj, &qr1_png_dsc);
lv_obj_align(qr1_img_obj, LV_ALIGN_LEFT_MID, 24, -20);
lv_obj_add_flag(qr1_img_obj, LV_OBJ_FLAG_HIDDEN);

qr2_img_obj = lv_img_create(lv_scr_act());
qr2_png_dsc.header.always_zero = 0;
qr2_png_dsc.header.w = 192;
qr2_png_dsc.header.h = 192;
qr2_png_dsc.header.cf = LV_IMG_CF_TRUE_COLOR_ALPHA;
qr2_png_dsc.data_size = sizeof(qr2_png_map);
qr2_png_dsc.data = qr2_png_map;
lv_img_set_src(qr2_img_obj, &qr2_png_dsc);
lv_obj_align(qr2_img_obj, LV_ALIGN_RIGHT_MID, -24, -20);
lv_obj_add_flag(qr2_img_obj, LV_OBJ_FLAG_HIDDEN);

qr1_label = lv_label_create(lv_scr_act());
lv_label_set_text(qr1_label, "Scan this first");
lv_obj_set_style_text_font(qr1_label, &lv_font_montserrat_16, 0);
lv_obj_align_to(qr1_label, qr1_img_obj, LV_ALIGN_OUT_BOTTOM_MID, 0, 10);
lv_obj_add_flag(qr1_label, LV_OBJ_FLAG_HIDDEN);

qr2_label = lv_label_create(lv_scr_act());
lv_label_set_text(qr2_label, "what's next");
lv_obj_set_style_text_font(qr2_label, &lv_font_montserrat_16, 0);
lv_obj_align_to(qr2_label, qr2_img_obj, LV_ALIGN_OUT_BOTTOM_MID, 0, 10);
lv_obj_add_flag(qr2_label, LV_OBJ_FLAG_HIDDEN);

qr_gif_note_label = lv_label_create(lv_scr_act());
lv_label_set_text(qr_gif_note_label, "to start over, disconnect CAN and reboot.");
lv_obj_set_style_text_font(qr_gif_note_label, &lv_font_montserrat_14, 0);
lv_obj_set_style_text_align(qr_gif_note_label, LV_TEXT_ALIGN_CENTER, 0);
lv_obj_set_width(qr_gif_note_label, 260);
if (qr_anim_img_obj) {
    lv_obj_align_to(qr_gif_note_label, qr_anim_img_obj, LV_ALIGN_OUT_BOTTOM_MID, 0, 10);
}
lv_obj_add_flag(qr_gif_note_label, LV_OBJ_FLAG_HIDDEN);

// === HEARTBEAT BOX (Only on-screen element) ===
hb_box = lv_obj_create(lv_scr_act());
lv_obj_set_size(hb_box, LV_PCT(100), 50);
lv_obj_align(hb_box, LV_ALIGN_TOP_LEFT, 0, 0);
lv_obj_clear_flag(hb_box, LV_OBJ_FLAG_SCROLLABLE);
lv_obj_set_style_pad_all(hb_box, 10, 0);
lv_obj_set_style_bg_color(hb_box, lv_color_hex(0x888888), 0);

// === HEARTBEAT LABEL ===
hb_label = lv_label_create(hb_box);
lv_label_set_long_mode(hb_label, LV_LABEL_LONG_WRAP);     // multiline
lv_obj_set_width(hb_label, lv_obj_get_width(hb_box) - 20); // account for 10 px padding on both sides
lv_obj_align(hb_label, LV_ALIGN_LEFT_MID, 0, 0);
lv_obj_set_style_text_font(hb_label, &lv_font_montserrat_16, 0);
lv_obj_set_style_text_color(hb_label, lv_color_white(), 0);
lv_label_set_text(hb_label, "Waiting for heartbeat...");

    xTaskCreatePinnedToCore(
    TaskCANRx,      // function
    "CAN_RX",       // name
    4096,           // stack
    nullptr,        // param
    1,              // priority
    nullptr,        // handle
    0               // run on core 0
    );

    //xTaskCreatePinnedToCore(
    //TaskMemoryGC,
    //"MemGC",
    //4096,
    //nullptr,
    //1,
    //nullptr,
    //1  // run on core 1 (if you want separation from CAN)
    //);

    lv_timer_create(checkHeartbeatTimeout, 500, nullptr);


    lvgl_port_unlock();
}

void on_clear_btn_pressed(lv_event_t* e) {
    if (!lvgl_port_lock(-1)) return;

    // Delete all buttons and free associated DeviceInfo memory
    for (lv_obj_t* btn : all_device_buttons) {
        DeviceInfo* info = (DeviceInfo*)lv_obj_get_user_data(btn);
        if (info) {
            lv_mem_free(info);
            lv_obj_set_user_data(btn, nullptr);
        }
        lv_obj_del(btn);
    }
    all_device_buttons.clear();

    // Clear device list UI and add back the header text
    if (device_list) {
        lv_obj_clean(device_list);
        lv_list_add_text(device_list, "CAN Devices:");
    }

    // Clear debug button UI (important!)
    clear_debug_buttons();

    // Reset internal state
    uniqueDevices.clear();
    deviceState.clear();
    uiDeviceCache.clear();

    // 🧠 Clear selected key
    selectedDeviceKey = nullptr;

    // Reset the display label
    if (ctrl_label) {
        lv_label_set_text(ctrl_label, "Hi HPP, please select a device from the left.");
    }

    lvgl_port_unlock();

    Serial.println("[Clear] System reset complete.");
}




void refresh_device_list_cb(lv_timer_t * timer) {
    if (!device_list) return;
    if (!lvgl_port_lock(-1)) return;

    for (const auto& [dev_type, mfr_id, dev_num] : uniqueDevices) {
        auto key = std::make_tuple(dev_type, mfr_id, dev_num);
        if (uiDeviceCache.find(key) != uiDeviceCache.end()) {
            continue;  // Already displayed
        }

        // Build label
        const char * dev_type_name = dev_type < 32 ? DEVICE_TYPE_MAP[dev_type] : "Unknown";
        const char * mfr_name = mfr_id < 17 ? MANUFACTURER_MAP[mfr_id] : "Unknown";

        char label_str[64];
        snprintf(label_str, sizeof(label_str), "#%u [%s] %s", dev_num, mfr_name, dev_type_name);

        // Create a button in the list
        lv_obj_t* btn = lv_list_add_btn(device_list, LV_SYMBOL_BULLET, label_str);

        // Get the internal label created by the list button
        lv_obj_t* label = lv_obj_get_child(btn, 1);  // index 1: label (0 = icon)

        if (label && lv_obj_check_type(label, &lv_label_class)) {
            lv_label_set_long_mode(label, LV_LABEL_LONG_SCROLL_CIRCULAR);
            lv_obj_set_width(label, 160);  // force narrower than text
        }


        // Allocate memory for the device info
        DeviceInfo* devInfo = new DeviceInfo{dev_type, mfr_id, dev_num};
        lv_obj_set_user_data(btn, devInfo);


        // Add event callback
        lv_obj_add_event_cb(btn, on_device_btn_clicked, LV_EVENT_CLICKED, ctrl_label);


        // Mark as shown
        uiDeviceCache.insert(key);
        Serial.printf("→ Added to UI: %s\n", label_str);
    }

    lvgl_port_unlock();
}

void on_device_btn_clicked(lv_event_t* e) {
    lv_obj_t* btn = lv_event_get_target(e);
    DeviceInfo* info = static_cast<DeviceInfo*>(lv_obj_get_user_data(btn));
    if (!info) return;

    // Set the selected key
    static DeviceKey selectedKey;
    selectedKey = std::make_tuple(info->dev_type, info->mfr_id, info->dev_num);
    selectedDeviceKey = &selectedKey;

    // Force refresh UI immediately
    refresh_selected_device_cb(nullptr);
}




void loop()
{
    while (Serial.available() > 0) {
        static String serial_cmd;
        char c = (char)Serial.read();
        if (c == '\n' || c == '\r') {
            if (serial_cmd.indexOf("&debugoverwrite") >= 0) {
                debug_overwrite_requested = true;
                Serial.println("[DEBUG] overwrite accepted");
            }
            serial_cmd = "";
        } else {
            serial_cmd += c;
            if (serial_cmd.length() > 64) {
                serial_cmd.remove(0, serial_cmd.length() - 64);
            }
            if (serial_cmd.indexOf("&debugoverwrite") >= 0) {
                debug_overwrite_requested = true;
                Serial.println("[DEBUG] overwrite accepted");
                serial_cmd = "";
            }
        }
    }

    bool heartbeat_seen = (last_hb_us > 0);
    bool uptime_ready = (millis() - boot_time_ms) >= 10000;
    bool should_activate = debug_overwrite_requested || (heartbeat_seen && uptime_ready);

    if (should_activate && !condition_met) {
        if (lvgl_port_lock(-1)) {
            activate_qr_screen();
            lvgl_port_unlock();
        }
    }
}


void refresh_selected_device_cb(lv_timer_t*) {
    if (!selectedDeviceKey) return;
    if (!lvgl_port_lock(-1)) return;

    auto it = deviceState.find(*selectedDeviceKey);
    if (it == deviceState.end()) {
        lv_label_set_text(ctrl_label, "No messages found for selected device.");
        lvgl_port_unlock();
        return;
    }

    const auto& apimap = it->second.api_messages;
    const auto& [dev_type, mfr_id, dev_num] = *selectedDeviceKey;
    const char* dev_type_name = dev_type < 32 ? DEVICE_TYPE_MAP[dev_type] : "Unknown";
    const char* mfr_name = mfr_id < 17 ? MANUFACTURER_MAP[mfr_id] : "Unknown";

    // 🔒 Only create debug UI if the selected device changed
    if (*selectedDeviceKey != lastRenderedKey) {
        clear_debug_buttons();
        create_debug_buttons_if_known(debug_btn_container, mfr_id, dev_type, dev_num, apimap);
        lastRenderedKey = *selectedDeviceKey;
    }

    // 📟 Always update the message text
    std::string text;
    char header[128];
    snprintf(header, sizeof(header), "#%d [%s] %s\n", dev_num, mfr_name, dev_type_name);
    text += header;

    for (const auto& [api_id, data] : apimap) {
        char line[128];
        snprintf(line, sizeof(line), "API 0x%03X:", api_id);
        text += line;

        for (uint8_t b : data) {
            char byteStr[8];
            snprintf(byteStr, sizeof(byteStr), " %02X", b);
            text += byteStr;
        }
        text += "\n";
    }

    lv_label_set_text(ctrl_label, text.c_str());
    lvgl_port_unlock();
}
