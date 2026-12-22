#include "hotkey.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <sstream>
#include <vector>

namespace
{
    struct VkNameEntry
    {
        UINT vk;
        const char* name;
    };

    constexpr VkNameEntry kNamedVks[] = {
        { VK_SPACE, "Space" },
        { VK_TAB, "Tab" },
        { VK_RETURN, "Enter" },
        { VK_BACK, "Backspace" },
        { VK_INSERT, "Insert" },
        { VK_DELETE, "Delete" },
        { VK_HOME, "Home" },
        { VK_END, "End" },
        { VK_PRIOR, "PageUp" },
        { VK_NEXT, "PageDown" },
        { VK_LEFT, "Left" },
        { VK_RIGHT, "Right" },
        { VK_UP, "Up" },
        { VK_DOWN, "Down" },
        { VK_SNAPSHOT, "PrintScreen" },
        { VK_SCROLL, "ScrollLock" },
        { VK_PAUSE, "Pause" },
        { VK_MULTIPLY, "Numpad*" },
        { VK_ADD, "Numpad+" },
        { VK_SUBTRACT, "Numpad-" },
        { VK_DECIMAL, "Numpad." },
        { VK_DIVIDE, "Numpad/" },
        { VK_OEM_MINUS, "-" },
        { VK_OEM_PLUS, "=" },
        { VK_OEM_4, "[" },
        { VK_OEM_6, "]" },
        { VK_OEM_5, "\\" },
        { VK_OEM_1, "Semicolon" },
        { VK_OEM_7, "'" },
        { VK_OEM_COMMA, "," },
        { VK_OEM_PERIOD, "." },
        { VK_OEM_2, "/" },
        { VK_OEM_3, "`" },
        { VK_MEDIA_PLAY_PAUSE, "MediaPlayPause" },
        { VK_MEDIA_STOP, "MediaStop" },
        { VK_MEDIA_NEXT_TRACK, "MediaNext" },
        { VK_MEDIA_PREV_TRACK, "MediaPrev" },
        { VK_VOLUME_MUTE, "VolumeMute" },
        { VK_VOLUME_DOWN, "VolumeDown" },
        { VK_VOLUME_UP, "VolumeUp" },
    };

