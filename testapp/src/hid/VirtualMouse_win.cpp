#include "VirtualMouse.h"

#include <Windows.h>
#include <atomic>
#include <memory>

class WinVirtualMouse : public VirtualMouse {
public:
    WinVirtualMouse()
        : m_deviceHandle(INVALID_HANDLE_VALUE),
          m_isActive(false),
          m_leftPressed(false),
          m_rightPressed(false),
          m_middlePressed(false) {}
    ~WinVirtualMouse() override { Shutdown(); }

    bool Initialize() override {
        if (m_isActive.load()) return true;
        m_deviceHandle = reinterpret_cast<HANDLE>(1); // Dummy handle
        m_isActive.store(true);
        return true;
    }

    void Shutdown() override {
        if (!m_isActive.load()) return;
        m_deviceHandle = INVALID_HANDLE_VALUE;
        m_isActive.store(false);
    }

    void MoveMouse(int deltaX, int deltaY) override {
        if (!m_isActive.load()) return;
        if (deltaX == 0 && deltaY == 0) return;
        POINT currentPos;
        if (GetCursorPos(&currentPos)) {
            POINT newPos = { currentPos.x + deltaX, currentPos.y + deltaY };
            SetCursorPos(newPos.x, newPos.y);
        }
    }

    void SetLeftButton(bool pressed) override {
        if (m_leftPressed.load() == pressed) return;
        m_leftPressed.store(pressed);
        if (!m_isActive.load()) return;
        INPUT input = {};
        input.type = INPUT_MOUSE;
        input.mi.dwFlags = pressed ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP;
        SendInput(1, &input, sizeof(INPUT));
    }

    void SetRightButton(bool pressed) override {
        if (m_rightPressed.load() == pressed) return;
        m_rightPressed.store(pressed);
        if (!m_isActive.load()) return;
        INPUT input = {};
        input.type = INPUT_MOUSE;
        input.mi.dwFlags = pressed ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_RIGHTUP;
        SendInput(1, &input, sizeof(INPUT));
    }

    void SetMiddleButton(bool pressed) override {
        if (m_middlePressed.load() == pressed) return;
        m_middlePressed.store(pressed);
        if (!m_isActive.load()) return;
        INPUT input = {};
        input.type = INPUT_MOUSE;
        input.mi.dwFlags = pressed ? MOUSEEVENTF_MIDDLEDOWN : MOUSEEVENTF_MIDDLEUP;
        SendInput(1, &input, sizeof(INPUT));
    }

    void ScrollVertical(int delta) override {
        if (!m_isActive.load() || delta == 0) return;
        INPUT input = {};
        input.type = INPUT_MOUSE;
        input.mi.dwFlags = MOUSEEVENTF_WHEEL;
        input.mi.mouseData = delta * WHEEL_DELTA;
        SendInput(1, &input, sizeof(INPUT));
    }

    void ScrollHorizontal(int delta) override {
        if (!m_isActive.load() || delta == 0) return;
        INPUT input = {};
        input.type = INPUT_MOUSE;
        input.mi.dwFlags = MOUSEEVENTF_HWHEEL;
        input.mi.mouseData = delta * WHEEL_DELTA;
        SendInput(1, &input, sizeof(INPUT));
    }

    bool IsActive() const override { return m_isActive.load(); }

private:
    HANDLE m_deviceHandle;
    std::atomic<bool> m_isActive;
    std::atomic<bool> m_leftPressed;
    std::atomic<bool> m_rightPressed;
    std::atomic<bool> m_middlePressed;
};

std::unique_ptr<VirtualMouse> CreateVirtualMouse() {
    return std::make_unique<WinVirtualMouse>();
}

