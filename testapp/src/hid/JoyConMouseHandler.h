#pragma once

#include "VirtualMouse.h"
#include "../JoyConDecoder.h"
#include <memory>
#include <atomic>

// Handles the mapping between Joy-Con inputs and mouse actions
class JoyConMouseHandler {
public:
    JoyConMouseHandler();
    ~JoyConMouseHandler();

    // Initialize the mouse handler
    bool Initialize();
    
    // Shutdown the mouse handler
    void Shutdown();
    
    // Set mouse sensitivity multiplier
    void SetSensitivity(float sensitivity) { m_sensitivity.store(sensitivity); }
    float GetSensitivity() const { return m_sensitivity.load(); }
    
    // Process Joy-Con input buffer and convert to mouse actions
    void ProcessJoyConInput(const std::vector<uint8_t>& buffer, JoyConSide side);
    
    // Check if mouse handling is active
    bool IsActive() const { return m_isActive.load(); }

private:
    // Button state tracking for edge detection
    struct ButtonStates {
        bool L = false;
        bool LT = false; 
        bool Minus = false;
        bool R = false;
        bool RT = false;
        bool Plus = false;
        
        // For future expansion
        bool StickLeft = false;
        bool StickRight = false;
        bool DpadUp = false;
        bool DpadDown = false;
        bool DpadLeft = false;
        bool DpadRight = false;
        bool A = false;
        bool B = false;
        bool X = false;
        bool Y = false;
    };

    void ProcessLeftJoyConButtons(uint32_t buttonState);
    void ProcessRightJoyConButtons(uint32_t buttonState);
    void ProcessMouseMovement(const std::vector<uint8_t>& buffer);
    
    std::unique_ptr<VirtualMouse> m_virtualMouse;
    std::atomic<bool> m_isActive;
    std::atomic<float> m_sensitivity;
    
    ButtonStates m_leftButtonStates;
    ButtonStates m_rightButtonStates;
    
    // Previous mouse raw coordinates for delta calculation
    std::pair<int16_t, int16_t> m_previousMouseRaw;
    bool m_hasValidPreviousCoords;
};
