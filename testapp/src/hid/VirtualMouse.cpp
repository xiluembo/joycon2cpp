#include "VirtualMouse.h"
#include <iostream>
#include <vector>
#include <string>

// HID Report Descriptor for a standard mouse
static const BYTE g_MouseReportDescriptor[] = {
    0x05, 0x01,        // Usage Page (Generic Desktop Ctrls)
    0x09, 0x02,        // Usage (Mouse)
    0xA1, 0x01,        // Collection (Application)
    0x09, 0x01,        //   Usage (Pointer)
    0xA1, 0x00,        //   Collection (Physical)
    0x05, 0x09,        //     Usage Page (Button)
    0x19, 0x01,        //     Usage Minimum (0x01)
    0x29, 0x03,        //     Usage Maximum (0x03)
    0x15, 0x00,        //     Logical Minimum (0)
    0x25, 0x01,        //     Logical Maximum (1)
    0x95, 0x03,        //     Report Count (3)
    0x75, 0x01,        //     Report Size (1)
    0x81, 0x02,        //     Input (Data,Var,Abs,No Wrap,Linear,Preferred State,No Null Position)
    0x95, 0x01,        //     Report Count (1)
    0x75, 0x05,        //     Report Size (5)
    0x81, 0x01,        //     Input (Const,Array,Abs,No Wrap,Linear,Preferred State,No Null Position)
    0x05, 0x01,        //     Usage Page (Generic Desktop Ctrls)
    0x09, 0x30,        //     Usage (X)
    0x09, 0x31,        //     Usage (Y)
    0x15, 0x81,        //     Logical Minimum (-127)
    0x25, 0x7F,        //     Logical Maximum (127)
    0x75, 0x08,        //     Report Size (8)
    0x95, 0x02,        //     Report Count (2)
    0x81, 0x06,        //     Input (Data,Var,Rel,No Wrap,Linear,Preferred State,No Null Position)
    0x09, 0x38,        //     Usage (Wheel)
    0x15, 0x81,        //     Logical Minimum (-127)
    0x25, 0x7F,        //     Logical Maximum (127)
    0x75, 0x08,        //     Report Size (8)
    0x95, 0x01,        //     Report Count (1)
    0x81, 0x06,        //     Input (Data,Var,Rel,No Wrap,Linear,Preferred State,No Null Position)
    0x05, 0x0C,        //     Usage Page (Consumer)
    0x0A, 0x38, 0x02,  //     Usage (AC Pan)
    0x15, 0x81,        //     Logical Minimum (-127)
    0x25, 0x7F,        //     Logical Maximum (127)
    0x75, 0x08,        //     Report Size (8)
    0x95, 0x01,        //     Report Count (1)
    0x81, 0x06,        //     Input (Data,Var,Rel,No Wrap,Linear,Preferred State,No Null Position)
    0xC0,              //   End Collection
    0xC0,              // End Collection
};

VirtualMouse::VirtualMouse() 
    : m_deviceHandle(INVALID_HANDLE_VALUE)
    , m_isActive(false)
    , m_currentReport{}
    , m_leftPressed(false)
    , m_rightPressed(false)
    , m_middlePressed(false)
{
}

VirtualMouse::~VirtualMouse() {
    Shutdown();
}

bool VirtualMouse::Initialize() {
    if (m_isActive.load()) {
        return true; // Already initialized
    }

    if (!CreateHidDevice()) {
        return false;
    }

    m_isActive.store(true);
    return true;
}

void VirtualMouse::Shutdown() {
    if (!m_isActive.load()) {
        return;
    }

    DestroyHidDevice();
    m_isActive.store(false);
}

bool VirtualMouse::CreateHidDevice() {
    // For simplicity, we'll use the Windows Raw Input API approach
    // This is a fallback implementation that uses SendInput as a temporary solution
    // In a full implementation, you would use VHF (Virtual HID Framework) or create a proper HID minidriver
    
    // Since we can't easily create a true virtual HID device without a kernel driver,
    // we'll use a hybrid approach with the existing Windows Input APIs
    // This is a temporary implementation that will work for testing
    
    m_deviceHandle = reinterpret_cast<HANDLE>(1); // Dummy handle for now
    return true;
}

void VirtualMouse::DestroyHidDevice() {
    if (m_deviceHandle != INVALID_HANDLE_VALUE) {
        m_deviceHandle = INVALID_HANDLE_VALUE;
    }
}

void VirtualMouse::MoveMouse(int deltaX, int deltaY) {
    if (!m_isActive.load()) {
        return;
    }

    if (deltaX == 0 && deltaY == 0) {
        return; // No movement needed
    }

    // Use SetCursorPos for reliable mouse movement
    POINT currentPos;
    if (GetCursorPos(&currentPos)) {
        POINT newPos = {currentPos.x + deltaX, currentPos.y + deltaY};
        SetCursorPos(newPos.x, newPos.y);
    }
}

void VirtualMouse::SetLeftButton(bool pressed) {
    if (m_leftPressed.load() == pressed) {
        return;
    }
    
    m_leftPressed.store(pressed);
    
    if (!m_isActive.load()) {
        return;
    }

    INPUT input = {};
    input.type = INPUT_MOUSE;
    input.mi.dwFlags = pressed ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP;
    
    SendInput(1, &input, sizeof(INPUT));
}

void VirtualMouse::SetRightButton(bool pressed) {
    if (m_rightPressed.load() == pressed) {
        return;
    }
    
    m_rightPressed.store(pressed);
    
    if (!m_isActive.load()) {
        return;
    }

    INPUT input = {};
    input.type = INPUT_MOUSE;
    input.mi.dwFlags = pressed ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_RIGHTUP;
    
    SendInput(1, &input, sizeof(INPUT));
}

void VirtualMouse::SetMiddleButton(bool pressed) {
    if (m_middlePressed.load() == pressed) {
        return;
    }
    
    m_middlePressed.store(pressed);
    
    if (!m_isActive.load()) {
        return;
    }

    INPUT input = {};
    input.type = INPUT_MOUSE;
    input.mi.dwFlags = pressed ? MOUSEEVENTF_MIDDLEDOWN : MOUSEEVENTF_MIDDLEUP;
    
    SendInput(1, &input, sizeof(INPUT));
}

void VirtualMouse::ScrollVertical(int delta) {
    if (!m_isActive.load() || delta == 0) {
        return;
    }

    INPUT input = {};
    input.type = INPUT_MOUSE;
    input.mi.dwFlags = MOUSEEVENTF_WHEEL;
    input.mi.mouseData = delta * WHEEL_DELTA;
    
    SendInput(1, &input, sizeof(INPUT));
}

void VirtualMouse::ScrollHorizontal(int delta) {
    if (!m_isActive.load() || delta == 0) {
        return;
    }

    INPUT input = {};
    input.type = INPUT_MOUSE;
    input.mi.dwFlags = MOUSEEVENTF_HWHEEL;
    input.mi.mouseData = delta * WHEEL_DELTA;
    
    SendInput(1, &input, sizeof(INPUT));
}

bool VirtualMouse::SendMouseReport() {
    // This would be used with a proper HID device
    // For now, the individual methods handle the input directly
    return true;
}
