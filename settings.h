#pragma once

#include <vector>
#include <string>
#include <filesystem>

#include "windows.h"
#include "hotkey.h"

#define DEFAULT_BLUR_SAMPLES        5
#define DEFAULT_BLUR_PASSES		    3
#define DEFAULT_BLUR_DOWNSCALE	    64
#define DEFAULT_ZOOM                1
#define DEFAULT_FRAMERATE	        30
#define DEFAULT_TRANSITION_TIME     500
#define DEFAULT_MIRRORED	        true
#define DEFAULT_STRETCHED           true
#define DEFAULT_STRETCH_FACTOR      2.0f
#define DEFAULT_VIGNETTE_ENABLED    true
#define DEFAULT_VIGNETTE_INTENSITY  1.0f
#define DEFAULT_VIGNETTE_RADIUS     0.99f
#define DEFAULT_VIGNETTE_SMOOTHNESS 0.4f
#define DEFAULT_AUTO_DETECTION      true
#define DEFAULT_AUTO_DETECTION_TIME 500
#define DEFAULT_AUTO_DETECTION_BRIGHTNESS_THRESHOLD 0.03f
#define DEFAULT_AUTO_DETECTION_BLACK_RATIO 0.60f
#define DEFAULT_AUTO_DETECTION_LIGHT_MASK true
#define DEFAULT_AUTO_DETECTION_SYMMETRIC_BARS false
#define DEFAULT_AUTO_DETECTION_RESERVED_AREA false
#define DEFAULT_AUTO_DETECTION_RESERVED_WIDTH 16
#define DEFAULT_AUTO_DETECTION_RESERVED_HEIGHT 9
#define DEFAULT_SHOW_IN_TASKBAR     true
#define DEFAULT_POPUP_CONFIG_ON_FOCUS     true
#define DEFAULT_UI_SCALE               1.0f
#define DEFAULT_MIPMAP_LEVELS          5
#define DEFAULT_DISPLAY                0
#define DEFAULT_AUTO_DETECTION_INNER false
#define DEFAULT_AUTO_DETECTION_JITTER_TOLERANCE 4
#define DEFAULT_AUTO_DETECTION_CONFIRM_COUNT 2
#define DEFAULT_HDR_SUPPORT          true
#define DEFAULT_AUTO_DETECTION_ZOOM  false
#define DEFAULT_DITHERING            true
#define DEFAULT_DITHER_STRENGTH      4.0f

#define DEFAULT_CONTACT_BLUR_FALLOFF     1.5f
#define DEFAULT_CONTACT_BLUR_CLEAR_ZONE  0.25f
#define DEFAULT_CONTACT_BLUR_MAX_BLUR    1.0f

#define DEFAULT_LED_ZONE_COUNT           10
#define DEFAULT_LED_SPREAD               1.65f
#define DEFAULT_LED_FALLOFF              1.40f
#define DEFAULT_LED_SATURATION           1.35f
#define DEFAULT_LED_SAMPLE_DEPTH         0.12f

enum class EffectType : int
{
    Blur = 0,
    ContactBlur = 1,
    VirtualLed = 2,
};

#define DEFAULT_EFFECT_TYPE         EffectType::Blur

struct ResolutionSettings
{
    std::string name = "";
    UINT width = 0;
    UINT height = 0;
};

struct Resolutions
{
    std::string current;
    std::vector<ResolutionSettings> available;
};

struct AvailableMonitor {
    int id;
    std::wstring device;     // "\\.\\DISPLAY1"
    std::wstring friendlyName;
    RECT rect;
    int width;
    int height;
    bool isPrimary;
    HMONITOR monitor;
};

struct AppSettings
{
    bool loaded = false;
    int display = DEFAULT_DISPLAY;
    EffectType effectType = DEFAULT_EFFECT_TYPE;
    float contactBlurFalloff = DEFAULT_CONTACT_BLUR_FALLOFF;
    float contactBlurClearZone = DEFAULT_CONTACT_BLUR_CLEAR_ZONE;
    float contactBlurMaxBlur = DEFAULT_CONTACT_BLUR_MAX_BLUR;

