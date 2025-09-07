#pragma once

#include <memory>
#include "Ds4Report.h"

class VirtualGamepad {
public:
    virtual ~VirtualGamepad() = default;
    virtual bool Initialize() = 0;
    virtual void Shutdown() = 0;
    virtual void SendReport(const DS4_REPORT_EX& report) = 0;
    virtual bool IsActive() const = 0;
};

std::unique_ptr<VirtualGamepad> CreateVirtualGamepad();
