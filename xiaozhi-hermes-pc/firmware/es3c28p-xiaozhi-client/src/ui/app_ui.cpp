#include "app_ui.h"
#include "board_pins.h"

static AppUI* g_uiInstance = nullptr;

void AppUI::lvFlushCb(lv_disp_drv_t* drv, const lv_area_t* area, lv_color_t* color_p) {
    auto* self = (AppUI*)drv->user_data;
    self->_disp->pushPixels(area->x1, area->y1, area->x2, area->y2, (const uint16_t*)color_p);
    lv_disp_flush_ready(drv);
}

void AppUI::openDrawer() {
    if (_drawerOpen) return;
    _drawerOpen = true;
    if (_drawer) lv_obj_set_y(_drawer, 0);
}

void AppUI::closeDrawer() {
    if (!_drawerOpen) return;
    _drawerOpen = false;
    if (_kb) lv_obj_add_flag(_kb, LV_OBJ_FLAG_HIDDEN);
    if (_drawer) lv_obj_set_y(_drawer, -LCD_HEIGHT);
}

void AppUI::lvTouchCb(lv_indev_drv_t* drv, lv_indev_data_t* data) {
    auto* self = (AppUI*)drv->user_data;
    TouchPoint pt = self->_touch->read();

    if (pt.touched) {
        if (!self->_touchWasDown) {
            self->_touchWasDown = true;
            self->_touchStartY = (int16_t)pt.y;
            self->_touchLastY = (int16_t)pt.y;
            self->_gesture = GestureMode::NONE;

            if (!self->_drawerOpen && pt.y <= 56) {
                self->_gesture = GestureMode::PULL_DOWN_OPEN;
            } else if (self->_drawerOpen && pt.y >= 272 &&
                       (!self->_kb || lv_obj_has_flag(self->_kb, LV_OBJ_FLAG_HIDDEN))) {
                self->_gesture = GestureMode::PULL_UP_CLOSE;
            }
        } else {
            self->_touchLastY = (int16_t)pt.y;
        }

        if (self->_gesture != GestureMode::NONE) {
            data->state = LV_INDEV_STATE_REL;
            return;
        }

        data->state = LV_INDEV_STATE_PR;
        data->point.x = pt.x;
        data->point.y = pt.y;
    } else {
        if (self->_touchWasDown) {
            int16_t dy = self->_touchLastY - self->_touchStartY;
            if (self->_gesture == GestureMode::PULL_DOWN_OPEN) {
                if (dy >= 28 || (abs(dy) <= 8 && self->_touchStartY <= 26)) {
                    self->openDrawer();
                }
            } else if (self->_gesture == GestureMode::PULL_UP_CLOSE) {
                if (dy <= -24 || (abs(dy) <= 8 && self->_touchStartY >= 288)) {
                    self->closeDrawer();
                }
            }
            self->_touchWasDown = false;
            self->_gesture = GestureMode::NONE;
        }
        data->state = LV_INDEV_STATE_REL;
    }
}

static lv_obj_t* make_btn(lv_obj_t* parent, const char* text, lv_coord_t w, lv_coord_t h, uint32_t colorHex) {
    lv_obj_t* btn = lv_btn_create(parent);
    lv_obj_set_size(btn, w, h);
    lv_obj_set_style_bg_color(btn, lv_color_hex(colorHex), 0);
    lv_obj_set_style_radius(btn, 8, 0);
    lv_obj_t* lbl = lv_label_create(btn);
    lv_label_set_text(lbl, text);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_12, 0);
    lv_obj_center(lbl);
    return btn;
}