    std::string Trim(const std::string& s)
    {
        size_t start = 0;
        while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start])))
            ++start;
        size_t end = s.size();
        while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1])))
            --end;
        return s.substr(start, end - start);
    }

    std::string ToLower(std::string s)
    {
        std::transform(s.begin(), s.end(), s.begin(),
            [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return s;
    }

    UINT StringToVk(const std::string& token)
    {
        if (token.empty())
            return 0;

        if (token.size() == 1)
        {
            unsigned char c = static_cast<unsigned char>(token[0]);
            if (c >= '0' && c <= '9')
                return static_cast<UINT>(c);
            if (c >= 'a' && c <= 'z')
                return static_cast<UINT>(std::toupper(c));
            if (c >= 'A' && c <= 'Z')
                return static_cast<UINT>(c);
        }

        std::string lower = ToLower(token);

        // F1..F24
        if (lower.size() >= 2 && lower[0] == 'f' && std::isdigit(static_cast<unsigned char>(lower[1])))
        {
            try
            {
                int num = std::stoi(lower.substr(1));
                if (num >= 1 && num <= 24)
                    return static_cast<UINT>(VK_F1 + (num - 1));
            }
            catch (...) {}
        }

        // Numpad0..Numpad9
        if (lower.rfind("numpad", 0) == 0 && lower.size() == 7 && std::isdigit(static_cast<unsigned char>(lower[6])))
        {
            return static_cast<UINT>(VK_NUMPAD0 + (lower[6] - '0'));
        }

        for (const auto& entry : kNamedVks)
        {
            if (ToLower(entry.name) == lower)
                return entry.vk;
        }

        // Hex fallback: VK_0xXX
        if (lower.rfind("vk_0x", 0) == 0)
        {
            try
            {
                unsigned long val = std::stoul(lower.substr(5), nullptr, 16);
                if (val > 0 && val <= 0xFF)
                    return static_cast<UINT>(val);
            }
            catch (...) {}
        }

        return 0;
    }
}

const char* GetHotkeyActionName(HotkeyAction action)
{
    switch (action)
    {
    case HotkeyAction::ToggleEffects:
        return "Toggle Effects";
    case HotkeyAction::ShowUI:
        return "Show / Hide UI";
    case HotkeyAction::CycleEffect:
        return "Cycle Effect";
    case HotkeyAction::ToggleAutoDetection:
        return "Toggle Auto-Detection";
    case HotkeyAction::CycleResolutionPreset:
        return "Cycle Resolution Preset";
    case HotkeyAction::ToggleAutoDetectionZoom:
        return "Toggle Scale to Fit (Zoom)";
    case HotkeyAction::CycleDisplay:
        return "Cycle Display";
    default:
        return "Unknown";
    }
}

const char* GetHotkeyActionKey(HotkeyAction action)
{
    switch (action)
    {
    case HotkeyAction::ToggleEffects:
        return "ToggleEffects";
    case HotkeyAction::ShowUI:
        return "ShowUI";
    case HotkeyAction::CycleEffect:
        return "CycleEffect";
    case HotkeyAction::ToggleAutoDetection:
        return "ToggleAutoDetection";
    case HotkeyAction::CycleResolutionPreset:
        return "CycleResolutionPreset";
    case HotkeyAction::ToggleAutoDetectionZoom:
        return "ToggleAutoDetectionZoom";
    case HotkeyAction::CycleDisplay:
        return "CycleDisplay";
    default:
        return "";
    }
}

const char* GetHotkeyActionDescription(HotkeyAction action)
{
    switch (action)
    {
    case HotkeyAction::ToggleEffects:
        return "Enable or disable ambient light effects globally.";
    case HotkeyAction::ShowUI:
        return "Show or hide the configuration window from the background.";
    case HotkeyAction::CycleEffect:
        return "Cycle through Blur, Reflective Surface, and Virtual Ambilight LED.";
    case HotkeyAction::ToggleAutoDetection:
        return "Toggle automatic black-bar detection on or off.";
    case HotkeyAction::CycleResolutionPreset:
        return "Cycle through manual resolution presets (switches off Auto-Detection).";
    case HotkeyAction::ToggleAutoDetectionZoom:
        return "Toggle inner black-bar zoom (scale to fit screen).";
    case HotkeyAction::CycleDisplay:
        return "Move the ambient light overlay to the next display.";
    default:
        return "";
    }
}

bool IsModifierVk(UINT vk)
{
    switch (vk)
    {
    case VK_SHIFT:
    case VK_LSHIFT:
    case VK_RSHIFT:
    case VK_CONTROL:
    case VK_LCONTROL:
    case VK_RCONTROL:
    case VK_MENU:
    case VK_LMENU:
    case VK_RMENU:
    case VK_LWIN:
    case VK_RWIN:
        return true;
    default:
        return false;
    }
}

bool IsStandaloneAllowedVk(UINT vk)
{
    if (vk >= VK_F1 && vk <= VK_F24)
        return true;

    switch (vk)
    {
    case VK_PAUSE:
    case VK_SCROLL:
    case VK_SNAPSHOT:
    case VK_MEDIA_PLAY_PAUSE:
    case VK_MEDIA_STOP:
    case VK_MEDIA_NEXT_TRACK:
    case VK_MEDIA_PREV_TRACK:
    case VK_VOLUME_MUTE:
    case VK_VOLUME_DOWN:
    case VK_VOLUME_UP:
        return true;
    default:
        return false;
    }
}

UINT GetCurrentModifiers()
{
    UINT mods = 0;
    if (GetKeyState(VK_CONTROL) & 0x8000)
        mods |= MOD_CONTROL;
    if (GetKeyState(VK_MENU) & 0x8000)
        mods |= MOD_ALT;
    if (GetKeyState(VK_SHIFT) & 0x8000)
        mods |= MOD_SHIFT;
    if ((GetKeyState(VK_LWIN) & 0x8000) || (GetKeyState(VK_RWIN) & 0x8000))
        mods |= MOD_WIN;
    return mods;
}

std::string ModifiersToString(UINT modifiers)
{
    std::string result;
    auto append = [&](const char* part)
    {
        if (!result.empty())
            result += "+";
        result += part;
    };

    if (modifiers & MOD_CONTROL) append("Ctrl");
    if (modifiers & MOD_ALT)     append("Alt");
    if (modifiers & MOD_SHIFT)   append("Shift");
    if (modifiers & MOD_WIN)     append("Win");

    return result;
}

std::string VkToString(UINT vk)
{
    if (vk == 0)
        return "";

    if ((vk >= '0' && vk <= '9') || (vk >= 'A' && vk <= 'Z'))
    {
        return std::string(1, static_cast<char>(vk));
    }

    if (vk >= VK_F1 && vk <= VK_F24)
    {
        return "F" + std::to_string(vk - VK_F1 + 1);
    }

    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9)
    {
        return "Numpad" + std::to_string(vk - VK_NUMPAD0);
    }

    for (const auto& entry : kNamedVks)
    {
        if (entry.vk == vk)
            return entry.name;
    }

    char buf[16] = {};
    sprintf_s(buf, "VK_0x%02X", vk);
    return buf;
}

std::string HotkeyToString(const HotkeyBinding& binding)
{
    if (!binding.IsValid())
        return "";

    std::string mods = ModifiersToString(binding.modifiers);
    std::string key = VkToString(binding.vk);

    if (mods.empty())
        return key;
    return mods + "+" + key;
}

