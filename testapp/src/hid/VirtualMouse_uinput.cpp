#include "VirtualMouse.h"

#include <linux/uinput.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <sys/ioctl.h>
#include <atomic>
#include <memory>

class UinputVirtualMouse : public VirtualMouse {
public:
    UinputVirtualMouse()
        : fd(-1),
          m_isActive(false),
          m_leftPressed(false),
          m_rightPressed(false),
          m_middlePressed(false) {}
    ~UinputVirtualMouse() override { Shutdown(); }

    bool Initialize() override {
        if (m_isActive.load()) return true;
        fd = open("/dev/uinput", O_WRONLY | O_NONBLOCK);
        if (fd < 0) return false;
        ioctl(fd, UI_SET_EVBIT, EV_KEY);
        ioctl(fd, UI_SET_KEYBIT, BTN_LEFT);
        ioctl(fd, UI_SET_KEYBIT, BTN_RIGHT);
        ioctl(fd, UI_SET_KEYBIT, BTN_MIDDLE);
        ioctl(fd, UI_SET_EVBIT, EV_REL);
        ioctl(fd, UI_SET_RELBIT, REL_X);
        ioctl(fd, UI_SET_RELBIT, REL_Y);
        ioctl(fd, UI_SET_RELBIT, REL_WHEEL);
        ioctl(fd, UI_SET_RELBIT, REL_HWHEEL);
        struct uinput_setup usetup{};
        usetup.id.bustype = BUS_USB;
        usetup.id.vendor = 0x1;
        usetup.id.product = 0x2;
        strcpy(usetup.name, "joycon2cpp virtual mouse");
        ioctl(fd, UI_DEV_SETUP, &usetup);
        ioctl(fd, UI_DEV_CREATE);
        m_isActive.store(true);
        return true;
    }

    void Shutdown() override {
        if (fd >= 0) {
            ioctl(fd, UI_DEV_DESTROY);
            close(fd);
            fd = -1;
        }
        m_isActive.store(false);
    }

    void MoveMouse(int deltaX, int deltaY) override {
        if (fd < 0) return;
        if (deltaX) SendRel(REL_X, deltaX);
        if (deltaY) SendRel(REL_Y, deltaY);
        Sync();
    }

    void SetLeftButton(bool pressed) override { SendButton(BTN_LEFT, pressed, m_leftPressed); }
    void SetRightButton(bool pressed) override { SendButton(BTN_RIGHT, pressed, m_rightPressed); }
    void SetMiddleButton(bool pressed) override { SendButton(BTN_MIDDLE, pressed, m_middlePressed); }

    void ScrollVertical(int delta) override {
        if (fd < 0 || delta == 0) return;
        SendRel(REL_WHEEL, delta);
        Sync();
    }

    void ScrollHorizontal(int delta) override {
        if (fd < 0 || delta == 0) return;
        SendRel(REL_HWHEEL, delta);
        Sync();
    }

    bool IsActive() const override { return m_isActive.load(); }

private:
    void SendButton(uint16_t code, bool pressed, std::atomic<bool>& state) {
        if (fd < 0 || state.load() == pressed) return;
        state.store(pressed);
        struct input_event ev{};
        ev.type = EV_KEY;
        ev.code = code;
        ev.value = pressed ? 1 : 0;
        write(fd, &ev, sizeof(ev));
        Sync();
    }

    void SendRel(uint16_t code, int value) {
        struct input_event ev{};
        ev.type = EV_REL;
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
    std::atomic<bool> m_isActive;
    std::atomic<bool> m_leftPressed;
    std::atomic<bool> m_rightPressed;
    std::atomic<bool> m_middlePressed;
};

std::unique_ptr<VirtualMouse> CreateVirtualMouse() {
    return std::make_unique<UinputVirtualMouse>();
}

