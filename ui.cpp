#include "ui.h"
#include "common.h"
#include "imgui/imgui.h"
#include "imgui/backends/imgui_impl_win32.h"
#include "imgui/backends/imgui_impl_dx11.h"

#include <algorithm>
#include <optional>
#include "windows.h"

const std::wstring IMGUI_FILE_NAME = L"ui.ini";
std::string imguiFilePath = "";

static std::optional<HotkeyAction> g_recordingAction;
static std::string g_recordWarning;
static ID3D11Device* g_uiDevice = nullptr;
static ID3D11DeviceContext* g_uiDeviceContext = nullptr;
static float g_uiScale = 0.0f;
static bool g_suppressDeactivate = false;

static void ShowTooltip(const char* desc)
{
    if (ImGui::BeginTooltip())
    {
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 35.0f);
        ImGui::TextUnformatted(desc);
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
}

// Standalone (?) marker for general tips not attached to a specific control.
static void HelpMarker(const char* desc, const char* label = "(?)")
{
    ImGui::TextDisabled("%s", label);
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled | ImGuiHoveredFlags_ForTooltip))
    {
        ShowTooltip(desc);
    }
}

// Inline (?) marker attached to the preceding control; hovering either the control or (?) shows the tooltip.
static void ItemHelp(const char* desc)
{
    const ImGuiHoveredFlags flags = ImGuiHoveredFlags_AllowWhenDisabled | ImGuiHoveredFlags_ForTooltip;
    bool hovered = ImGui::IsItemHovered(flags);
    ImGui::SameLine();
    ImGui::TextDisabled("(?)");
    hovered = hovered || ImGui::IsItemHovered(flags);
    if (hovered)
    {
        ShowTooltip(desc);
    }
}

// Hover-only wrapped tooltip for compact surfaces (e.g. table cells).
static void ItemTooltip(const char* desc)
{
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled | ImGuiHoveredFlags_ForTooltip))
    {
        ShowTooltip(desc);
    }
}

// Forward declare message handler from imgui_impl_win32.cpp
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

LRESULT UiWndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, bool uiVisible)
{
    if (ImGui::GetCurrentContext() == nullptr)
        return 0;

    switch (message)
    {
    case WM_USER_SHELLICON:
    {
        if (lParam == WM_LBUTTONUP || lParam == WM_RBUTTONUP)
        {
            PostMessage(hwnd, WM_TOGGLE_CONFIG_WINDOW, 1, 0);
            return 0;
        }
    }
    break;

    case WM_ACTIVATE:
    {
        // hide config window when lost focus
        if (LOWORD(wParam) == WA_INACTIVE)
        {
            if (g_suppressDeactivate)
                break;

            if (g_recordingAction.has_value())
            {
                g_recordingAction.reset();
                g_recordWarning.clear();
                PostMessage(hwnd, WM_HOTKEY_RECORD_RESULT, 0, 0);
            }
            PostMessage(hwnd, WM_TOGGLE_CONFIG_WINDOW, 0, 0);
        }
        else
        {
            PostMessage(hwnd, WM_WINDOW_ACTIVATED, 0, 0);
        }
    }
    break;
    }

    if (!uiVisible)
    {
        if (message == WM_LBUTTONUP || message == WM_RBUTTONUP || message == WM_MBUTTONUP)
        {
            ImGui_ImplWin32_WndProcHandler(hwnd, message, wParam, lParam);
        }
        return 0;
    }

    switch (message)
    {
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
    {
        UINT vk = static_cast<UINT>(wParam);
        if (g_recordingAction.has_value())
        {
            if (vk == VK_ESCAPE)
            {
                g_recordingAction.reset();
                g_recordWarning.clear();
                PostMessage(hwnd, WM_HOTKEY_RECORD_RESULT, 0, 0);
                return 1;
            }

            if (IsModifierVk(vk))
            {
                return 1;
            }

            UINT mods = GetCurrentModifiers();
            if (mods == 0 && !IsStandaloneAllowedVk(vk))
            {
                g_recordWarning = "Include Ctrl, Alt, Shift, or Win (or use F1-F24 / media keys).";
                return 1;
            }

            WORD actionIdx = static_cast<WORD>(*g_recordingAction);
            g_recordingAction.reset();
            g_recordWarning.clear();
            PostMessage(hwnd, WM_HOTKEY_RECORD_RESULT,
                MAKEWPARAM(actionIdx, static_cast<WORD>(mods)),
                static_cast<LPARAM>(vk));
            return 1;
        }

        if (message == WM_KEYDOWN && vk == VK_ESCAPE)
        {
            PostMessage(hwnd, WM_TOGGLE_CONFIG_WINDOW, 0, 1);
            return 0;
        }
    }
    break;

    case WM_KEYUP:
    case WM_SYSKEYUP:
    case WM_CHAR:
    case WM_SYSCHAR:
    {
        if (g_recordingAction.has_value())
        {
            return 1;
        }
    }
    break;

    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN:
    case WM_MBUTTONDOWN:
    {
        if (!ImGui::GetIO().WantCaptureMouse)
        {
            if (g_recordingAction.has_value())
            {
                g_recordingAction.reset();
                g_recordWarning.clear();
                PostMessage(hwnd, WM_HOTKEY_RECORD_RESULT, 0, 0);
            }
            PostMessage(hwnd, WM_TOGGLE_CONFIG_WINDOW, 0, 0);
        }
    }
    break;

    }

    return ImGui_ImplWin32_WndProcHandler(hwnd, message, wParam, lParam);
}

