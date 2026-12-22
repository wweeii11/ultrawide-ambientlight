#include "common.h"
#include "inipp.h"
#include <fstream>
#include <shlobj.h>

const std::wstring TEST_FILE = L"test.temp";
const std::wstring CONFIG_FILE_NAME = L"config.ini";
const std::wstring APP_SUBFOLDER = L"ultrawide-ambientlight";

ULONGLONG lastCheckTime = 0;
FILETIME lastWriteTime = {};

std::wstring configFilePath = L"";

#define UPDATE_INTERVAL 250

namespace fs = std::filesystem;

bool IsWritable(const fs::path& path) {
    // If file doesn't exist, check if the directory is writable by trying to create a dummy file
    if (!fs::exists(path)) {
        std::ofstream testFile(path);
        if (testFile.is_open()) {
            testFile.close();
            fs::remove(path);
            return true;
        }
        return false;
    }

    // If file exists, try to open it for appending
    std::ofstream file(path, std::ios::app);
    return file.is_open();
}

fs::path GetDataPath()
{
    // first try to open CONFIG_FILE_DEFAULT and see if it's writable
    // if it's writable, set CurrentConfigFile to that
    fs::path defaultPath = fs::current_path();

    // 1. Try to use the local directory (portable mode logic)
    if (IsWritable(defaultPath / TEST_FILE)) {
        return defaultPath;
    }

    // if it's not writable, that means application is running from a protected location
    // check if config.ini exists in appdata\local\ultrawide-ambientlight\
    // if not exists, create the folder and copy default config there 
    PWSTR szPath = NULL;
    // FOLDERID_LocalAppData corresponds to %LOCALAPPDATA%
    HRESULT hr = SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, NULL, &szPath);

    if (SUCCEEDED(hr)) {
        fs::path localAppData(szPath);
        CoTaskMemFree(szPath); // Free the memory allocated by Windows

        fs::path appFolder = localAppData / APP_SUBFOLDER;

        // Create directory if it doesn't exist
        if (!fs::exists(appFolder)) {
            fs::create_directories(appFolder);
        }

        return appFolder;
    }

    return defaultPath;
}

fs::path GetDataFile(std::wstring fileName)
{
    fs::path dataPath = GetDataPath();
    fs::path fullPath = dataPath / fileName;
    return fullPath;
}

std::wstring GetCurrentConfigFilePath()
{
    if (configFilePath.empty())
    {
        configFilePath = GetDataFile(CONFIG_FILE_NAME).wstring();
    }

    return configFilePath;
}

FILETIME GetFileLastWriteTime(LPCWSTR filePath)
{
    FILETIME ftWrite = { 0 };

    // Open the file to get its attributes
    HANDLE hFile = CreateFileW(
        filePath,
        GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        NULL,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        NULL
    );

    if (hFile == INVALID_HANDLE_VALUE)
    {
        hFile = CreateFileW(
            filePath,
            GENERIC_WRITE,
            FILE_SHARE_READ | FILE_SHARE_WRITE,
            NULL,
            CREATE_NEW,
            FILE_ATTRIBUTE_NORMAL,
            NULL
        );
    }

    if (hFile != INVALID_HANDLE_VALUE) {
        // Get the last write time
        GetFileTime(hFile, NULL, NULL, &ftWrite);
        CloseHandle(hFile);
    }

    return ftWrite;
}

BOOL CompareFileTime(FILETIME first, FILETIME second) {
    return (first.dwLowDateTime == second.dwLowDateTime && first.dwHighDateTime == second.dwHighDateTime);
}