    UINT ledZoneCount = DEFAULT_LED_ZONE_COUNT;
    float ledSpread = DEFAULT_LED_SPREAD;
    float ledFalloff = DEFAULT_LED_FALLOFF;
    float ledSaturation = DEFAULT_LED_SATURATION;
    float ledSampleDepth = DEFAULT_LED_SAMPLE_DEPTH;
    UINT gameWidth = 0;
    UINT gameHeight = 0;
    UINT mipmapLevels = DEFAULT_MIPMAP_LEVELS;
    UINT blurPasses = DEFAULT_BLUR_PASSES;
    UINT blurSamples = DEFAULT_BLUR_SAMPLES;
    UINT frameRate = DEFAULT_FRAMERATE;
    int transitionTimeMs = DEFAULT_TRANSITION_TIME;
    bool mirrored = DEFAULT_MIRRORED;
    bool stretched = DEFAULT_STRETCHED;
    float stretchFactor = DEFAULT_STRETCH_FACTOR;
    UINT zoom = DEFAULT_ZOOM;
    bool vignetteEnabled = DEFAULT_VIGNETTE_ENABLED;
    float vignetteIntensity = DEFAULT_VIGNETTE_INTENSITY;
    float vignetteRadius = DEFAULT_VIGNETTE_RADIUS;
    float vignetteSmoothness = DEFAULT_VIGNETTE_SMOOTHNESS;
    Resolutions resolutions;
    bool useAutoDetection = DEFAULT_AUTO_DETECTION;
    float autoDetectionBrightnessThreshold = DEFAULT_AUTO_DETECTION_BRIGHTNESS_THRESHOLD;
    float autoDetectionBlackRatio = DEFAULT_AUTO_DETECTION_BLACK_RATIO;
    int autoDetectionTime = DEFAULT_AUTO_DETECTION_TIME;
    bool autoDetectionLightMask = DEFAULT_AUTO_DETECTION_LIGHT_MASK;
    bool autoDetectionSymmetricBars = DEFAULT_AUTO_DETECTION_SYMMETRIC_BARS;
    bool autoDetectionReservedArea = DEFAULT_AUTO_DETECTION_RESERVED_AREA;
    UINT autoDetectionReservedWidth = DEFAULT_AUTO_DETECTION_RESERVED_WIDTH;
    UINT autoDetectionReservedHeight = DEFAULT_AUTO_DETECTION_RESERVED_HEIGHT;
    bool autoDetectionInner = DEFAULT_AUTO_DETECTION_INNER;
    bool autoDetectionZoom = DEFAULT_AUTO_DETECTION_ZOOM;
    UINT autoDetectionJitterTolerance = DEFAULT_AUTO_DETECTION_JITTER_TOLERANCE;
    UINT autoDetectionConfirmCount = DEFAULT_AUTO_DETECTION_CONFIRM_COUNT;
    bool hdrSupport = DEFAULT_HDR_SUPPORT;
    bool dithering = DEFAULT_DITHERING;
    float ditherStrength = DEFAULT_DITHER_STRENGTH;
    bool showInTaskbar = DEFAULT_SHOW_IN_TASKBAR;
    bool popupConfigOnFocus = true;
    float uiScale = DEFAULT_UI_SCALE;

    bool effectsEnabled = true;
    HotkeyArray hotkeys{};
};


bool ReadSettings(AppSettings& settings);
void SaveSettings(AppSettings& settings);

std::filesystem::path GetDataFile(std::wstring fileName);

void RefreshDisplays();
std::vector<AvailableMonitor> GetAvailableDisplays();
RECT GetDisplayRect(int display);
HMONITOR GetDisplayMonitor(int display);