void ShutdownUI()
{
    if (ImGui::GetCurrentContext() != nullptr)
    {
        ImGui_ImplDX11_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
    }
    g_uiDevice = nullptr;
    g_uiDeviceContext = nullptr;
    g_uiScale = 0.0f;
}

void ResetUIInput(bool focused)
{
    if (ImGui::GetCurrentContext() != nullptr)
    {
        ImGuiIO& io = ImGui::GetIO();
        io.ClearEventsQueue();
        io.ClearInputKeys();
        io.ClearInputMouse();
        io.AddFocusEvent(focused);
    }
}

void InitUI(HWND hwnd, ID3D11Device* device, ID3D11DeviceContext* device_context, AppSettings& settings)
{
    static bool firstInit = true;

    if (ImGui::GetCurrentContext() != nullptr &&
        g_uiDevice == device &&
        g_uiDeviceContext == device_context &&
        g_uiScale == settings.uiScale)
    {
        UpdateWindowFlags(hwnd, settings);
        return;
    }

    ShutdownUI();

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();

    if (imguiFilePath.empty())
    {
        imguiFilePath = GetDataFile(IMGUI_FILE_NAME).string();
    }

    io.IniFilename = imguiFilePath.c_str();

    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;     // Enable Keyboard Controls
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;      // Enable Gamepad Controls

    // load Segoe UI font
    float fontSize = 20.0f * settings.uiScale;
    io.Fonts->Clear();

    ImFont* arial_font = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", fontSize);
    io.Fonts->Build();

    // Setup Dear ImGui style
    ImGui::StyleColorsDark();

    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(device, device_context);

    g_uiDevice = device;
    g_uiDeviceContext = device_context;
    g_uiScale = settings.uiScale;

    // first initialization
    if (firstInit)
    {
        PostMessage(hwnd, WM_TOGGLE_CONFIG_WINDOW, 1, 0);
    }
    firstInit = false;

    UpdateWindowFlags(hwnd, settings);
}