bool ReadSettings(AppSettings& settings)
{
    ULONGLONG now = GetTickCount64();

    if (lastCheckTime != 0 && now < lastCheckTime + UPDATE_INTERVAL)
    {
        return false;
    }

    lastCheckTime = now;

    FILETIME currentWriteTime = GetFileLastWriteTime(GetCurrentConfigFilePath().c_str());
    if (CompareFileTime(currentWriteTime, lastWriteTime))
    {
        return false;
    }

    lastWriteTime = currentWriteTime;

    // read config file
    inipp::Ini<char> ini;
    std::ifstream is(GetCurrentConfigFilePath());
    ini.parse(is);
    ini.strip_trailing_comments();

    int effectType = (int)DEFAULT_EFFECT_TYPE;
    inipp::get_value(ini.sections["Game"], "EffectType", effectType);

    float contactBlurFalloff = DEFAULT_CONTACT_BLUR_FALLOFF;
    inipp::get_value(ini.sections["Game"], "ContactBlurFalloff", contactBlurFalloff);

    float contactBlurMaxBlur = DEFAULT_CONTACT_BLUR_MAX_BLUR;
    inipp::get_value(ini.sections["Game"], "ContactBlurMaxBlur", contactBlurMaxBlur);

    float contactBlurClearZone = DEFAULT_CONTACT_BLUR_CLEAR_ZONE;
    inipp::get_value(ini.sections["Game"], "ContactBlurClearZone", contactBlurClearZone);

    UINT ledZoneCount = DEFAULT_LED_ZONE_COUNT;
    inipp::get_value(ini.sections["Game"], "LedZoneCount", ledZoneCount);
    float ledSpread = DEFAULT_LED_SPREAD;
    inipp::get_value(ini.sections["Game"], "LedSpread", ledSpread);
    float ledFalloff = DEFAULT_LED_FALLOFF;
    inipp::get_value(ini.sections["Game"], "LedFalloff", ledFalloff);
    float ledSaturation = DEFAULT_LED_SATURATION;
    inipp::get_value(ini.sections["Game"], "LedSaturation", ledSaturation);
    float ledSampleDepth = DEFAULT_LED_SAMPLE_DEPTH;
    inipp::get_value(ini.sections["Game"], "LedSampleDepth", ledSampleDepth);

    int blur = DEFAULT_BLUR_PASSES;
    inipp::get_value(ini.sections["Game"], "BlurStrength", blur);

    int blurSamples = DEFAULT_BLUR_SAMPLES;
    inipp::get_value(ini.sections["Game"], "BlurSamples", blurSamples);

    int mipmapLevels = 5; // Default to level 5 (~1/32 size)
    inipp::get_value(ini.sections["Game"], "MipmapLevels", mipmapLevels);

    int frameRate = DEFAULT_FRAMERATE;
    inipp::get_value(ini.sections["Game"], "FrameRate", frameRate);

    int transitionTimeMs = DEFAULT_TRANSITION_TIME;
    inipp::get_value(ini.sections["Game"], "TransitionTime", transitionTimeMs);

    bool mirrored = DEFAULT_MIRRORED;
    inipp::get_value(ini.sections["Game"], "Mirrored", mirrored);

    bool stretched = DEFAULT_STRETCHED;
    inipp::get_value(ini.sections["Game"], "Stretched", stretched);

    float stretchFactor = DEFAULT_STRETCHED;
    if (!inipp::get_value(ini.sections["Game"], "StretchFactor", stretchFactor))
    {
        // for backward compatibility, if StretchFactor is missing, set it to 2.0f when Stretched is true, otherwise 1.0f
        stretchFactor = stretched ? 2.0f : 1.0f;
    }

    int zoom = DEFAULT_ZOOM;
    inipp::get_value(ini.sections["Game"], "Zoom", zoom);

    bool vignetteEnabled = DEFAULT_VIGNETTE_ENABLED;
    inipp::get_value(ini.sections["Game"], "VignetteEnabled", vignetteEnabled);

    float vignetteIntensity = DEFAULT_VIGNETTE_INTENSITY;
    inipp::get_value(ini.sections["Game"], "VignetteIntensity", vignetteIntensity);

    float vignetteRadius = DEFAULT_VIGNETTE_RADIUS;
    inipp::get_value(ini.sections["Game"], "VignetteRadius", vignetteRadius);

    float vignetteSmoothness = DEFAULT_VIGNETTE_SMOOTHNESS;
    inipp::get_value(ini.sections["Game"], "VignetteSmoothness", vignetteSmoothness);

    bool useAuto = DEFAULT_AUTO_DETECTION;
    inipp::get_value(ini.sections["Game"], "AutoDetection", useAuto);

    int autoDetectionTime = DEFAULT_AUTO_DETECTION_TIME;
    inipp::get_value(ini.sections["Game"], "AutoDetectionTime", autoDetectionTime);

    float autoDetectionBrightnessThreshold = DEFAULT_AUTO_DETECTION_BRIGHTNESS_THRESHOLD;
    inipp::get_value(ini.sections["Game"], "AutoDetectionBrightnessThreshold", autoDetectionBrightnessThreshold);

    float autoDetectionBlackRatio = DEFAULT_AUTO_DETECTION_BLACK_RATIO;
    inipp::get_value(ini.sections["Game"], "AutoDetectionBlackRatio", autoDetectionBlackRatio);

    bool autoDetectionLightMask = DEFAULT_AUTO_DETECTION_LIGHT_MASK;
    inipp::get_value(ini.sections["Game"], "AutoDetectionLightMask", autoDetectionLightMask);

    bool autoDetectionSymmetricBars = DEFAULT_AUTO_DETECTION_SYMMETRIC_BARS;
    inipp::get_value(ini.sections["Game"], "AutoDetectionSymmetricBars", autoDetectionSymmetricBars);

    bool autoDetectionReservedArea = DEFAULT_AUTO_DETECTION_RESERVED_AREA;
    inipp::get_value(ini.sections["Game"], "AutoDetectionReservedArea", autoDetectionReservedArea);

    UINT autoDetectionReservedWidth = DEFAULT_AUTO_DETECTION_RESERVED_WIDTH;
    inipp::get_value(ini.sections["Game"], "AutoDetectionReservedWidth", autoDetectionReservedWidth);

    UINT autoDetectionReservedHeight = DEFAULT_AUTO_DETECTION_RESERVED_HEIGHT;
    inipp::get_value(ini.sections["Game"], "AutoDetectionReservedHeight", autoDetectionReservedHeight);

    bool autoDetectionInner = DEFAULT_AUTO_DETECTION_INNER;
    inipp::get_value(ini.sections["Game"], "AutoDetectionInner", autoDetectionInner);

    bool autoDetectionZoom = DEFAULT_AUTO_DETECTION_ZOOM;
    inipp::get_value(ini.sections["Game"], "AutoDetectionZoom", autoDetectionZoom);

    UINT autoDetectionJitterTolerance = DEFAULT_AUTO_DETECTION_JITTER_TOLERANCE;
    inipp::get_value(ini.sections["Game"], "AutoDetectionJitterTolerance", autoDetectionJitterTolerance);

    UINT autoDetectionConfirmCount = DEFAULT_AUTO_DETECTION_CONFIRM_COUNT;
    inipp::get_value(ini.sections["Game"], "AutoDetectionConfirmCount", autoDetectionConfirmCount);

    bool showInTaskbar = DEFAULT_SHOW_IN_TASKBAR;
    inipp::get_value(ini.sections["UI"], "ShowInTaskbar", showInTaskbar);

    bool popupConfigOnFocus = DEFAULT_POPUP_CONFIG_ON_FOCUS;
    inipp::get_value(ini.sections["UI"], "PopupConfigOnFocus", popupConfigOnFocus);

    float uiScale = DEFAULT_UI_SCALE;
    inipp::get_value(ini.sections["UI"], "UIScale", uiScale);

    int display = DEFAULT_DISPLAY;
    inipp::get_value(ini.sections["Game"], "Display", display);

    bool hdrSupport = DEFAULT_HDR_SUPPORT;
    inipp::get_value(ini.sections["Game"], "HDRSupport", hdrSupport);

    bool dithering = DEFAULT_DITHERING;
    inipp::get_value(ini.sections["Game"], "Dithering", dithering);

    float ditherStrength = DEFAULT_DITHER_STRENGTH;
    inipp::get_value(ini.sections["Game"], "DitherStrength", ditherStrength);

    settings.loaded = true;
    settings.effectType = static_cast<EffectType>(effectType);
    settings.contactBlurFalloff = contactBlurFalloff;
    settings.contactBlurClearZone = contactBlurClearZone;
    settings.contactBlurMaxBlur = contactBlurMaxBlur;
    settings.ledZoneCount = ledZoneCount;
    settings.ledSpread = ledSpread;
    settings.ledFalloff = ledFalloff;
    settings.ledSaturation = ledSaturation;
    settings.ledSampleDepth = ledSampleDepth;
    settings.blurPasses = blur;
    settings.blurSamples = blurSamples;
    settings.mipmapLevels = mipmapLevels;
    settings.frameRate = frameRate;
    settings.transitionTimeMs = transitionTimeMs;
    settings.mirrored = mirrored;
    settings.stretched = stretched;
    settings.stretchFactor = stretchFactor;
    settings.zoom = zoom;
    settings.vignetteEnabled = vignetteEnabled;
    settings.vignetteIntensity = vignetteIntensity;
    settings.vignetteRadius = vignetteRadius;
    settings.vignetteSmoothness = vignetteSmoothness;
    settings.useAutoDetection = useAuto;
    settings.autoDetectionTime = autoDetectionTime;
    settings.autoDetectionBrightnessThreshold = autoDetectionBrightnessThreshold;
    settings.autoDetectionBlackRatio = autoDetectionBlackRatio;
    settings.autoDetectionLightMask = autoDetectionLightMask;
    settings.showInTaskbar = showInTaskbar;
    settings.popupConfigOnFocus = popupConfigOnFocus;
    settings.autoDetectionSymmetricBars = autoDetectionSymmetricBars;
    settings.autoDetectionReservedArea = autoDetectionReservedArea;
    settings.autoDetectionReservedWidth = autoDetectionReservedWidth;
    settings.autoDetectionReservedHeight = autoDetectionReservedHeight;
    settings.autoDetectionInner = autoDetectionInner;
    settings.autoDetectionZoom = autoDetectionZoom;
    settings.autoDetectionJitterTolerance = autoDetectionJitterTolerance;
    settings.autoDetectionConfirmCount = autoDetectionConfirmCount;
    settings.uiScale = uiScale;
    settings.hdrSupport = hdrSupport;
    settings.dithering = dithering;
    settings.ditherStrength = ditherStrength;

    for (size_t i = 0; i < static_cast<size_t>(HotkeyAction::Count); ++i)
    {
        HotkeyAction action = static_cast<HotkeyAction>(i);
        std::string hotkeyStr;
        inipp::get_value(ini.sections["Hotkeys"], GetHotkeyActionKey(action), hotkeyStr);
        settings.hotkeys[i] = StringToHotkey(hotkeyStr);
    }

    std::string currentRes = "";
    inipp::get_value(ini.sections["Game"], "Resolution", currentRes);

    settings.resolutions.current = currentRes;
    settings.resolutions.available.clear();

    for (auto const& sec : ini.sections)
    {
        std::string name = sec.first;

        if (name == "Game" or name == "UI" or name == "Hotkeys")
            continue;

        int res_width = 0;
        int res_height = 0;


        inipp::get_value(ini.sections[name.c_str()], "Width", res_width);
        inipp::get_value(ini.sections[name.c_str()], "Height", res_height);

        if (res_width == 0 || res_height == 0)
            continue;

        //settings.resolutions
        ResolutionSettings rs = {};
        rs.name = name;
        rs.width = res_width;
        rs.height = res_height;

        settings.resolutions.available.push_back(rs);

        if (name == currentRes)
        {
            settings.gameWidth = res_width;
            settings.gameHeight = res_height;
        }
    }

    // if ini config is missing, add some default sections
    if (settings.resolutions.available.size() == 0)
    {
        ResolutionSettings rs = {};
        rs.name = "16:9";
        rs.width = 16;
        rs.height = 9;
        settings.resolutions.available.push_back(rs);
        settings.resolutions.current = "16:9";

        rs.name = "4:3";
        rs.width = 4;
        rs.height = 3;
        settings.resolutions.available.push_back(rs);

        rs.name = "21:9";
        rs.width = 21;
        rs.height = 9;
        settings.resolutions.available.push_back(rs);
    }

    settings.display = display;
    auto displays = GetAvailableDisplays();
    if (settings.display < 0 || settings.display >= displays.size())
    {
        settings.display = 0;
    }

    return true;
}

