#include "VirtualGamepad.h"

#include <linux/uinput.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <sys/ioctl.h>
#include <atomic>
#include <memory>

class UinputGamepad : public VirtualGamepad {
public:
    UinputGamepad() : fd(-1), active(false) {}
    ~UinputGamepad() override { Shutdown(); }

    bool Initialize() override {
        if (active.load()) return true;
        fd = open("/dev/uinput", O_WRONLY | O_NONBLOCK);
        if (fd < 0) return false;
        ioctl(fd, UI_SET_EVBIT, EV_KEY);
        ioctl(fd, UI_SET_KEYBIT, BTN_SOUTH);
        ioctl(fd, UI_SET_KEYBIT, BTN_EAST);
        ioctl(fd, UI_SET_KEYBIT, BTN_NORTH);
        ioctl(fd, UI_SET_KEYBIT, BTN_WEST);
        ioctl(fd, UI_SET_KEYBIT, BTN_TL);
        ioctl(fd, UI_SET_KEYBIT, BTN_TR);
        ioctl(fd, UI_SET_KEYBIT, BTN_SELECT);
        ioctl(fd, UI_SET_KEYBIT, BTN_START);
        ioctl(fd, UI_SET_KEYBIT, BTN_THUMBL);
        ioctl(fd, UI_SET_KEYBIT, BTN_THUMBR);
        ioctl(fd, UI_SET_KEYBIT, BTN_MODE);
        ioctl(fd, UI_SET_EVBIT, EV_ABS);
        ioctl(fd, UI_SET_ABSBIT, ABS_X);
        ioctl(fd, UI_SET_ABSBIT, ABS_Y);
        ioctl(fd, UI_SET_ABSBIT, ABS_RX);
        ioctl(fd, UI_SET_ABSBIT, ABS_RY);
        ioctl(fd, UI_SET_ABSBIT, ABS_Z);
        ioctl(fd, UI_SET_ABSBIT, ABS_RZ);
        ioctl(fd, UI_SET_ABSBIT, ABS_HAT0X);
        ioctl(fd, UI_SET_ABSBIT, ABS_HAT0Y);
        struct uinput_abs_setup abs{};
        abs.absinfo.minimum = -32768;
        abs.absinfo.maximum = 32767;
        abs.code = ABS_X; ioctl(fd, UI_ABS_SETUP, &abs);
        abs.code = ABS_Y; ioctl(fd, UI_ABS_SETUP, &abs);
        abs.code = ABS_RX; ioctl(fd, UI_ABS_SETUP, &abs);
        abs.code = ABS_RY; ioctl(fd, UI_ABS_SETUP, &abs);
        abs.absinfo.minimum = 0; abs.absinfo.maximum = 255;
        abs.code = ABS_Z; ioctl(fd, UI_ABS_SETUP, &abs);
        abs.code = ABS_RZ; ioctl(fd, UI_ABS_SETUP, &abs);
        abs.absinfo.minimum = -1; abs.absinfo.maximum = 1;
        abs.code = ABS_HAT0X; ioctl(fd, UI_ABS_SETUP, &abs);
        abs.code = ABS_HAT0Y; ioctl(fd, UI_ABS_SETUP, &abs);
        struct uinput_setup usetup{};
        usetup.id.bustype = BUS_USB;
        usetup.id.vendor = 0x1;
        usetup.id.product = 0x5;
        strcpy(usetup.name, "joycon2cpp virtual gamepad");
        ioctl(fd, UI_DEV_SETUP, &usetup);
        ioctl(fd, UI_DEV_CREATE);
        active.store(true);
        return true;
    }

    void Shutdown() override {
        if (fd >= 0) {
            ioctl(fd, UI_DEV_DESTROY);
            close(fd);
            fd = -1;
        }
        active.store(false);
    }

    void SendReport(const DS4_REPORT_EX& r) override {
        if (fd < 0) return;
        SendKey(BTN_SOUTH, r.Report.wButtons & DS4_BUTTON_CROSS);
        SendKey(BTN_EAST, r.Report.wButtons & DS4_BUTTON_CIRCLE);
        SendKey(BTN_NORTH, r.Report.wButtons & DS4_BUTTON_TRIANGLE);
        SendKey(BTN_WEST, r.Report.wButtons & DS4_BUTTON_SQUARE);
        SendKey(BTN_TL, r.Report.wButtons & DS4_BUTTON_SHOULDER_LEFT);
        SendKey(BTN_TR, r.Report.wButtons & DS4_BUTTON_SHOULDER_RIGHT);
        SendKey(BTN_SELECT, r.Report.wButtons & DS4_BUTTON_SHARE);
        SendKey(BTN_START, r.Report.wButtons & DS4_BUTTON_OPTIONS);
        SendKey(BTN_THUMBL, r.Report.wButtons & DS4_BUTTON_THUMB_LEFT);
        SendKey(BTN_THUMBR, r.Report.wButtons & DS4_BUTTON_THUMB_RIGHT);
        SendKey(BTN_MODE, r.Report.bSpecial & DS4_SPECIAL_BUTTON_PS);
        SendAbs(ABS_Z, r.Report.bTriggerL);
        SendAbs(ABS_RZ, r.Report.bTriggerR);
        SendAbs(ABS_X, static_cast<int>(r.Report.bThumbLX) * 257 - 32768);
        SendAbs(ABS_Y, static_cast<int>(r.Report.bThumbLY) * 257 - 32768);
        SendAbs(ABS_RX, static_cast<int>(r.Report.bThumbRX) * 257 - 32768);
        SendAbs(ABS_RY, static_cast<int>(r.Report.bThumbRY) * 257 - 32768);
        int8_t hx = 0, hy = 0;
        switch (r.Report.wButtons & 0xF) {
            case DS4_BUTTON_DPAD_NORTH: hy = -1; break;
            case DS4_BUTTON_DPAD_SOUTH: hy = 1; break;
            case DS4_BUTTON_DPAD_EAST: hx = 1; break;
            case DS4_BUTTON_DPAD_WEST: hx = -1; break;
            case DS4_BUTTON_DPAD_NORTHEAST: hx = 1; hy = -1; break;
            case DS4_BUTTON_DPAD_NORTHWEST: hx = -1; hy = -1; break;
            case DS4_BUTTON_DPAD_SOUTHEAST: hx = 1; hy = 1; break;
            case DS4_BUTTON_DPAD_SOUTHWEST: hx = -1; hy = 1; break;
            default: break;
        }
        SendAbs(ABS_HAT0X, hx);
        SendAbs(ABS_HAT0Y, hy);
        Sync();
    }

    bool IsActive() const override { return active.load(); }

private:
    void SendKey(uint16_t code, bool pressed) {
        struct input_event ev{};
        ev.type = EV_KEY;
        ev.code = code;
        ev.value = pressed ? 1 : 0;
        write(fd, &ev, sizeof(ev));
    }

    void SendAbs(uint16_t code, int value) {
        struct input_event ev{};
        ev.type = EV_ABS;
        ev.code = code;
        ev.value = value;
        write(fd, &ev, sizeof(ev));
    }

    void Sync() {
        struct input_event ev{};
        ev.type = EV_SYN;
        ev.code = SYN_REPORT;
        ev.value = 0;
        write(fd, &ev, sizeof(ev));
    }

    int fd;
    std::atomic<bool> active;
};

std::unique_ptr<VirtualGamepad> CreateVirtualGamepad() {
    return std::make_unique<UinputGamepad>();
}

