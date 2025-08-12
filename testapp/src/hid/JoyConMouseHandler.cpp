#include "JoyConMouseHandler.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <Windows.h>

// Button masks for Joy-Con 2 (from JoyConDecoder.cpp)
constexpr uint32_t BUTTON_A_MASK_RIGHT = 0x000800;
constexpr uint32_t BUTTON_B_MASK_RIGHT = 0x000200;
constexpr uint32_t BUTTON_X_MASK_RIGHT = 0x000400;
constexpr uint32_t BUTTON_Y_MASK_RIGHT = 0x000100;
constexpr uint32_t BUTTON_PLUS_MASK_RIGHT = 0x000002;
constexpr uint32_t BUTTON_R_MASK_RIGHT = 0x004000;
constexpr uint32_t BUTTON_STICK_MASK_RIGHT = 0x000004;

constexpr uint32_t BUTTON_UP_MASK_LEFT = 0x000002;
constexpr uint32_t BUTTON_DOWN_MASK_LEFT = 0x000001;
constexpr uint32_t BUTTON_LEFT_MASK_LEFT = 0x000008;
constexpr uint32_t BUTTON_RIGHT_MASK_LEFT = 0x000004;
constexpr uint32_t BUTTON_MINUS_MASK_LEFT = 0x000100;
constexpr uint32_t BUTTON_L_MASK_LEFT = 0x000040;
constexpr uint32_t BUTTON_STICK_MASK_LEFT = 0x000800;

// Trigger masks
constexpr uint32_t TRIGGER_LT_MASK = 0x000080;
constexpr uint32_t TRIGGER_RT_MASK = 0x008000;

JoyConMouseHandler::JoyConMouseHandler() 
    : m_isActive(false)
    , m_sensitivity(1.0f)
    , m_leftButtonStates{}
    , m_rightButtonStates{}
    , m_previousMouseRaw{0, 0}
    , m_hasValidPreviousCoords(false)
{
    m_virtualMouse = std::make_unique<VirtualMouse>();
}

JoyConMouseHandler::~JoyConMouseHandler() {
    Shutdown();
}

bool JoyConMouseHandler::Initialize() {
    if (m_isActive.load()) {
        return true;
    }

    if (!m_virtualMouse->Initialize()) {
        return false;
    }

    m_isActive.store(true);
    return true;
}

void JoyConMouseHandler::Shutdown() {
    if (!m_isActive.load()) {
        return;
    }

    if (m_virtualMouse) {
        m_virtualMouse->Shutdown();
    }

    m_isActive.store(false);
}

void JoyConMouseHandler::ProcessJoyConInput(const std::vector<uint8_t>& buffer, JoyConSide side) {
    if (!m_isActive.load() || buffer.size() < 0x18) {
        return;
    }

    // Extract button state
    int btnOffset = (side == JoyConSide::Left) ? 4 : 3;
    if (btnOffset + 2 >= static_cast<int>(buffer.size())) {
        return;
    }

    uint32_t buttonState = (buffer[btnOffset] << 16) | (buffer[btnOffset + 1] << 8) | buffer[btnOffset + 2];

    // Process buttons based on side
    if (side == JoyConSide::Left) {
        ProcessLeftJoyConButtons(buttonState);
    } else {
        ProcessRightJoyConButtons(buttonState);
    }

    // Process mouse movement (both sides can provide mouse coordinates)
    ProcessMouseMovement(buffer);
}

void JoyConMouseHandler::ProcessLeftJoyConButtons(uint32_t buttonState) {
    // L button -> Left mouse click
    bool currentL = (buttonState & BUTTON_L_MASK_LEFT) != 0;
    if (currentL != m_leftButtonStates.L) {
        m_leftButtonStates.L = currentL;
        m_virtualMouse->SetLeftButton(currentL);
    }

    // LT trigger -> Right mouse click
    bool currentLT = (buttonState & TRIGGER_LT_MASK) != 0;
    if (currentLT != m_leftButtonStates.LT) {
        m_leftButtonStates.LT = currentLT;
        m_virtualMouse->SetRightButton(currentLT);
    }

    // Minus button -> Middle mouse click
    bool currentMinus = (buttonState & BUTTON_MINUS_MASK_LEFT) != 0;
    if (currentMinus != m_leftButtonStates.Minus) {
        m_leftButtonStates.Minus = currentMinus;
        m_virtualMouse->SetMiddleButton(currentMinus);
    }
}

void JoyConMouseHandler::ProcessRightJoyConButtons(uint32_t buttonState) {
    // R button -> Left mouse click
    bool currentR = (buttonState & BUTTON_R_MASK_RIGHT) != 0;
    if (currentR != m_rightButtonStates.R) {
        m_rightButtonStates.R = currentR;
        m_virtualMouse->SetLeftButton(currentR);
    }

    // RT trigger -> Right mouse click
    bool currentRT = (buttonState & TRIGGER_RT_MASK) != 0;
    if (currentRT != m_rightButtonStates.RT) {
        m_rightButtonStates.RT = currentRT;
        m_virtualMouse->SetRightButton(currentRT);
    }

    // Plus button -> Middle mouse click
    bool currentPlus = (buttonState & BUTTON_PLUS_MASK_RIGHT) != 0;
    if (currentPlus != m_rightButtonStates.Plus) {
        m_rightButtonStates.Plus = currentPlus;
        m_virtualMouse->SetMiddleButton(currentPlus);
    }
}

void JoyConMouseHandler::ProcessMouseMovement(const std::vector<uint8_t>& buffer) {
    // DecodeMouseRaw now returns deltas directly, not absolute coordinates
    auto [deltaX, deltaY] = DecodeMouseRaw(buffer);
    
    // Convert to int for processing
    int mouseDeltaX = static_cast<int>(deltaX);
    int mouseDeltaY = static_cast<int>(deltaY);

    // Apply sensitivity
    float sensitivity = m_sensitivity.load();
    int finalDeltaX = static_cast<int>(mouseDeltaX * sensitivity);
    int finalDeltaY = static_cast<int>(mouseDeltaY * sensitivity);

    // Apply deadzone to reduce jitter (disabled for testing)
    const int deadzone = 0; // Temporarily disabled for testing
    if (std::abs(finalDeltaX) > deadzone || std::abs(finalDeltaY) > deadzone) {
        m_virtualMouse->MoveMouse(finalDeltaX, finalDeltaY);
        
        // Log actual mouse movement
        OutputDebugStringA(("Mouse move: " + std::to_string(finalDeltaX) + ", " + std::to_string(finalDeltaY) + "\n").c_str());
    }

    // No need to update previous coordinates since DecodeMouseRaw handles this internally
}