void SaveSettings(AppSettings& settings)
{
    // config file
    inipp::Ini<char> ini;
    std::ifstream is(GetCurrentConfigFilePath());
    ini.parse(is);
    ini.strip_trailing_comments();

    ini.sections["Game"]["Display"] = std::to_string(settings.display);
    ini.sections["Game"]["Resolution"] = settings.resolutions.current;
    ini.sections["Game"]["EffectType"] = std::to_string(static_cast<int>(settings.effectType));
    ini.sections["Game"]["ContactBlurFalloff"] = std::to_string(settings.contactBlurFalloff);
    ini.sections["Game"]["ContactBlurClearZone"] = std::to_string(settings.contactBlurClearZone);
    ini.sections["Game"]["ContactBlurMaxBlur"] = std::to_string(settings.contactBlurMaxBlur);
    ini.sections["Game"]["LedZoneCount"] = std::to_string(settings.ledZoneCount);
    ini.sections["Game"]["LedSpread"] = std::to_string(settings.ledSpread);
    ini.sections["Game"]["LedFalloff"] = std::to_string(settings.ledFalloff);
    ini.sections["Game"]["LedSaturation"] = std::to_string(settings.ledSaturation);
    ini.sections["Game"]["LedSampleDepth"] = std::to_string(settings.ledSampleDepth);
    ini.sections["Game"]["BlurStrength"] = std::to_string(settings.blurPasses);
    ini.sections["Game"]["BlurSamples"] = std::to_string(settings.blurSamples);
    ini.sections["Game"]["MipmapLevels"] = std::to_string(settings.mipmapLevels);
    ini.sections["Game"]["FrameRate"] = std::to_string(settings.frameRate);
    ini.sections["Game"]["TransitionTime"] = std::to_string(settings.transitionTimeMs);
    ini.sections["Game"]["Mirrored"] = settings.mirrored ? "true" : "false";
    //ini.sections["Game"]["Stretched"] = settings.stretched ? "true" : "false";
    ini.sections["Game"]["StretchFactor"] = std::to_string(settings.stretchFactor);
    ini.sections["Game"]["Zoom"] = std::to_string(settings.zoom);
    ini.sections["Game"]["VignetteEnabled"] = settings.vignetteEnabled ? "true" : "false";
    ini.sections["Game"]["VignetteIntensity"] = std::to_string(settings.vignetteIntensity);
    ini.sections["Game"]["VignetteRadius"] = std::to_string(settings.vignetteRadius);
    ini.sections["Game"]["VignetteSmoothness"] = std::to_string(settings.vignetteSmoothness);
    ini.sections["Game"]["AutoDetection"] = settings.useAutoDetection ? "true" : "false";
    ini.sections["Game"]["AutoDetectionTime"] = std::to_string(settings.autoDetectionTime);
    ini.sections["Game"]["AutoDetectionBrightnessThreshold"] = std::to_string(settings.autoDetectionBrightnessThreshold);
    ini.sections["Game"]["AutoDetectionBlackRatio"] = std::to_string(settings.autoDetectionBlackRatio);
    ini.sections["Game"]["AutoDetectionLightMask"] = settings.autoDetectionLightMask ? "true" : "false";
    ini.sections["Game"]["AutoDetectionSymmetricBars"] = settings.autoDetectionSymmetricBars ? "true" : "false";
    ini.sections["Game"]["AutoDetectionReservedArea"] = settings.autoDetectionReservedArea ? "true" : "false";
    ini.sections["Game"]["AutoDetectionReservedWidth"] = std::to_string(settings.autoDetectionReservedWidth);
    ini.sections["Game"]["AutoDetectionReservedHeight"] = std::to_string(settings.autoDetectionReservedHeight);
    ini.sections["Game"]["AutoDetectionInner"] = settings.autoDetectionInner ? "true" : "false";
    ini.sections["Game"]["AutoDetectionZoom"] = settings.autoDetectionZoom ? "true" : "false";
    ini.sections["Game"]["AutoDetectionJitterTolerance"] = std::to_string(settings.autoDetectionJitterTolerance);
    ini.sections["Game"]["AutoDetectionConfirmCount"] = std::to_string(settings.autoDetectionConfirmCount);
    ini.sections["Game"]["HDRSupport"] = settings.hdrSupport ? "true" : "false";
    ini.sections["Game"]["Dithering"] = settings.dithering ? "true" : "false";
    ini.sections["Game"]["DitherStrength"] = std::to_string(settings.ditherStrength);
    ini.sections["UI"]["ShowInTaskbar"] = settings.showInTaskbar ? "true" : "false";
    ini.sections["UI"]["PopupConfigOnFocus"] = settings.popupConfigOnFocus ? "true" : "false";
    ini.sections["UI"]["UIScale"] = std::to_string(settings.uiScale);

    for (size_t i = 0; i < static_cast<size_t>(HotkeyAction::Count); ++i)
    {
        HotkeyAction action = static_cast<HotkeyAction>(i);
        ini.sections["Hotkeys"][GetHotkeyActionKey(action)] = HotkeyToString(settings.hotkeys[i]);
    }
    


    for (auto& res : settings.resolutions.available)
    {
        ini.sections[res.name]["Width"] = std::to_string(res.width);
        ini.sections[res.name]["Height"] = std::to_string(res.height);
    }

    is.close();

    std::ofstream os(GetCurrentConfigFilePath());
    ini.generate(os);
    os.close();
}

