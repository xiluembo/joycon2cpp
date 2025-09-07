#pragma once

#include <cstdint>
#include <cstring>

struct DS4_LIGHTBAR_COLOR {
    uint8_t Red;
    uint8_t Green;
    uint8_t Blue;
};

enum DS4_BUTTONS : uint16_t {
    DS4_BUTTON_THUMB_RIGHT    = 1 << 15,
    DS4_BUTTON_THUMB_LEFT     = 1 << 14,
    DS4_BUTTON_OPTIONS        = 1 << 13,
    DS4_BUTTON_SHARE          = 1 << 12,
    DS4_BUTTON_TRIGGER_RIGHT  = 1 << 11,
    DS4_BUTTON_TRIGGER_LEFT   = 1 << 10,
    DS4_BUTTON_SHOULDER_RIGHT = 1 << 9,
    DS4_BUTTON_SHOULDER_LEFT  = 1 << 8,
    DS4_BUTTON_TRIANGLE       = 1 << 7,
    DS4_BUTTON_CIRCLE         = 1 << 6,
    DS4_BUTTON_CROSS          = 1 << 5,
    DS4_BUTTON_SQUARE         = 1 << 4
};

enum DS4_SPECIAL_BUTTONS : uint8_t {
    DS4_SPECIAL_BUTTON_PS       = 1 << 0,
    DS4_SPECIAL_BUTTON_TOUCHPAD = 1 << 1
};

enum DS4_DPAD_DIRECTIONS : uint8_t {
    DS4_BUTTON_DPAD_NONE      = 0x8,
    DS4_BUTTON_DPAD_NORTHWEST = 0x7,
    DS4_BUTTON_DPAD_WEST      = 0x6,
    DS4_BUTTON_DPAD_SOUTHWEST = 0x5,
    DS4_BUTTON_DPAD_SOUTH     = 0x4,
    DS4_BUTTON_DPAD_SOUTHEAST = 0x3,
    DS4_BUTTON_DPAD_EAST      = 0x2,
    DS4_BUTTON_DPAD_NORTHEAST = 0x1,
    DS4_BUTTON_DPAD_NORTH     = 0x0
};

struct DS4_REPORT {
    uint8_t bThumbLX;
    uint8_t bThumbLY;
    uint8_t bThumbRX;
    uint8_t bThumbRY;
    uint16_t wButtons;
    uint8_t bSpecial;
    uint8_t bTriggerL;
    uint8_t bTriggerR;
};

inline void DS4_SET_DPAD(DS4_REPORT* Report, DS4_DPAD_DIRECTIONS Dpad) {
    Report->wButtons &= ~0xF;
    Report->wButtons |= static_cast<uint16_t>(Dpad);
}

inline void DS4_REPORT_INIT(DS4_REPORT* Report) {
    std::memset(Report, 0, sizeof(DS4_REPORT));
    Report->bThumbLX = 0x80;
    Report->bThumbLY = 0x80;
    Report->bThumbRX = 0x80;
    Report->bThumbRY = 0x80;
    DS4_SET_DPAD(Report, DS4_BUTTON_DPAD_NONE);
}

#pragma pack(push, 1)
struct DS4_TOUCH {
    uint8_t bPacketCounter;
    uint8_t bIsUpTrackingNum1;
    uint8_t bTouchData1[3];
    uint8_t bIsUpTrackingNum2;
    uint8_t bTouchData2[3];
};

struct DS4_REPORT_EX {
    union {
        struct {
            uint8_t bThumbLX;
            uint8_t bThumbLY;
            uint8_t bThumbRX;
            uint8_t bThumbRY;
            uint16_t wButtons;
            uint8_t bSpecial;
            uint8_t bTriggerL;
            uint8_t bTriggerR;
            uint16_t wTimestamp;
            uint8_t bBatteryLvl;
            int16_t wGyroX;
            int16_t wGyroY;
            int16_t wGyroZ;
            int16_t wAccelX;
            int16_t wAccelY;
            int16_t wAccelZ;
            uint8_t _bUnknown1[5];
            uint8_t bBatteryLvlSpecial;
            uint8_t _bUnknown2[2];
            uint8_t bTouchPacketsN;
            DS4_TOUCH sCurrentTouch;
            DS4_TOUCH sPreviousTouch[2];
        } Report;
        uint8_t ReportBuffer[63];
    };
};
#pragma pack(pop)
