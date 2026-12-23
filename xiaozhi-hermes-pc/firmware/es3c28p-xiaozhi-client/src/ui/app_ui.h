#pragma once

#include <Arduino.h>
#include <lvgl.h>
#include <functional>
#include "drivers/display_ili9341.h"
#include "drivers/touch_ft6336.h"
#include "drivers/audio_es8311.h"
#include "config/device_config.h"
#include "net/xiaozhi_client.h"

class AppUI {
public:
    using TalkCallback = std::function<void(bool talking)>;

    bool begin(DisplayILI9341& disp,
               TouchFT6336& touch,
               AudioES8311& audio,
               DeviceConfig& cfg,
               DeviceConfigStore& store,
               XiaoZhiNetClient& net);
    void tick();
    void setTalkCallback(TalkCallback cb) { _onTalkToggle = cb; }
    void setAssistantReply(const String& text);
    void setTalkState(bool talking);
    bool isTalking() const { return _talking; }

    void openDrawer();
    void closeDrawer();

private:
    enum class GestureMode {
        NONE,
        PULL_DOWN_OPEN,
        PULL_UP_CLOSE
    };

    DisplayILI9341* _disp = nullptr;
    TouchFT6336* _touch = nullptr;
    AudioES8311* _audio = nullptr;
    DeviceConfig* _cfg = nullptr;
    DeviceConfigStore* _store = nullptr;
    XiaoZhiNetClient* _net = nullptr;
    TalkCallback _onTalkToggle;

    lv_disp_draw_buf_t _drawBuf{};
    lv_color_t* _buf1 = nullptr;
    lv_disp_drv_t _dispDrv{};
    lv_indev_drv_t _indevDrv{};

    lv_obj_t* _mainPage = nullptr;
    lv_obj_t* _lblReply = nullptr;
    lv_obj_t* _btnTalk = nullptr;
    lv_obj_t* _lblTalk = nullptr;

    lv_obj_t* _drawer = nullptr;
    lv_obj_t* _drawerBody = nullptr;
    lv_obj_t* _lblNetStatus = nullptr;
    lv_obj_t* _ddSsid = nullptr;
    lv_obj_t* _taPass = nullptr;
    lv_obj_t* _taWsUrl = nullptr;
    lv_obj_t* _kb = nullptr;

    bool _talking = false;
    bool _drawerOpen = false;
    bool _touchWasDown = false;
    int16_t _touchStartY = 0;
    int16_t _touchLastY = 0;
    GestureMode _gesture = GestureMode::NONE;

    NetState _prevNetState = NetState::OFFLINE;
    unsigned long _lastUiUpdate = 0;

    void buildMainScreen(lv_obj_t* parent);
    void buildSetupDrawer(lv_obj_t* scr);
    void scanWifiToDropdown();
    void showKeyboardFor(lv_obj_t* ta);

    static void lvFlushCb(lv_disp_drv_t* drv, const lv_area_t* area, lv_color_t* color_p);
    static void lvTouchCb(lv_indev_drv_t* drv, lv_indev_data_t* data);
};