BOOL CALLBACK BuildMonitorListCallback(HMONITOR hMonitor, HDC hdcMonitor, LPRECT lprcMonitor, LPARAM dwData) {
    auto* monitorList = reinterpret_cast<std::vector<AvailableMonitor>*>(dwData);

    // 1. Get monitor geometry and system name
    MONITORINFOEX mi;
    mi.cbSize = sizeof(MONITORINFOEX);

    if (GetMonitorInfo(hMonitor, &mi)) {
        AvailableMonitor info;
        info.id = static_cast<int>(monitorList->size());
        info.device = mi.szDevice;
        info.rect = mi.rcMonitor;
        info.width = mi.rcMonitor.right - mi.rcMonitor.left;
        info.height = mi.rcMonitor.bottom - mi.rcMonitor.top;
        info.isPrimary = (mi.dwFlags & MONITORINFOF_PRIMARY) != 0;
        info.monitor = hMonitor;

        // 2. Fetch the human-readable driver name for the UI
        DISPLAY_DEVICE dd;
        dd.cb = sizeof(dd);
        // Passing mi.szDevice asks Windows for information about the monitor attached to that display path
        if (EnumDisplayDevices(mi.szDevice, 0, &dd, 0)) {
            info.friendlyName = dd.DeviceString;
        }
        else {
            info.friendlyName = L"Unknown Monitor";
        }

        monitorList->push_back(info);
    }

    return TRUE; // Continue enumerating next monitor
}

std::vector<AvailableMonitor> monitorList;

void RefreshDisplays()
{
    monitorList.clear();
    EnumDisplayMonitors(NULL, NULL, BuildMonitorListCallback, reinterpret_cast<LPARAM>(&monitorList));
}

std::vector<AvailableMonitor> GetAvailableDisplays()
{
    return monitorList;
}

RECT GetDisplayRect(int display)
{
    if (monitorList.empty())
    {
        RECT desktopRect = { 0,0,0,0 };
        GetWindowRect(GetDesktopWindow(), &desktopRect);
        return desktopRect;
    }
    if (display < 0 || display >= monitorList.size())
    {
        display = 0;
    }
    return monitorList[display].rect;
}

HMONITOR GetDisplayMonitor(int display)
{
    if (monitorList.empty())
    {
        return MonitorFromWindow(GetDesktopWindow(), MONITOR_DEFAULTTOPRIMARY);
    }
    if (display < 0 || display >= monitorList.size())
    {
        display = 0;
    }
    return monitorList[display].monitor;
}
