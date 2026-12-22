#pragma once

#include <windows.h>
#include <array>
#include <string>

enum class HotkeyAction : size_t
{
    ToggleEffects = 0,
    ShowUI = 1,
    CycleEffect = 2,
    ToggleAutoDetection = 3,
    CycleResolutionPreset = 4,
    ToggleAutoDetectionZoom = 5,
    CycleDisplay = 6,
    Count
};

struct HotkeyBinding
{
    UINT modifiers = 0; // MOD_CONTROL | MOD_ALT | MOD_SHIFT | MOD_WIN
    UINT vk = 0;        // Win32 Virtual-Key code (0 = unbound)

    bool IsValid() const { return vk != 0; }
    bool operator==(const HotkeyBinding& other) const = default;
};

using HotkeyArray = std::array<HotkeyBinding, static_cast<size_t>(HotkeyAction::Count)>;

enum class HotkeyStatus
{
    Unbound,
    Registered,
    Failed
};

struct HotkeyState
{
    HotkeyStatus status = HotkeyStatus::Unbound;
    std::string error;
};

const char* GetHotkeyActionName(HotkeyAction action);
const char* GetHotkeyActionKey(HotkeyAction action);
const char* GetHotkeyActionDescription(HotkeyAction action);

bool IsModifierVk(UINT vk);
bool IsStandaloneAllowedVk(UINT vk);
UINT GetCurrentModifiers();

std::string ModifiersToString(UINT modifiers);
std::string VkToString(UINT vk);
std::string HotkeyToString(const HotkeyBinding& binding);
HotkeyBinding StringToHotkey(const std::string& str);

class HotkeyManager
{
public:
    static constexpr int ActionToId(HotkeyAction action)
    {
        return 1 + static_cast<int>(action);
    }

    static bool IdToAction(int id, HotkeyAction& outAction);

    void SyncHotkeys(HWND hwnd, const HotkeyArray& bindings);
    void UnregisterAll(HWND hwnd);

    void Suspend(HWND hwnd);
    void Resume(HWND hwnd, const HotkeyArray& bindings);
    bool IsSuspended() const { return m_suspended; }

    const HotkeyState& GetState(HotkeyAction action) const;

private:
    static constexpr size_t kCount = static_cast<size_t>(HotkeyAction::Count);
    std::array<HotkeyState, kCount> m_states{};
    std::array<bool, kCount> m_registered{};
    bool m_suspended = false;
};