bool AppUI::begin(DisplayILI9341& disp,
                  TouchFT6336& touch,
                  AudioES8311& audio,
                  DeviceConfig& cfg,
                  DeviceConfigStore& store,
                  XiaoZhiNetClient& net) {
    g_uiInstance = this;
    _disp = &disp;
    _touch = &touch;
    _audio = &audio;
    _cfg = &cfg;
    _store = &store;
    _net = &net;

    lv_init();

    const size_t bufPixels = LCD_WIDTH * 40;
    _buf1 = (lv_color_t*)heap_caps_malloc(bufPixels * sizeof(lv_color_t), MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (!_buf1) {
        _buf1 = (lv_color_t*)ps_malloc(bufPixels * sizeof(lv_color_t));
    }
    if (!_buf1) return false;

    lv_disp_draw_buf_init(&_drawBuf, _buf1, nullptr, bufPixels);

    lv_disp_drv_init(&_dispDrv);
    _dispDrv.hor_res = LCD_WIDTH;
    _dispDrv.ver_res = LCD_HEIGHT;
    _dispDrv.flush_cb = lvFlushCb;
    _dispDrv.draw_buf = &_drawBuf;
    _dispDrv.user_data = this;
    lv_disp_drv_register(&_dispDrv);

    lv_indev_drv_init(&_indevDrv);
    _indevDrv.type = LV_INDEV_TYPE_POINTER;
    _indevDrv.read_cb = lvTouchCb;
    _indevDrv.user_data = this;
    lv_indev_drv_register(&_indevDrv);

    lv_obj_t* scr = lv_scr_act();
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x0F172A), 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    buildMainScreen(scr);
    buildSetupDrawer(scr);
    _prevNetState = _net->state();

    _kb = lv_keyboard_create(scr);
    lv_obj_set_size(_kb, LCD_WIDTH, 138);
    lv_obj_align(_kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_add_flag(_kb, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(_kb, [](lv_event_t* e) {
        auto* self = (AppUI*)lv_event_get_user_data(e);
        lv_event_code_t code = lv_event_get_code(e);
        if (code == LV_EVENT_READY || code == LV_EVENT_CANCEL) {
            lv_obj_add_flag(self->_kb, LV_OBJ_FLAG_HIDDEN);
        }
    }, LV_EVENT_ALL, this);

    return true;
}

void AppUI::showKeyboardFor(lv_obj_t* ta) {
    if (!_kb || !ta) return;
    lv_obj_scroll_to_view(ta, LV_ANIM_OFF);
    lv_keyboard_set_textarea(_kb, ta);
    lv_obj_clear_flag(_kb, LV_OBJ_FLAG_HIDDEN);
}

void AppUI::buildMainScreen(lv_obj_t* parent) {
    _mainPage = lv_obj_create(parent);
    lv_obj_set_size(_mainPage, LCD_WIDTH, LCD_HEIGHT);
    lv_obj_align(_mainPage, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(_mainPage, lv_color_hex(0x0F172A), 0);
    lv_obj_set_style_border_width(_mainPage, 0, 0);
    lv_obj_set_style_radius(_mainPage, 0, 0);
    lv_obj_set_style_pad_all(_mainPage, 10, 0);
    lv_obj_set_scroll_dir(_mainPage, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(_mainPage, LV_SCROLLBAR_MODE_AUTO);

    // Subtle top pull-down handle pill
    lv_obj_t* pill = lv_obj_create(_mainPage);
    lv_obj_set_size(pill, 48, 5);
    lv_obj_align(pill, LV_ALIGN_TOP_MID, 0, -2);
    lv_obj_set_style_radius(pill, 3, 0);
    lv_obj_set_style_border_width(pill, 0, 0);
    lv_obj_set_style_bg_color(pill, lv_color_hex(0x475569), 0);
    lv_obj_clear_flag(pill, LV_OBJ_FLAG_CLICKABLE);

    _lblReply = lv_label_create(_mainPage);
    lv_obj_set_width(_lblReply, LCD_WIDTH - 24);
    lv_label_set_long_mode(_lblReply, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_color(_lblReply, lv_color_hex(0xE2E8F0), 0);
    lv_obj_set_style_text_font(_lblReply, &lv_font_montserrat_12, 0);
    lv_label_set_text(_lblReply, "XiaoZhi Ready.");
    lv_obj_align(_lblReply, LV_ALIGN_TOP_MID, 0, 16);

    _btnTalk = lv_btn_create(_mainPage);
    lv_obj_set_size(_btnTalk, 128, 76);
    lv_obj_align(_btnTalk, LV_ALIGN_TOP_MID, 0, 86);
    lv_obj_set_style_radius(_btnTalk, 38, 0);
    lv_obj_set_style_bg_color(_btnTalk, lv_color_hex(0x2563EB), 0);

    _lblTalk = lv_label_create(_btnTalk);
    lv_label_set_text(_lblTalk, "Tap to Talk");
    lv_obj_center(_lblTalk);

    lv_obj_add_event_cb(_btnTalk, [](lv_event_t* e) {
        auto* self = (AppUI*)lv_event_get_user_data(e);
        bool nextState = !self->_talking;
        self->setTalkState(nextState);
        if (self->_onTalkToggle) {
            self->_onTalkToggle(nextState);
        }
    }, LV_EVENT_CLICKED, this);

    const char* labels[4] = {"Browser", "Vol -", "Vol +", "Lock PC"};
    const char* cmds[4] = {"open browser", "volume down", "volume up", "lock pc"};
    for (int i = 0; i < 4; i++) {
        lv_obj_t* b = make_btn(_mainPage, labels[i], 104, 40, 0x334155);
        int col = i % 2;
        int row = i / 2;
        lv_obj_align(b, LV_ALIGN_TOP_LEFT, col * 110 + 2, 190 + row * 48);
        lv_obj_set_user_data(b, (void*)cmds[i]);
        lv_obj_add_event_cb(b, [](lv_event_t* e) {
            auto* self = g_uiInstance;
            const char* cmd = (const char*)lv_obj_get_user_data(lv_event_get_target(e));
            if (self->_net->sendTextCommand(cmd)) {
                self->setAssistantReply(String("Sent: ") + cmd);
            } else {
                self->setAssistantReply(String("Server offline: ") + cmd);
            }
        }, LV_EVENT_CLICKED, nullptr);
    }
}

void AppUI::scanWifiToDropdown() {
    if (!_ddSsid) return;
    if (_lblNetStatus) lv_label_set_text(_lblNetStatus, "Scanning Wi-Fi...");
    lv_timer_handler();

    wifi_mode_t prevMode = WiFi.getMode();
    if (prevMode == WIFI_AP || prevMode == WIFI_OFF) {
        WiFi.mode(WIFI_AP_STA);
        delay(50);
    }

    int n = WiFi.scanNetworks(false, false);
    String opts;
    if (n > 0) {
        int limit = min(n, 15);
        for (int i = 0; i < limit; i++) {
            String s = WiFi.SSID(i);
            s.replace("\n", " ");
            if (s.length() == 0) continue;
            if (opts.length() > 0) opts += "\n";
            opts += s;
        }
    }
    WiFi.scanDelete();

    if (opts.length() == 0) opts = "(no Wi-Fi found)";
    lv_dropdown_set_options(_ddSsid, opts.c_str());
}

void AppUI::buildSetupDrawer(lv_obj_t* scr) {
    _drawer = lv_obj_create(scr);
    lv_obj_set_size(_drawer, LCD_WIDTH, LCD_HEIGHT);
    lv_obj_set_pos(_drawer, 0, -LCD_HEIGHT);
    lv_obj_set_style_bg_color(_drawer, lv_color_hex(0x111827), 0);
    lv_obj_set_style_border_width(_drawer, 0, 0);
    lv_obj_set_style_radius(_drawer, 0, 0);
    lv_obj_set_style_pad_all(_drawer, 0, 0);
    lv_obj_clear_flag(_drawer, LV_OBJ_FLAG_SCROLLABLE);

    _drawerBody = lv_obj_create(_drawer);
    lv_obj_set_size(_drawerBody, LCD_WIDTH, LCD_HEIGHT);
    lv_obj_align(_drawerBody, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_style_bg_color(_drawerBody, lv_color_hex(0x111827), 0);
    lv_obj_set_style_border_width(_drawerBody, 0, 0);
    lv_obj_set_style_radius(_drawerBody, 0, 0);
    lv_obj_set_style_pad_hor(_drawerBody, 10, 0);
    lv_obj_set_style_pad_ver(_drawerBody, 8, 0);
    lv_obj_set_scroll_dir(_drawerBody, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(_drawerBody, LV_SCROLLBAR_MODE_AUTO);

    // Network status inside Setup
    _lblNetStatus = lv_label_create(_drawerBody);
    lv_obj_set_width(_lblNetStatus, 216);
    lv_label_set_long_mode(_lblNetStatus, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_color(_lblNetStatus, lv_color_hex(0x38BDF8), 0);
    lv_obj_set_style_text_font(_lblNetStatus, &lv_font_montserrat_12, 0);
    lv_label_set_text(_lblNetStatus, (_net->statusText() + " | " + _net->ipText()).c_str());
    lv_obj_align(_lblNetStatus, LV_ALIGN_TOP_LEFT, 0, 0);

    // Wi-Fi SSID dropdown
    _ddSsid = lv_dropdown_create(_drawerBody);
    lv_obj_set_size(_ddSsid, 216, 36);
    lv_dropdown_set_options(_ddSsid, _cfg->wifiSsid.length() ? _cfg->wifiSsid.c_str() : "(tap Scan)");
    lv_obj_align(_ddSsid, LV_ALIGN_TOP_LEFT, 0, 26);

    // Password + Scan
    _taPass = lv_textarea_create(_drawerBody);
    lv_obj_set_size(_taPass, 144, 36);
    lv_textarea_set_one_line(_taPass, true);
    lv_textarea_set_password_mode(_taPass, false);
    lv_textarea_set_placeholder_text(_taPass, "Password");
    if (_cfg->wifiPass.length() > 0) lv_textarea_set_text(_taPass, _cfg->wifiPass.c_str());
    lv_obj_align(_taPass, LV_ALIGN_TOP_LEFT, 0, 70);
    lv_obj_add_event_cb(_taPass, [](lv_event_t* e) {
        auto* self = (AppUI*)lv_event_get_user_data(e);
        self->showKeyboardFor(self->_taPass);
    }, LV_EVENT_CLICKED, this);

    lv_obj_t* bScan = make_btn(_drawerBody, "Scan", 66, 36, 0x0EA5E9);
    lv_obj_align(bScan, LV_ALIGN_TOP_LEFT, 150, 70);
    lv_obj_add_event_cb(bScan, [](lv_event_t* e) {
        auto* self = (AppUI*)lv_event_get_user_data(e);
        self->scanWifiToDropdown();
    }, LV_EVENT_CLICKED, this);

    // Connect + AP Mode
    lv_obj_t* bConn = make_btn(_drawerBody, "Connect", 105, 36, 0x10B981);
    lv_obj_align(bConn, LV_ALIGN_TOP_LEFT, 0, 114);
    lv_obj_add_event_cb(bConn, [](lv_event_t* e) {
        auto* self = (AppUI*)lv_event_get_user_data(e);
        char ssidBuf[64] = {0};
        lv_dropdown_get_selected_str(self->_ddSsid, ssidBuf, sizeof(ssidBuf));
        String ssid(ssidBuf);
        if (ssid.startsWith("(")) return;
        self->_cfg->wifiSsid = ssid;
        self->_cfg->wifiPass = String(lv_textarea_get_text(self->_taPass));
        self->_store->save(*self->_cfg);
        self->_net->connectWiFi();
        if (self->_kb) lv_obj_add_flag(self->_kb, LV_OBJ_FLAG_HIDDEN);
    }, LV_EVENT_CLICKED, this);

    lv_obj_t* bAp = make_btn(_drawerBody, "AP Mode", 105, 36, 0xF59E0B);
    lv_obj_align(bAp, LV_ALIGN_TOP_LEFT, 111, 114);
    lv_obj_add_event_cb(bAp, [](lv_event_t* e) {
        auto* self = (AppUI*)lv_event_get_user_data(e);
        self->_net->startSetupAP();
        if (self->_kb) lv_obj_add_flag(self->_kb, LV_OBJ_FLAG_HIDDEN);
    }, LV_EVENT_CLICKED, this);

    // Server WS URL + Save WS
    _taWsUrl = lv_textarea_create(_drawerBody);
    lv_obj_set_size(_taWsUrl, 144, 36);
    lv_textarea_set_one_line(_taWsUrl, true);
    lv_textarea_set_placeholder_text(_taWsUrl, "ws://192.168.1.50:8000/xiaozhi/v1/");
    if (_cfg->wsUrl.length() > 0) lv_textarea_set_text(_taWsUrl, _cfg->wsUrl.c_str());
    lv_obj_align(_taWsUrl, LV_ALIGN_TOP_LEFT, 0, 158);
    lv_obj_add_event_cb(_taWsUrl, [](lv_event_t* e) {
        auto* self = (AppUI*)lv_event_get_user_data(e);
        self->showKeyboardFor(self->_taWsUrl);
    }, LV_EVENT_CLICKED, this);

    lv_obj_t* bWs = make_btn(_drawerBody, "Save WS", 66, 36, 0x0284C7);
    lv_obj_align(bWs, LV_ALIGN_TOP_LEFT, 150, 158);
    lv_obj_add_event_cb(bWs, [](lv_event_t* e) {
        auto* self = (AppUI*)lv_event_get_user_data(e);
        self->_cfg->wsUrl = String(lv_textarea_get_text(self->_taWsUrl));
        self->_cfg->wsUrl.trim();
        self->_store->save(*self->_cfg);
        if (self->_kb) lv_obj_add_flag(self->_kb, LV_OBJ_FLAG_HIDDEN);
        if (self->_cfg->wsUrl.length() > 0) {
            self->_net->connectWebSocket();
        } else {
            self->_net->disconnectWebSocket();
        }
    }, LV_EVENT_CLICKED, this);

    // Volume slider
    lv_obj_t* lVol = lv_label_create(_drawerBody);
    lv_label_set_text(lVol, "Vol");
    lv_obj_set_style_text_color(lVol, lv_color_hex(0x94A3B8), 0);
    lv_obj_set_style_text_font(lVol, &lv_font_montserrat_12, 0);
    lv_obj_align(lVol, LV_ALIGN_TOP_LEFT, 0, 208);

    lv_obj_t* sVol = lv_slider_create(_drawerBody);
    lv_obj_set_size(sVol, 168, 14);
    lv_slider_set_range(sVol, 0, 100);
    lv_slider_set_value(sVol, _cfg->volume, LV_ANIM_OFF);
    lv_obj_align(sVol, LV_ALIGN_TOP_LEFT, 44, 210);
    lv_obj_add_event_cb(sVol, [](lv_event_t* e) {
        auto* self = (AppUI*)lv_event_get_user_data(e);
        int v = lv_slider_get_value(lv_event_get_target(e));
        self->_cfg->volume = (uint8_t)v;
        self->_audio->setVolume((uint8_t)v);
    }, LV_EVENT_VALUE_CHANGED, this);

    // Brightness slider
    lv_obj_t* lBri = lv_label_create(_drawerBody);
    lv_label_set_text(lBri, "Bri");
    lv_obj_set_style_text_color(lBri, lv_color_hex(0x94A3B8), 0);
    lv_obj_set_style_text_font(lBri, &lv_font_montserrat_12, 0);
    lv_obj_align(lBri, LV_ALIGN_TOP_LEFT, 0, 238);

    lv_obj_t* sBri = lv_slider_create(_drawerBody);
    lv_obj_set_size(sBri, 168, 14);
    lv_slider_set_range(sBri, 10, 100);
    lv_slider_set_value(sBri, _cfg->brightness, LV_ANIM_OFF);
    lv_obj_align(sBri, LV_ALIGN_TOP_LEFT, 44, 240);
    lv_obj_add_event_cb(sBri, [](lv_event_t* e) {
        auto* self = (AppUI*)lv_event_get_user_data(e);
        int v = lv_slider_get_value(lv_event_get_target(e));
        self->_cfg->brightness = (uint8_t)v;
        self->_disp->setBrightness((uint8_t)v);
    }, LV_EVENT_VALUE_CHANGED, this);
}

void AppUI::setAssistantReply(const String& text) {
    if (_lblReply) lv_label_set_text(_lblReply, text.c_str());
}

void AppUI::setTalkState(bool talking) {
    _talking = talking;
    if (_btnTalk && _lblTalk) {
        lv_obj_set_style_bg_color(_btnTalk, lv_color_hex(talking ? 0xEF4444 : 0x2563EB), 0);
        lv_label_set_text(_lblTalk, talking ? "Listening..." : "Tap to Talk");
    }
    rgbLedWrite(RGB_LED_PIN, 0, talking ? 24 : 8, talking ? 32 : 0);
}

void AppUI::tick() {
    lv_timer_handler();
    if (millis() - _lastUiUpdate > 150) {
        _lastUiUpdate = millis();
        _prevNetState = _net->state();
        if (_lblNetStatus) {
            String s = _net->statusText() + " | " + _net->ipText();
            lv_label_set_text(_lblNetStatus, s.c_str());
        }
    }
}