bool RenderUI(HWND hwnd, AppSettings& settings, HotkeyManager& hotkeyManager, UINT gameWidth, UINT gameHeight, bool resetPos, std::string log)
{
    // Start the Dear ImGui frame
    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();

    ImGuiIO& io = ImGui::GetIO();
    if (io.DeltaTime <= 0.0f || io.DeltaTime > 0.1f)
        io.DeltaTime = 1.0f / 60.0f;

    ImGui::NewFrame();

    if (resetPos)
    {
        ImVec2 center = ImGui::GetMainViewport()->GetCenter();
        ImGui::SetNextWindowPos(center, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    }

    bool open = true;
    ImGui::Begin("Ambient Light", &open, 0);

    const auto& showUiHotkey = settings.hotkeys[static_cast<size_t>(HotkeyAction::ShowUI)];
    if (showUiHotkey.IsValid())
    {
        ImGui::Text("Press Esc, %s, or the system tray icon to show or hide this window.", HotkeyToString(showUiHotkey).c_str());
    }
    else
    {
        ImGui::Text("Press Esc or the system tray icon to show or hide this window.");
    }

    // Effects enable/disable status bar
    ImGui::Checkbox("Effects Enabled", &settings.effectsEnabled);
    ImGui::SameLine();
    if (settings.effectsEnabled)
    {
        ImGui::TextColored(ImVec4(0.35f, 0.90f, 0.45f, 1.0f), "[Active]");
    }
    else
    {
        ImGui::TextColored(ImVec4(0.95f, 0.40f, 0.35f, 1.0f), "[Disabled]");
    }
    const auto& toggleEffectsHotkey = settings.hotkeys[static_cast<size_t>(HotkeyAction::ToggleEffects)];
    if (toggleEffectsHotkey.IsValid())
    {
        ImGui::SameLine();
        ImGui::TextDisabled("(%s)", HotkeyToString(toggleEffectsHotkey).c_str());
    }

    ImGui::Separator();

    if (ImGui::BeginTabBar("Configurations"))
    {
        if (ImGui::BeginTabItem("Game/Content Resolution"))
        {
            auto displays = GetAvailableDisplays();

            if (1 < displays.size())
            {
                if (ImGui::BeginCombo("Display", std::to_string(settings.display).c_str(), 0))
                {

                    for (size_t i = 0; i < displays.size(); ++i)
                    {
                        bool selected = (settings.display == i);

                        char label[256] = { 0 };
                        sprintf_s(label, "%lld: %d x %d", i, displays[i].width, displays[i].height);
                        if (ImGui::Selectable(label, selected))
                        {
                            settings.display = (int)i;
                            SaveSettings(settings);
                            PostMessage(hwnd, WM_DISPLAYCHANGE, 0, 0);
                        }
                    }
                    ImGui::EndCombo();
                }
            }

            if (ImGui::Checkbox("HDR Support", &settings.hdrSupport))
            {
                SaveSettings(settings);
                PostMessage(hwnd, WM_DISPLAYCHANGE, 0, 0);
            }
            ItemHelp("Process in HDR format when possible.");

            if (ImGui::CollapsingHeader("Detection", ImGuiTreeNodeFlags_DefaultOpen))
            {
                if (ImGui::Checkbox("Auto Detect", &settings.useAutoDetection))
                    SaveSettings(settings);

                if (settings.useAutoDetection)
                {
                    ImGui::Text("Detected: %d x %d", gameWidth, gameHeight);


                    if (ImGui::Checkbox("Light Peek", &settings.autoDetectionLightMask))
                    {
                        SaveSettings(settings);
                    }
                    ItemHelp(
                        "Preserve bright highlights that appear inside detected black-bar regions. "
                        "Enable this when you want small bright UI elements or overlays on letterboxed video "
                        "to remain visible instead of being masked out by the black-bar detection.");

                    int brightnessPercent = (int)(settings.autoDetectionBrightnessThreshold * 100);
                    if (ImGui::DragInt("Detection Brightness", &brightnessPercent, 0.1f, 1, 100, "%d%%"))
                    {
                        settings.autoDetectionBrightnessThreshold = float(brightnessPercent) / 100.0f;
                        SaveSettings(settings);
                    }
                    ItemHelp(
                        "Brightness threshold used to classify pixels as \"black\" for detection. "
                        "Pixels darker than this value are considered part of black bars.\n"
                        "Lower values make the detector stricter (only very dark pixels count as black); "
                        "higher values make it more permissive. Range: 1% (dark) to 100% (bright).");

                    int blackRatioPercent = (int)(settings.autoDetectionBlackRatio * 100);
                    if (ImGui::DragInt("Detection Ratio", &blackRatioPercent, 0.1f, 1, 100, "%d%%"))
                    {
                        settings.autoDetectionBlackRatio = float(blackRatioPercent) / 100.0f;
                        SaveSettings(settings);
                    }
                    ItemHelp(
                        "Proportion of an analyzed area that must be below the brightness threshold to "
                        "classify that area as a black bar.\n"
                        "Increase this to avoid false positives (requires more of the area to be dark), "
                        "or decrease to detect thinner/partial bars.");
                    if (ImGui::DragInt("Detection Interval", (int*)&settings.autoDetectionTime, 0.1f, 1, 3000, "%d ms"))
                    {
                        SaveSettings(settings);
                    }
                    ItemHelp("How often auto-detection scans the screen for black-bar changes. Lower values react faster; higher values reduce overhead.");

                    if (ImGui::Checkbox("Symmetric", &settings.autoDetectionSymmetricBars))
                    {
                        SaveSettings(settings);
                    }
                    ItemHelp("Force detected black bars to be symmetric and align to the smaller side.");

                    if (ImGui::Checkbox("Reserved Area", &settings.autoDetectionReservedArea))
                    {
                        SaveSettings(settings);
                    }
                    ItemHelp(
                        "Exclude a centered rectangular region from black-bar detection.\n"
                        "You can define it using pixel width/height (1920, 1080) or aspect ratio (e.g. 16, 9).");
                    if (settings.autoDetectionReservedArea)
                    {
                        int reservedSize[2] = { (int)settings.autoDetectionReservedWidth, (int)settings.autoDetectionReservedHeight };
                        if (ImGui::InputInt2("", reservedSize, ImGuiInputTextFlags_CharsDecimal))
                        {
                            settings.autoDetectionReservedWidth = (UINT)max(0, reservedSize[0]);
                            settings.autoDetectionReservedHeight = (UINT)max(0, reservedSize[1]);

                            SaveSettings(settings);
                        }
                    }
                    if (ImGui::Checkbox("Inner Detection", &settings.autoDetectionInner))
                    {
                        SaveSettings(settings);
                    }
                    ItemHelp("Perform detection for additional black bars. (experimental)");
                    if (settings.autoDetectionInner)
                    {
                        if (ImGui::Checkbox("Scale to fit screen", &settings.autoDetectionZoom))
                        {
                            SaveSettings(settings);
                        }
                        ItemHelp(
                            "Scale the inner area to fit the screen. (experimental)\n"
                            "Recommended for video only, not for gaming. Mouse input will not be accurate.");
                    }
                }
                else
                {
                    if (ImGui::BeginCombo("Presets", settings.resolutions.current.c_str(), 0))
                    {
                        for (auto& res : settings.resolutions.available)
                        {
                            bool selected = settings.resolutions.current == res.name;
                            if (ImGui::Selectable(res.name.c_str(), &selected))
                            {
                                settings.resolutions.current = res.name;
                                SaveSettings(settings);
                            }
                        }
                        ImGui::EndCombo();
                    }

                    bool updateResolution = false;
                    int res_input[2] = { (int)settings.gameWidth, (int)settings.gameHeight };
                    if (ImGui::InputInt2("", res_input, ImGuiInputTextFlags_CharsDecimal))
                        updateResolution = true;
                    ItemHelp("Content size for the selected preset. Enter pixel dimensions (e.g. 1920, 1080) or an aspect ratio (e.g. 16, 9).");

                    if (updateResolution)
                    {
                        for (auto& res : settings.resolutions.available)
                        {
                            if (settings.resolutions.current == res.name)
                            {
                                res.width = res_input[0];
                                res.height = res_input[1];
                                break;
                            }
                        }

                        SaveSettings(settings);
                    }

                    ImGui::Text("Selected: %d x %d", gameWidth, gameHeight);
                }
            }


            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Effects"))
        {
            if (!settings.effectsEnabled)
            {
                ImGui::TextColored(ImVec4(0.95f, 0.65f, 0.25f, 1.0f),
                    "Effects are currently disabled. Re-enable above or via hotkey.");
            }

            const char* effectNames[] = {
                "Blur",
                "Reflective Surface",
                "Virtual Ambilight LED"
            };
            int currentEffect = (int)settings.effectType;
            if (currentEffect < 0 || currentEffect >= IM_ARRAYSIZE(effectNames))
                currentEffect = 0;
            if (ImGui::Combo("Effect", &currentEffect, effectNames, IM_ARRAYSIZE(effectNames)))
            {
                settings.effectType = (EffectType)currentEffect;
                SaveSettings(settings);
            }

            ImGui::PushID("EffectParams");
            if (settings.effectType == EffectType::Blur)
            {
                ImGui::SeparatorText("Blur");
                if (ImGui::DragInt("Passes", (int*)&settings.blurPasses, 0.1f, 0, 128))
                {
                    SaveSettings(settings);
                }
                ItemHelp("Number of blur passes applied. Higher values produce a smoother glow at higher GPU cost.");

                if (ImGui::DragInt("Samples", (int*)&settings.blurSamples, 0.1f, 1, 63))
                {
                    SaveSettings(settings);
                }
                ItemHelp("Kernel sample count per blur pass. Larger values widen each pass.");

                if (ImGui::DragInt("Downsampling Levels", (int*)&settings.mipmapLevels, 0.1f, 0, 12))
                {
                    SaveSettings(settings);
                }
                ItemHelp("Number of mipmap levels to downsample before blurring. Higher values give a softer, wider glow and reduce GPU usage.");
            }
            else if (settings.effectType == EffectType::ContactBlur)
            {
                ImGui::SeparatorText("Reflective Surface");
                int clearPercent = (int)(settings.contactBlurClearZone * 100.0f);
                if (ImGui::SliderInt("Clear Reflection Zone", &clearPercent, 0, 80, "%d%%"))
                {
                    settings.contactBlurClearZone = (float)clearPercent / 100.0f;
                    SaveSettings(settings);
                }
                ItemHelp("Percentage of the black bar width next to the game with crystal-clear mirror reflections.");

                if (ImGui::DragFloat("Diffusion Strength", &settings.contactBlurMaxBlur, 0.05f, 0.1f, 3.0f, "%.2f"))
                {
                    SaveSettings(settings);
                }
                ItemHelp("Frosted glass diffusion intensity at the outer display bezel.");

                if (ImGui::DragFloat("Diffusion Falloff", &settings.contactBlurFalloff, 0.05f, 0.2f, 4.0f, "%.2f"))
                {
                    SaveSettings(settings);
                }
                ItemHelp(
                    "Curve controlling how quickly reflections transition from clear to frosted glass.\n"
                    "1.0 = linear spread, 2.0 = sharp transition towards the outer edge.");
            }
            else if (settings.effectType == EffectType::VirtualLed)
            {
                ImGui::SeparatorText("Virtual Ambilight LED");
                int zones = (int)settings.ledZoneCount;
                if (ImGui::SliderInt("LED Zones", &zones, 2, 32))
                {
                    settings.ledZoneCount = (UINT)zones;
                    SaveSettings(settings);
                }
                ItemHelp("Number of virtual LED segments along each content edge.");
                if (ImGui::DragFloat("Cone Spread", &settings.ledSpread, 0.05f, 0.25f, 3.0f, "%.2f"))
                    SaveSettings(settings);
                ItemHelp("How widely each LED's light cone spreads and blends with neighboring zones.");
                if (ImGui::DragFloat("Distance Falloff", &settings.ledFalloff, 0.05f, 0.0f, 4.0f, "%.2f"))
                    SaveSettings(settings);
                ItemHelp("How quickly LED brightness fades toward the outer display bezel.");
                if (ImGui::DragFloat("Saturation", &settings.ledSaturation, 0.05f, 0.5f, 2.5f, "%.2f"))
                    SaveSettings(settings);
                ItemHelp("Color vibrancy multiplier for the LED glow (1.0 = original color).");
                if (ImGui::DragFloat("Sample Depth", &settings.ledSampleDepth, 0.01f, 0.01f, 0.45f, "%.2f"))
                    SaveSettings(settings);
                ItemHelp("How far inward from the content edge colors are sampled. Lower values hug the border; higher values average deeper into the scene.");
            }
            ImGui::PopID();

            ImGui::SeparatorText("Vignette");
            ImGui::PushID("Vignette");
            {
                if (ImGui::Checkbox("Enabled", &settings.vignetteEnabled))
                    SaveSettings(settings);

                if (ImGui::DragFloat("Intensity", (float*)&settings.vignetteIntensity, 0.01f, 0.0f, 1.0f))
                {
                    SaveSettings(settings);
                }

                if (ImGui::DragFloat("Radius", (float*)&settings.vignetteRadius, 0.01f, 0.0f, 1.0f))
                {
                    SaveSettings(settings);
                }

                if (ImGui::DragFloat("Smoothness", (float*)&settings.vignetteSmoothness, 0.01f, 0.0f, 1.0f))
                {
                    SaveSettings(settings);
                }
            }
            ImGui::PopID();

            ImGui::SeparatorText("Misc");
            if (ImGui::DragInt("Frame Rate", (int*)&settings.frameRate, 0.1f, 10, 500))
            {
                SaveSettings(settings);
            }
            ItemHelp("Target update rate for the ambient effect. Lower values reduce GPU usage.");

            if (ImGui::DragInt("Transition", &settings.transitionTimeMs, 1.0f, 0, 5000, "%d ms"))
            {
                settings.transitionTimeMs = std::clamp(settings.transitionTimeMs, 0, 5000);
                SaveSettings(settings);
            }
            ItemHelp("Temporal color smoothing. 0 disables it; 300-1000 ms is a useful range.");

            if (ImGui::Checkbox("Dithering", &settings.dithering))
                SaveSettings(settings);
            ItemHelp("Apply triangular-PDF dithering on final output to reduce gradient banding.");
            if (settings.dithering)
            {
                if (ImGui::DragFloat("Dither Strength", &settings.ditherStrength, 0.1f, 0.5f, 16.0f, "%.1fx"))
                    SaveSettings(settings);
                ItemHelp("Multiplier in LSBs (1.0x = standard 1 LSB). Higher values further mask dark banding with subtle grain.");
            }

            if (settings.effectType == EffectType::Blur)
            {
                if (ImGui::DragInt("Zoom", (int*)&settings.zoom, 1, 0, 16))
                {
                    settings.zoom = std::clamp(settings.zoom, 0u, 16u);
                    SaveSettings(settings);
                }
                ItemHelp("Trims pixels inward from the content edge before blurring to avoid dark borders or HUD elements bleeding into the glow.");
            }

            if (settings.effectType == EffectType::Blur || settings.effectType == EffectType::ContactBlur)
            {
                if (ImGui::DragFloat("Stretch", &settings.stretchFactor, 0.01f, 0.1f, 5.0f))
                    SaveSettings(settings);
                ItemHelp("Controls how much of the content edge is sampled and stretched across the black bars. Higher values stretch a narrower edge strip.");
            }

            if (settings.effectType == EffectType::Blur)
            {
                if (ImGui::Checkbox("Mirrored", &settings.mirrored))
                    SaveSettings(settings);
                ItemHelp("Mirrors the content edge into the black bars for a seamless boundary.");
            }

            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("UI"))
        {
            if (ImGui::Checkbox("Show in taskbar", &settings.showInTaskbar))
            {
                SaveSettings(settings);
            }
            ItemHelp("Show or hide this app in the Windows taskbar and Alt+Tab. When hidden, use the system tray icon or a hotkey to open settings.");
            if (settings.showInTaskbar)
            {
                if (ImGui::Checkbox("Auto open settings", &settings.popupConfigOnFocus))
                {
                    SaveSettings(settings);
                }
                ItemHelp("Automatically open the settings window when the application is focused.");
            }
            if (ImGui::DragFloat("UI Scale", &settings.uiScale, 0.1f, 0.5f, 3.0f))
            {
                SaveSettings(settings);
            }

            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Hotkeys"))
        {
            ImGui::TextDisabled("Click a hotkey field and press a key combination. Press Esc to cancel.");
            ImGui::Spacing();

            if (ImGui::BeginTable("HotkeysTable", 4,
                ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH))
            {
                ImGui::TableSetupColumn("Action", ImGuiTableColumnFlags_WidthStretch, 1.2f);
                ImGui::TableSetupColumn("Hotkey", ImGuiTableColumnFlags_WidthStretch, 1.4f);
                ImGui::TableSetupColumn("##Clear", ImGuiTableColumnFlags_WidthFixed, 60.0f);
                ImGui::TableSetupColumn("Status", ImGuiTableColumnFlags_WidthStretch, 1.2f);
                ImGui::TableHeadersRow();

                for (size_t i = 0; i < static_cast<size_t>(HotkeyAction::Count); ++i)
                {
                    HotkeyAction action = static_cast<HotkeyAction>(i);
                    const HotkeyBinding& binding = settings.hotkeys[i];
                    bool isRecording = (g_recordingAction.has_value() && *g_recordingAction == action);

                    ImGui::TableNextRow();
                    ImGui::PushID(static_cast<int>(i));

                    // Action label
                    ImGui::TableSetColumnIndex(0);
                    ImGui::AlignTextToFramePadding();
                    ImGui::TextUnformatted(GetHotkeyActionName(action));
                    ItemTooltip(GetHotkeyActionDescription(action));

                    // Hotkey capture button
                    ImGui::TableSetColumnIndex(1);
                    std::string btnLabel;
                    if (isRecording)
                    {
                        std::string heldMods = ModifiersToString(GetCurrentModifiers());
                        btnLabel = heldMods.empty() ? "Press keys..." : (heldMods + "+...");
                        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.45f, 0.75f, 1.0f));
                        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.25f, 0.52f, 0.85f, 1.0f));
                    }
                    else
                    {
                        btnLabel = binding.IsValid() ? HotkeyToString(binding) : "Not Set";
                    }

                    if (ImGui::Button((btnLabel + "##Record").c_str(), ImVec2(-FLT_MIN, 0.0f)))
                    {
                        if (isRecording)
                        {
                            g_recordingAction.reset();
                            g_recordWarning.clear();
                            hotkeyManager.Resume(hwnd, settings.hotkeys);
                        }
                        else
                        {
                            g_recordingAction = action;
                            g_recordWarning.clear();
                            hotkeyManager.Suspend(hwnd);
                        }
                    }

                    if (isRecording)
                    {
                        ImGui::PopStyleColor(2);
                    }

                    // Clear button
                    ImGui::TableSetColumnIndex(2);
                    bool canClear = binding.IsValid() || isRecording;
                    ImGui::BeginDisabled(!canClear);
                    if (ImGui::Button("Clear", ImVec2(-FLT_MIN, 0.0f)))
                    {
                        if (isRecording)
                        {
                            g_recordingAction.reset();
                            g_recordWarning.clear();
                        }
                        settings.hotkeys[i] = HotkeyBinding{};
                        SaveSettings(settings);
                        if (hotkeyManager.IsSuspended())
                        {
                            hotkeyManager.Resume(hwnd, settings.hotkeys);
                        }
                        else
                        {
                            PostMessage(hwnd, WM_HOTKEYS_CHANGED, 0, 0);
                        }
                    }
                    ImGui::EndDisabled();

                    // Status column
                    ImGui::TableSetColumnIndex(3);
                    ImGui::AlignTextToFramePadding();
                    if (isRecording)
                    {
                        ImGui::TextColored(ImVec4(0.95f, 0.80f, 0.30f, 1.0f), "Recording...");
                    }
                    else
                    {
                        const HotkeyState& state = hotkeyManager.GetState(action);
                        switch (state.status)
                        {
                        case HotkeyStatus::Registered:
                            ImGui::TextColored(ImVec4(0.35f, 0.90f, 0.45f, 1.0f), "Active");
                            break;
                        case HotkeyStatus::Failed:
                            ImGui::TextColored(ImVec4(0.95f, 0.40f, 0.35f, 1.0f), "%s", state.error.c_str());
                            break;
                        case HotkeyStatus::Unbound:
                        default:
                            ImGui::TextDisabled("Unbound");
                            break;
                        }
                    }

                    ImGui::PopID();
                }

                ImGui::EndTable();
            }

            if (!g_recordWarning.empty())
            {
                ImGui::Spacing();
                ImGui::TextColored(ImVec4(0.95f, 0.65f, 0.25f, 1.0f), "%s", g_recordWarning.c_str());
            }

            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Log"))
        {
            if (ImGui::Button("Copy"))
            {
                ImGui::SetClipboardText(log.c_str());
            }
            ImGui::TextWrapped(log.c_str());
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }

    ImGui::Separator();

    if (ImGui::Button("Exit"))
        PostQuitMessage(0);

    ImGui::SameLine();
    ImGui::TextDisabled("%.1f FPS (%.2f ms/frame)", io.Framerate, 1000.0f / io.Framerate);

    const char* tipsLabel = "Edit tips (?)";
    float tipsWidth = ImGui::CalcTextSize(tipsLabel).x;
    float afterFpsX = ImGui::GetItemRectMax().x - ImGui::GetWindowPos().x + ImGui::GetStyle().ItemSpacing.x;
    float rightAlignedX = ImGui::GetWindowContentRegionMax().x - tipsWidth;
    ImGui::SameLine(max(afterFpsX, rightAlignedX));
    HelpMarker(
        "Click and drag a slider or number to edit.\n"
        "Hold Shift/Alt for faster/slower edits.\n"
        "Double-click or Ctrl+click to type a value.",
        tipsLabel);

    ImGui::End();

    if (!open && g_recordingAction.has_value())
    {
        g_recordingAction.reset();
        g_recordWarning.clear();
        hotkeyManager.Resume(hwnd, settings.hotkeys);
    }

    ImGui::Render();

    return open;
}

void UpdateWindowFlags(HWND hwnd, AppSettings& settings)
{
    LONG_PTR oldExStyle = GetWindowLongPtr(hwnd, GWL_EXSTYLE);
    LONG_PTR exStyle = oldExStyle;
    if (settings.showInTaskbar)
    {
        exStyle |= WS_EX_APPWINDOW;
        exStyle &= ~WS_EX_TOOLWINDOW;
    }
    else
    {
        exStyle |= WS_EX_TOOLWINDOW;
        exStyle &= ~WS_EX_APPWINDOW;
    }

    if (settings.popupConfigOnFocus)
    {
        exStyle |= WS_EX_NOACTIVATE;
    }
    else
    {
        exStyle &= ~WS_EX_NOACTIVATE;
    }

    if (exStyle == oldExStyle)
        return;

    const LONG_PTR taskbarMask = WS_EX_APPWINDOW | WS_EX_TOOLWINDOW;
    const bool taskbarStyleChanged = (exStyle & taskbarMask) != (oldExStyle & taskbarMask);
    const bool wasVisible = IsWindowVisible(hwnd) != FALSE;
    const bool wasForeground = (GetForegroundWindow() == hwnd);

    if (taskbarStyleChanged && wasVisible)
    {
        g_suppressDeactivate = true;
        ShowWindow(hwnd, SW_HIDE);
    }

    SetWindowLongPtr(hwnd, GWL_EXSTYLE, exStyle);
    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);

    if (taskbarStyleChanged && wasVisible)
    {
        ShowWindow(hwnd, wasForeground ? SW_SHOW : SW_SHOWNA);
        if (wasForeground)
            SetForegroundWindow(hwnd);
        g_suppressDeactivate = false;
    }
}