HotkeyBinding StringToHotkey(const std::string& str)
{
    HotkeyBinding binding{};
    std::string trimmed = Trim(str);
    if (trimmed.empty())
        return binding;

    // Split on '+' while preserving a literal trailing '+' or "Numpad+"
    std::vector<std::string> tokens;
    size_t pos = 0;
    while (pos < trimmed.size())
    {
        size_t plus = trimmed.find('+', pos);
        if (plus == std::string::npos)
        {
            tokens.push_back(Trim(trimmed.substr(pos)));
            break;
        }

        std::string part = Trim(trimmed.substr(pos, plus - pos));
        // Handle "Numpad+" where '+' is part of the key name
        if (ToLower(part) == "numpad" && plus + 1 == trimmed.size())
        {
            tokens.push_back("Numpad+");
            break;
        }

        if (!part.empty())
            tokens.push_back(part);

        pos = plus + 1;
    }

    if (tokens.empty())
        return binding;

    UINT mods = 0;
    UINT vk = 0;

    for (size_t i = 0; i < tokens.size(); ++i)
    {
        std::string lower = ToLower(tokens[i]);
        if (lower == "ctrl" || lower == "control")
        {
            mods |= MOD_CONTROL;
        }
        else if (lower == "alt")
        {
            mods |= MOD_ALT;
        }
        else if (lower == "shift")
        {
            mods |= MOD_SHIFT;
        }
        else if (lower == "win" || lower == "windows" || lower == "super")
        {
            mods |= MOD_WIN;
        }
        else if (i == tokens.size() - 1)
        {
            vk = StringToVk(tokens[i]);
        }
        else
        {
            // Invalid modifier token in the middle
            return HotkeyBinding{};
        }
    }

    if (vk == 0 || IsModifierVk(vk))
        return HotkeyBinding{};

    binding.modifiers = mods;
    binding.vk = vk;
    return binding;
}

bool HotkeyManager::IdToAction(int id, HotkeyAction& outAction)
{
    if (id < 1 || id > static_cast<int>(HotkeyAction::Count))
        return false;

    outAction = static_cast<HotkeyAction>(id - 1);
    return true;
}

void HotkeyManager::UnregisterAll(HWND hwnd)
{
    for (size_t i = 0; i < kCount; ++i)
    {
        if (m_registered[i] && hwnd)
        {
            UnregisterHotKey(hwnd, ActionToId(static_cast<HotkeyAction>(i)));
        }
        m_registered[i] = false;
        m_states[i] = { HotkeyStatus::Unbound, "" };
    }
}

void HotkeyManager::SyncHotkeys(HWND hwnd, const HotkeyArray& bindings)
{
    UnregisterAll(hwnd);

    if (!hwnd || m_suspended)
        return;

    for (size_t i = 0; i < kCount; ++i)
    {
        const HotkeyBinding& binding = bindings[i];
        if (!binding.IsValid())
        {
            m_states[i] = { HotkeyStatus::Unbound, "" };
            continue;
        }

        // Check for intra-app duplicate binding
        bool duplicate = false;
        for (size_t j = 0; j < i; ++j)
        {
            if (bindings[j].IsValid() && bindings[j] == binding)
            {
                duplicate = true;
                break;
            }
        }

        if (duplicate)
        {
            m_states[i] = { HotkeyStatus::Failed, "Duplicate hotkey" };
            continue;
        }

        int id = ActionToId(static_cast<HotkeyAction>(i));
        if (RegisterHotKey(hwnd, id, binding.modifiers | MOD_NOREPEAT, binding.vk))
        {
            m_registered[i] = true;
            m_states[i] = { HotkeyStatus::Registered, "" };
        }
        else
        {
            DWORD err = GetLastError();
            m_registered[i] = false;
            if (err == ERROR_HOTKEY_ALREADY_REGISTERED)
            {
                m_states[i] = { HotkeyStatus::Failed, "Already in use by another app" };
            }
            else
            {
                m_states[i] = { HotkeyStatus::Failed, "Registration failed (error " + std::to_string(err) + ")" };
            }
        }
    }
}

void HotkeyManager::Suspend(HWND hwnd)
{
    if (m_suspended)
        return;

    m_suspended = true;
    for (size_t i = 0; i < kCount; ++i)
    {
        if (m_registered[i] && hwnd)
        {
            UnregisterHotKey(hwnd, ActionToId(static_cast<HotkeyAction>(i)));
            m_registered[i] = false;
        }
    }
}

void HotkeyManager::Resume(HWND hwnd, const HotkeyArray& bindings)
{
    if (!m_suspended)
        return;

    m_suspended = false;
    SyncHotkeys(hwnd, bindings);
}

const HotkeyState& HotkeyManager::GetState(HotkeyAction action) const
{
    size_t idx = static_cast<size_t>(action);
    if (idx >= kCount)
    {
        static const HotkeyState kEmpty{};
        return kEmpty;
    }
    return m_states[idx];
}
