#pragma once

#include <Windows.h>
#include <memory>
#include <atomic>

// Virtual Mouse implementation using Windows HID API
class VirtualMouse {
public:
    VirtualMouse();
    ~VirtualMouse();

    // Initialize the virtual mouse device
    bool Initialize();
    
    // Shutdown the virtual mouse device
    void Shutdown();
    
    // Move the mouse cursor by relative amounts
    void MoveMouse(int deltaX, int deltaY);
    
    // Set mouse button states
    void SetLeftButton(bool pressed);
    void SetRightButton(bool pressed);
    void SetMiddleButton(bool pressed);
    
    // Scroll wheel functionality
    void ScrollVertical(int delta);
    void ScrollHorizontal(int delta);
    
    // Check if the virtual mouse is active
    bool IsActive() const { return m_isActive.load(); }

private:
    struct MouseReport {
        BYTE buttons;
        SHORT deltaX;
        SHORT deltaY;
        SHORT wheelDelta;
        SHORT hWheelDelta;
    };

    bool CreateHidDevice();
    void DestroyHidDevice();
    bool SendMouseReport();
    
    HANDLE m_deviceHandle;
    std::atomic<bool> m_isActive;
    MouseReport m_currentReport;
    
    // Button states
    std::atomic<bool> m_leftPressed;
    std::atomic<bool> m_rightPressed;
    std::atomic<bool> m_middlePressed;
};
