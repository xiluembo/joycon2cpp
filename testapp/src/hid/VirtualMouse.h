#pragma once

#include <memory>

class VirtualMouse {
public:
    virtual ~VirtualMouse() = default;

    virtual bool Initialize() = 0;
    virtual void Shutdown() = 0;

    virtual void MoveMouse(int deltaX, int deltaY) = 0;
    virtual void SetLeftButton(bool pressed) = 0;
    virtual void SetRightButton(bool pressed) = 0;
    virtual void SetMiddleButton(bool pressed) = 0;
    virtual void ScrollVertical(int delta) = 0;
    virtual void ScrollHorizontal(int delta) = 0;
    virtual bool IsActive() const = 0;
};

// Factory function returning platform-specific implementation
std::unique_ptr<VirtualMouse> CreateVirtualMouse();
