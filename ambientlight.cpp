// ambientlight.cpp : Defines the entry point for the application.
//

#include "ambientlight.h"
#include "ui.h"

#include <algorithm>
#include <cmath>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dcomp.lib")
#pragma comment(lib, "Winmm.lib")

#define IS_BOX_EMPTY(box) ((box).left >= (box).right || (box).top >= (box).bottom)

namespace
{
    constexpr double TEMPORAL_SETTLE_MULTIPLIER = 6.0;
}

D3D11_BOX GetMirroredBox(D3D11_BOX box, UINT width, UINT height)
{
    D3D11_BOX mirrored = box;
    if (RECT_HEIGHT(box) == height)
    {
        // left/right
        mirrored.left = width - box.right;
        mirrored.right = width - box.left;
    }
    else if (RECT_WIDTH(box) == width)
    {
        // top/bottom
        mirrored.top = height - box.bottom;
        mirrored.bottom = height - box.top;
    }
    return mirrored;
}

AmbientLight::AmbientLight()
    : m_effectRendered(false),
    m_zoomRendered(false),
    m_presented(false),
    m_gameWidth(0),
    m_gameHeight(0),
    m_windowWidth(0),
    m_windowHeight(0),
    m_effectZoom(0),
    m_frameRate(60),
    m_hwnd(nullptr),
    m_lastPresentTime(0),
    m_perfFreq(0),
    m_showConfigWindow(false),
    m_clearConfigWindow(false),
    m_resetUiPosition(false),
    m_ready(false),
    m_currentEffectType(static_cast<EffectType>(-1))
{
    m_dirtyRects[0] = { 0, 0, 0, 0 };
    m_dirtyRects[1] = { 0, 0, 0, 0 };
}

AmbientLight::~AmbientLight()
{
    SetHighResTimer(false);
    ShutdownUI();
    m_hotkeyManager.UnregisterAll(m_hwnd);
}

LRESULT AmbientLight::WndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message)
    {
    case WM_TOGGLE_CONFIG_WINDOW:
    {
        bool toggle = (lParam != 0);
        bool show = toggle ? !m_showConfigWindow : (wParam != 0);
        ShowConfigWindow(show);
        if (show)
            SetForegroundWindow(hwnd);
        return 0;
    }
    case WM_WINDOW_ACTIVATED:
    {
        if (m_settings.popupConfigOnFocus && !m_showConfigWindow)
        {
            ShowConfigWindow(true);
            SetForegroundWindow(hwnd);
        }
        return 0;
    }
    case WM_HOTKEY:
    {
        HotkeyAction action;
        if (HotkeyManager::IdToAction(static_cast<int>(wParam), action))
        {
            switch (action)
            {
            case HotkeyAction::ToggleEffects:
                m_settings.effectsEnabled = !m_settings.effectsEnabled;
                break;
            case HotkeyAction::ShowUI:
            {
                bool show = !m_showConfigWindow;
                ShowConfigWindow(show);
                if (show)
                {
                    ShowWindow(hwnd, SW_SHOWNORMAL);
                    SetForegroundWindow(hwnd);
                }
                break;
            }
            case HotkeyAction::CycleEffect:
            {
                int next = (static_cast<int>(m_settings.effectType) + 1) % 3;
                m_settings.effectType = static_cast<EffectType>(next);
                EnsureEffect();
                if (m_activeEffect)
                    m_activeEffect->UpdateSettings(m_settings);
                m_forceFullPresentFrames = 2;
                SaveSettings(m_settings);
                break;
            }
            case HotkeyAction::ToggleAutoDetection:
            {
                m_settings.useAutoDetection = !m_settings.useAutoDetection;
                m_pendingBlackBars.clear();
                m_pendingBarCount = 0;
                ValidateSettings();
                m_forceFullPresentFrames = 2;
                SaveSettings(m_settings);
                break;
            }
            case HotkeyAction::CycleResolutionPreset:
            {
                const auto& presets = m_settings.resolutions.available;
                if (!presets.empty())
                {
                    size_t nextIdx = 0;
                    for (size_t i = 0; i < presets.size(); ++i)
                    {
                        if (presets[i].name == m_settings.resolutions.current)
                        {
                            nextIdx = (i + 1) % presets.size();
                            break;
                        }
                    }
                    m_settings.resolutions.current = presets[nextIdx].name;
                    m_settings.gameWidth = presets[nextIdx].width;
                    m_settings.gameHeight = presets[nextIdx].height;
                    m_settings.useAutoDetection = false;
                    ValidateSettings();
                    m_forceFullPresentFrames = 2;
                    SaveSettings(m_settings);
                }
                break;
            }
            case HotkeyAction::ToggleAutoDetectionZoom:
            {
                m_settings.autoDetectionZoom = !m_settings.autoDetectionZoom;
                if (m_settings.autoDetectionZoom)
                {
                    m_settings.useAutoDetection = true;
                    m_settings.autoDetectionInner = true;
                }
                m_forceFullPresentFrames = 2;
                SaveSettings(m_settings);
                break;
            }
            case HotkeyAction::CycleDisplay:
            {
                RefreshDisplays();
                auto displays = GetAvailableDisplays();
                if (displays.size() > 1)
                {
                    m_settings.display = (m_settings.display + 1) % static_cast<int>(displays.size());
                    SaveSettings(m_settings);
                    PostMessage(hwnd, WM_DISPLAYCHANGE, 0, 0);
                }
                break;
            }
            default:
                break;
            }
            return 1;
        }
        break;
    }
    case WM_HOTKEYS_CHANGED:
    {
        if (!m_hotkeyManager.IsSuspended())
            m_hotkeyManager.SyncHotkeys(hwnd, m_settings.hotkeys);
        return 0;
    }
    case WM_HOTKEY_RECORD_RESULT:
    {
        UINT vk = static_cast<UINT>(lParam);
        if (vk != 0)
        {
            size_t actionIdx = static_cast<size_t>(LOWORD(wParam));
            UINT modifiers = static_cast<UINT>(HIWORD(wParam));
            if (actionIdx < static_cast<size_t>(HotkeyAction::Count))
            {
                m_settings.hotkeys[actionIdx] = { modifiers, vk };
                SaveSettings(m_settings);
            }
        }
        m_hotkeyManager.Resume(hwnd, m_settings.hotkeys);
        return 0;
    }
    case WM_DESTROY:
    {
        SetHighResTimer(false);
        ShutdownUI();
        m_hotkeyManager.UnregisterAll(hwnd);
        return 0;
    }
    }

    return UiWndProc(hwnd, message, wParam, lParam, m_showConfigWindow);
}

RECT AmbientLight::GetPresentRect()
{
    RefreshDisplays();
    ReadSettings(m_settings);
    return GetDisplayRect(m_settings.display);
}

void AmbientLight::UpdateSettings()
{
    m_pendingBlackBars.clear();
    m_pendingBarCount = 0;

    ValidateSettings();

    if (m_hwnd)
    {
        EnsureEffect();
        if (m_activeEffect)
        {
            m_activeEffect->UpdateSettings(m_settings);
        }

        float windowAspect = (float)m_windowWidth / (float)m_windowHeight;
        m_vignette.Initialize(m_device,
            m_deferred,
            m_settings.vignetteIntensity,
            m_settings.vignetteRadius,
            m_settings.vignetteSmoothness,
            windowAspect);

        auto df = GetDesktopFormat();
        CreateOffscreen(df.format);

        DXGI_COLOR_SPACE_TYPE colorSpace = df.colorSpace;
        m_detection.Initialize(m_device,
            m_immediate,
            m_windowWidth,
            m_windowHeight,
            m_settings.autoDetectionBrightnessThreshold,
            m_settings.autoDetectionBlackRatio,
            m_settings.autoDetectionSymmetricBars,
            m_settings.autoDetectionReservedArea ? m_settings.autoDetectionReservedWidth : 0,
            m_settings.autoDetectionReservedArea ? m_settings.autoDetectionReservedHeight : 0,
            colorSpace);

        InitUI(m_hwnd, m_device.Get(), m_deferred.Get(), m_settings);
        if (!m_hotkeyManager.IsSuspended())
            m_hotkeyManager.SyncHotkeys(m_hwnd, m_settings.hotkeys);
        m_forceFullPresentFrames = 2;
    }
}

void AmbientLight::EnsureEffect()
{
    if (!m_activeEffect || m_currentEffectType != m_settings.effectType)
    {
        m_currentEffectType = m_settings.effectType;
        m_activeEffect = CreateEffect(m_currentEffectType);
        if (m_activeEffect && m_device)
        {
            auto df = GetDesktopFormat();
            m_activeEffect->Initialize(m_device, m_deferred, m_gameWidth, m_gameHeight, m_windowWidth, m_windowHeight,
                                       DXGI_FORMAT_R16G16B16A16_FLOAT, df.colorSpace);
        }
    }
}

std::unique_ptr<IAmbientEffect> AmbientLight::CreateEffect(EffectType type)
{
    switch (type)
    {
    case EffectType::ContactBlur:
        return std::make_unique<ContactBlurEffect>();
    case EffectType::VirtualLed:
        return std::make_unique<VirtualLedEffect>();
    case EffectType::Blur:
    default:
        return std::make_unique<BlurEffect>();
    }
}

void AmbientLight::ValidateSettings()
{
    m_settings.transitionTimeMs = std::clamp(m_settings.transitionTimeMs, 0, 5000);

    if (m_settings.loaded && m_settings.useAutoDetection)
    {
        m_blackBars = m_detection.GetDetectedBars();
    }
    else
    {
        // Validate game width and height
        UINT width = m_settings.gameWidth;
        UINT height = m_settings.gameHeight;

        if (!m_settings.loaded)
        {
            // initial value
            width = m_windowWidth;
            height = m_windowHeight;
        }
        else if (width == 0 || height == 0)
        {
            // if missing config, setting default game size to 16:9
            width = 16;
            height = 9;
        }

        m_blackBars = m_detection.GetFixedBars(m_windowWidth, m_windowHeight, width, height);
    }


    UpdateGameDimensions();

    // Validate blur settings
    m_settings.blurPasses = std::clamp(m_settings.blurPasses, 0u, 128u);
    m_settings.mipmapLevels = std::clamp(m_settings.mipmapLevels, 0u, 12u);
    m_settings.blurSamples = std::clamp(m_settings.blurSamples / 2 * 2 + 1, 1u, 63u);

    // Validate vignette settings
    m_settings.vignetteIntensity = std::clamp(m_settings.vignetteIntensity, 0.0f, 1.0f);
    m_settings.vignetteRadius = std::clamp(m_settings.vignetteRadius, 0.0f, 1.0f);
    m_settings.vignetteSmoothness = std::clamp(m_settings.vignetteSmoothness, 0.0f, 1.0f);

    // Validate frame rate
    m_settings.frameRate = std::clamp(m_settings.frameRate, 10u, 1000u);
    m_frameRate = m_settings.frameRate;

    // Validate zoom
    m_settings.zoom = std::clamp(m_settings.zoom, 0u, 16u);
    m_effectZoom = m_settings.zoom * 4;

    // Validate auto-detection hysteresis
    m_settings.autoDetectionJitterTolerance = std::clamp(m_settings.autoDetectionJitterTolerance, 0u, 64u);
    m_settings.autoDetectionConfirmCount = std::clamp(m_settings.autoDetectionConfirmCount, 1u, 20u);
}

void AmbientLight::UpdateGameDimensions()
{
    m_gameWidth = m_windowWidth;
    m_gameHeight = m_windowHeight;
    if (m_blackBars.size() >= 2)
    {
        if (m_windowWidth > m_blackBars[0].width)
            m_gameWidth = m_windowWidth - m_blackBars[0].width - m_blackBars[1].width;

        if (m_windowHeight > m_blackBars[0].height)
            m_gameHeight = m_windowHeight - m_blackBars[0].height - m_blackBars[1].height;
    }
}

bool AmbientLight::AreBarsSimilar(const std::vector<BlackBar>& a, const std::vector<BlackBar>& b, UINT tolerancePx)
{
    if (a.size() != b.size())
        return false;

    for (size_t i = 0; i < a.size(); ++i)
    {
        if (a[i].position != b[i].position ||
            a[i].parentWidth != b[i].parentWidth ||
            a[i].parentHeight != b[i].parentHeight)
            return false;

        if ((a[i].width == 0) != (b[i].width == 0) ||
            (a[i].height == 0) != (b[i].height == 0))
            return false;

        UINT dw = (a[i].width > b[i].width) ? (a[i].width - b[i].width) : (b[i].width - a[i].width);
        UINT dh = (a[i].height > b[i].height) ? (a[i].height - b[i].height) : (b[i].height - a[i].height);
        if (dw > tolerancePx || dh > tolerancePx)
            return false;
    }

    return true;
}

void AmbientLight::UpdateBlackBars(const std::vector<BlackBar>& newBars)
{
    const UINT prevGameWidth = m_gameWidth;
    const UINT prevGameHeight = m_gameHeight;

    m_blackBars = newBars;
    UpdateGameDimensions();

    m_forceFullPresentFrames = 2;
    if (m_settings.transitionTimeMs > 0 && m_perfFreq > 0)
    {
        INT64 now = 0;
        QueryPerformanceCounter((LARGE_INTEGER*)&now);
        const double settleMs = m_settings.transitionTimeMs * TEMPORAL_SETTLE_MULTIPLIER;
        m_barTransitionEndTime = now + (INT64)(settleMs * (double)m_perfFreq / 1000.0);
    }
    else
    {
        m_barTransitionEndTime = 0;
    }

    if (m_hwnd && ShouldRenderEffect())
    {
        if (m_gameWidth != prevGameWidth || m_gameHeight != prevGameHeight || !m_gameTexture.GetTexture())
        {
            auto df = GetDesktopFormat();
            CreateGameTextures(df.format);
        }
    }
}

AmbientLight::DesktopFormat AmbientLight::GetDesktopFormat()
{
    AmbientLight::DesktopFormat f = {
        DXGI_FORMAT_B8G8R8A8_UNORM,
        DXGI_COLOR_SPACE_RGB_FULL_G22_NONE_P709
    };
    if (m_settings.hdrSupport)
    {
        f.format = m_capture.GetDesktopDesc().ModeDesc.Format;
        f.colorSpace = m_capture.GetOutputDesc1().ColorSpace;
    }

    return f;
}

HRESULT AmbientLight::Initialize(HWND hwnd)
{
    m_ready = false;

    m_hwnd = hwnd;

    if (!m_settings.loaded)
    {
        ReadSettings(m_settings);
    }

    m_resetUiPosition = true;

    QueryPerformanceFrequency((LARGE_INTEGER*)&m_perfFreq);

    // create device
    D3D_FEATURE_LEVEL featureLevels[] = { D3D_FEATURE_LEVEL_11_0 };
    D3D_FEATURE_LEVEL featureLevel;
    UINT creationFlags = 0;
#if defined(_DEBUG)
    // If the project is in a debug build, enable the debug layer.
    creationFlags |= D3D11_CREATE_DEVICE_DEBUG;
#endif
    HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, creationFlags, featureLevels, 1, D3D11_SDK_VERSION, &m_device, &featureLevel, &m_immediate);
    RETURN_IF_FAILED(hr);

    m_device->CreateDeferredContext(0, &m_deferred);

    ComPtr<IDXGIDevice> dxgiDevice;
    hr = m_device.As(&dxgiDevice);
    RETURN_IF_FAILED(hr);

    ComPtr<IDXGIFactory2> dxgiFactory2;
    hr = CreateDXGIFactory2(0, __uuidof(IDXGIFactory2), &dxgiFactory2);

    RECT windowRect = { 0 };
    GetWindowRect(hwnd, &windowRect);
    m_windowWidth = RECT_WIDTH(windowRect);
    m_windowHeight = RECT_HEIGHT(windowRect);

    HMONITOR monitor = GetDisplayMonitor(m_settings.display);
    hr = m_capture.Initialize(m_device, monitor, m_settings.hdrSupport);

    // create swap chain
    auto df = GetDesktopFormat();

    DXGI_SWAP_CHAIN_DESC1 scd = {};
    scd.Width = m_windowWidth;
    scd.Height = m_windowHeight;
    scd.Format = df.format;
    scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scd.BufferCount = 2;
    scd.SampleDesc.Count = 1;
    scd.SampleDesc.Quality = 0;
    scd.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
    scd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
    scd.Scaling = DXGI_SCALING_STRETCH;

    hr = dxgiFactory2->CreateSwapChainForComposition(m_device.Get(), &scd, nullptr, &m_swapchain);
    RETURN_IF_FAILED(hr);

    hr = DCompositionCreateDevice(dxgiDevice.Get(), __uuidof(IDCompositionDevice), &m_dcompDevice);
    RETURN_IF_FAILED(hr);

    hr = m_dcompDevice->CreateTargetForHwnd(m_hwnd, TRUE, &m_dcompTarget);
    RETURN_IF_FAILED(hr);

    hr = m_dcompDevice->CreateVisual(&m_dcompVisual);
    RETURN_IF_FAILED(hr);

    hr = m_dcompVisual->SetContent(m_swapchain.Get());
    RETURN_IF_FAILED(hr);

    hr = m_dcompTarget->SetRoot(m_dcompVisual.Get());
    RETURN_IF_FAILED(hr);

    hr = m_dcompDevice->Commit();
    RETURN_IF_FAILED(hr);

    m_ready = true;

    m_copy.Initialize(m_device, m_deferred.Get());
    m_quad.Initialize(m_device, m_deferred.Get());

    m_activeEffect.reset();
    m_gameTexture.Clear();
    m_temporalTextures[0].Clear();
    m_temporalTextures[1].Clear();
    m_processedEffectTexture.Clear();
    m_effectCanvasTexture.Clear();

    UpdateSettings();

    return 0;
}

HRESULT AmbientLight::CreateGameTextures(DXGI_FORMAT format)
{
    HRESULT hr = S_OK;
    // Create with full mip chain (0) and enable mip generation support
    m_gameTexture.RecreateTexture(m_device.Get(), format, m_gameWidth, m_gameHeight, 0, true);

    // Keep intermediate effect/canvas pipeline in 16-bit float to prevent quantization banding before final output
    m_processedEffectTexture.RecreateTexture(m_device.Get(), DXGI_FORMAT_R16G16B16A16_FLOAT,
        m_gameWidth,
        m_gameHeight);

    if (m_activeEffect)
    {
        auto df = GetDesktopFormat();
        m_activeEffect->Initialize(m_device, m_deferred, m_gameWidth, m_gameHeight, m_windowWidth, m_windowHeight,
                                   DXGI_FORMAT_R16G16B16A16_FLOAT, df.colorSpace);
    }

    return hr;
}

HRESULT AmbientLight::CreateOffscreen(DXGI_FORMAT format)
{
    HRESULT hr = CreateGameTextures(format);

    m_effectCanvasTexture.RecreateTexture(m_device.Get(), DXGI_FORMAT_R16G16B16A16_FLOAT,
        m_windowWidth,
        m_windowHeight);

    // Keep window-sized temporal textures across bar/settings changes so transitions stay smooth
    ID3D11Texture2D* prevTemporal0 = m_temporalTextures[0].GetTexture();
    ID3D11Texture2D* prevTemporal1 = m_temporalTextures[1].GetTexture();
    m_temporalTextures[0].RecreateTexture(m_device.Get(), DXGI_FORMAT_R16G16B16A16_FLOAT,
        m_windowWidth,
        m_windowHeight);
    m_temporalTextures[1].RecreateTexture(m_device.Get(), DXGI_FORMAT_R16G16B16A16_FLOAT,
        m_windowWidth,
        m_windowHeight);

    if (m_temporalTextures[0].GetTexture() != prevTemporal0 ||
        m_temporalTextures[1].GetTexture() != prevTemporal1)
    {
        m_temporalReady = false;
        m_lastTemporalTime = 0;
        m_temporalIndex = 0;
    }

    return hr;
}

void AmbientLight::Render()
{
    if (nullptr == m_device || !m_ready)
        return;

    ScopedPerfTimer frameTimer(m_framePerfTimer);

    {
        m_capture.ReleaseFrame();
        if (ShouldRenderEffect())
        {
            ScopedPerfTimer captureTimer(m_capturePerfTimer);
            m_capture.Capture();
        }
    }

    {
        ScopedPerfTimer renderTimer(m_renderPerfTimer);
        if (ShouldRenderEffect())
        {
            m_fadingOut = false;
            RenderEffects();
        }
        else if (ShouldFadeOut())
        {
            RenderFadeOut();
        }
        else
        {
            ClearEffects();
        }

        RenderConfig();
        RenderBackBuffer();
    }

    Present();

    {
        ScopedPerfTimer detectTimer(m_detectPerfTimer);
        Detect();
    }

    Wait();

    bool changed = ReadSettings(m_settings);
    if (changed)
        UpdateSettings();
}

bool AmbientLight::ShouldRenderEffect()
{
    if (!m_settings.effectsEnabled)
        return false;
    return m_gameWidth < m_windowWidth || m_gameHeight < m_windowHeight;
}

bool AmbientLight::ShouldFadeOut()
{
    return m_settings.transitionTimeMs > 0 && m_temporalReady && (m_effectRendered || m_fadingOut);
}

bool AmbientLight::IsBarTransitionActive() const
{
    if (m_barTransitionEndTime == 0)
        return false;

    INT64 now = 0;
    QueryPerformanceCounter((LARGE_INTEGER*)&now);
    return now < m_barTransitionEndTime;
}

void AmbientLight::ApplyTemporalBlend(const TextureView& currentCanvas)
{
    if (m_settings.transitionTimeMs > 0)
    {
        // Use window-sized 16-bit float textures for temporal accumulation so bar changes cross-fade smoothly
        m_temporalTextures[0].RecreateTexture(m_device.Get(), DXGI_FORMAT_R16G16B16A16_FLOAT, m_windowWidth, m_windowHeight);
        m_temporalTextures[1].RecreateTexture(m_device.Get(), DXGI_FORMAT_R16G16B16A16_FLOAT, m_windowWidth, m_windowHeight);

        INT64 now = 0;
        QueryPerformanceCounter((LARGE_INTEGER*)&now);

        double elapsedMs = 0.0;
        if (!m_temporalReady)
        {
            // Fade in smoothly from transparent instead of snapping on
            float clearColor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
            if (ID3D11RenderTargetView* rtv = m_temporalTextures[0].GetRTV())
            {
                m_deferred->ClearRenderTargetView(rtv, clearColor);
            }
            m_temporalIndex = 0;
            m_temporalReady = true;
            elapsedMs = 1000.0 / (double)m_frameRate;
        }
        else if (m_lastTemporalTime != 0)
        {
            elapsedMs = std::clamp((double)(now - m_lastTemporalTime) * 1000.0 / m_perfFreq, 0.0, 1000.0);
        }

        const float blend = (float)(1.0 - std::exp(-elapsedMs / m_settings.transitionTimeMs));
        const UINT nextIndex = 1 - m_temporalIndex;

        m_copy.Render(m_deferred.Get(), m_temporalTextures[nextIndex], currentCanvas,
            Copy::FlipNone, blend, m_temporalTextures[m_temporalIndex]);

        m_temporalIndex = nextIndex;
        m_lastTemporalTime = now;

        m_deferred->CopyResource(m_effectCanvasTexture.GetTexture(), m_temporalTextures[m_temporalIndex].GetTexture());
    }
    else
    {
        m_temporalReady = false;
        m_lastTemporalTime = 0;
        m_temporalIndex = 0;
        if (currentCanvas.GetTexture() != m_effectCanvasTexture.GetTexture())
        {
            m_deferred->CopyResource(m_effectCanvasTexture.GetTexture(), currentCanvas.GetTexture());
        }
    }
}

bool AmbientLight::RenderEffects()
{
    ComPtr<ID3D11Texture2D> desktopTexture = m_capture.GetDesktopTexture();
    if (!desktopTexture)
        return false;

    ComPtr<IDXGISurface> surface;
    desktopTexture.As(&surface);
    DXGI_SURFACE_DESC desc = {};
    surface->GetDesc(&desc);

    if (m_blackBars.size() < 2)
        return false;

    D3D11_BOX game_box = {};
    game_box.front = 0;
    game_box.back = 1;
    if (m_gameHeight == m_windowHeight)
    {
        // black bars on left/right
        game_box.left = m_blackBars[0].width;
        game_box.right = m_windowWidth - m_blackBars[1].width;
        game_box.top = 0;
        game_box.bottom = m_windowHeight;
    }
    else if (m_gameWidth == m_windowWidth)
    {
        // black bars on top/bottom
        game_box.left = 0;
        game_box.right = m_windowWidth;
        game_box.top = m_blackBars[0].height;
        game_box.bottom = m_windowHeight - m_blackBars[1].height;
    }
    else
    {
        return false;
    }

    if (IS_BOX_EMPTY(game_box))
        return false;

    auto df = GetDesktopFormat();

    DXGI_FORMAT dupFormat = df.format;
    D3D11_TEXTURE2D_DESC gameDesc = {};
    m_gameTexture.GetTexture()->GetDesc(&gameDesc);
    //assert(gameDesc.Format == desc.Format);

    m_deferred->CopySubresourceRegion(m_gameTexture.GetTexture(), 0, 0, 0, 0, desktopTexture.Get(), 0, &game_box);

    AmbientRenderContext renderCtx = {
        m_deferred.Get(),
        m_gameTexture,
        m_blackBars,
        m_gameWidth,
        m_gameHeight,
        m_windowWidth,
        m_windowHeight
    };

    TextureView rawEffectOutput;
    if (m_activeEffect)
    {
        m_activeEffect->Render(renderCtx, rawEffectOutput);
    }

    if (!rawEffectOutput.GetTexture())
        return false;

    if (m_activeEffect && m_activeEffect->RequiresBarProjection())
    {
        D3D11_TEXTURE2D_DESC srcDesc = {};
        rawEffectOutput.GetTexture()->GetDesc(&srcDesc);
        UINT effWidth = srcDesc.Width;
        UINT effHeight = srcDesc.Height;

        if (effWidth > m_effectZoom * 2 && effHeight > m_effectZoom * 2)
        {
            m_copy.Render(m_deferred.Get(), m_processedEffectTexture, 0, 0, m_gameWidth, m_gameHeight,
                rawEffectOutput, m_effectZoom, m_effectZoom, effWidth - m_effectZoom * 2, effHeight - m_effectZoom * 2);
        }
        else
        {
            m_copy.Render(m_deferred.Get(), m_processedEffectTexture, rawEffectOutput);
        }

        ID3D11RenderTargetView* rtv = m_effectCanvasTexture.GetRTV();
        float color[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
        m_deferred->ClearRenderTargetView(rtv, color);

        for (int i = 0; i < 2; i++)
        {
            BlackBar srcBar = m_blackBars[i];
            srcBar.parentWidth = m_gameWidth;
            srcBar.parentHeight = m_gameHeight;

            switch (srcBar.position)
            {
            case BlackBarPosition::Top:
            case BlackBarPosition::Bottom:
                srcBar.height = (UINT)((float)srcBar.height / m_settings.stretchFactor);
                break;
            case BlackBarPosition::Left:
            case BlackBarPosition::Right:
                srcBar.width = (UINT)((float)srcBar.width / m_settings.stretchFactor);
                break;
            }

            D3D11_BOX src = srcBar.toBox();
            D3D11_BOX dst = m_blackBars[i].toBox();
            if (IS_BOX_EMPTY(src) || IS_BOX_EMPTY(dst))
                continue;

            Copy::Flip flip = Copy::FlipNone;
            if (m_settings.mirrored)
            {
                flip = (m_gameWidth == m_windowWidth) ? Copy::FlipVertical : Copy::FlipHorizontal;
            }

            m_copy.Render(m_deferred.Get(), m_effectCanvasTexture, dst.left, dst.top, RECT_WIDTH(dst), RECT_HEIGHT(dst),
                m_processedEffectTexture, src.left, src.top, RECT_WIDTH(src), RECT_HEIGHT(src), flip);
        }

        ApplyTemporalBlend(m_effectCanvasTexture);
    }
    else
    {
        // Direct-to-canvas: rawEffectOutput is already window-sized R16G16B16A16_FLOAT
        ApplyTemporalBlend(rawEffectOutput);
    }

    m_effectRendered = true;

    return true;
}

void AmbientLight::RenderFadeOut()
{
    INT64 now = 0;
    QueryPerformanceCounter((LARGE_INTEGER*)&now);

    if (!m_fadingOut)
    {
        m_fadingOut = true;
        m_fadeOutStartTime = now;
    }

    const double fadeElapsedMs = (double)(now - m_fadeOutStartTime) * 1000.0 / m_perfFreq;
    if (fadeElapsedMs >= m_settings.transitionTimeMs * TEMPORAL_SETTLE_MULTIPLIER)
    {
        m_fadingOut = false;
        ClearEffects();
        return;
    }

    ID3D11RenderTargetView* rtv = m_effectCanvasTexture.GetRTV();
    float color[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    m_deferred->ClearRenderTargetView(rtv, color);

    ApplyTemporalBlend(m_effectCanvasTexture);

    m_effectRendered = true;
    m_zoomRendered = false;
}

void AmbientLight::ClearEffects()
{
    if (m_effectRendered)
    {
        ID3D11RenderTargetView* rtv = m_effectCanvasTexture.GetRTV();
        float color[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
        m_deferred->ClearRenderTargetView(rtv, color);

        // force full present on both swapchain buffers to clear vacated bar regions
        m_presented = false;
        m_forceFullPresentFrames = 2;
    }
    m_effectRendered = false;
    m_zoomRendered = false;
    m_fadingOut = false;
    m_fadeOutStartTime = 0;
    m_barTransitionEndTime = 0;
    m_temporalReady = false;
    m_lastTemporalTime = 0;
    m_temporalIndex = 0;
}

void AmbientLight::RenderConfig()
{
    if (!m_showConfigWindow)
        return;

    bool open = RenderUI(m_hwnd, m_settings, m_hotkeyManager, m_gameWidth, m_gameHeight, m_resetUiPosition, GetDebugString());
    ShowConfigWindow(open);

    m_resetUiPosition = false;
}

void AmbientLight::RenderBackBuffer()
{
    ComPtr<ID3D11Texture2D> backBuffer;
    m_swapchain->GetBuffer(0, __uuidof(ID3D11Texture2D), &backBuffer);

    TextureView backview;
    backview.CreateViews(m_device.Get(), backBuffer.Get(), true, false, false);

    ID3D11RenderTargetView* rtv_back = backview.GetRTV();
    float color[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    m_deferred->ClearRenderTargetView(rtv_back, color);

    if (m_effectRendered)
    {
        if (m_settings.vignetteEnabled)
            m_vignette.Render(m_deferred.Get(), m_effectCanvasTexture);

        if (m_settings.useAutoDetection && m_settings.autoDetectionLightMask)
            m_detection.RenderLumaMask(m_deferred.Get(), m_effectCanvasTexture);

        if (m_settings.autoDetectionInner)
        {
            if (m_blackBars.size() == 4)
            {
                if (m_settings.autoDetectionZoom)
                {
                    RECT innerRect = { 0 };
                    // find the inner box
                    if (m_blackBars[0].position == BlackBarPosition::Left)
                    {
                        innerRect.left = 0;
                        innerRect.right = m_gameWidth;
                        innerRect.top = m_blackBars[2].height;
                        innerRect.bottom = m_gameHeight - m_blackBars[3].height;
                    }
                    else
                    {
                        innerRect.left = m_blackBars[2].width;
                        innerRect.right = m_gameWidth - m_blackBars[3].width;
                        innerRect.top = 0;
                        innerRect.bottom = m_gameHeight;
                    }

                    if (RECT_WIDTH(innerRect) >= LONG(m_windowWidth / 2) && RECT_HEIGHT(innerRect) > LONG(m_windowHeight / 2))
                    {
                        // zoom rect
                        float innerAspect = (float)RECT_WIDTH(innerRect) / (float)RECT_HEIGHT(innerRect);

                        UINT zoomHeight = m_windowHeight;
                        UINT zoomWidth = (UINT)(zoomHeight * innerAspect);

                        if (zoomWidth > m_windowWidth)
                        {
                            zoomWidth = m_windowWidth;
                            zoomHeight = (UINT)(zoomWidth / innerAspect);
                        }

                        RECT zoomedRect = { 
                            LONG(m_windowWidth - zoomWidth) / 2,
                            LONG(m_windowHeight - zoomHeight) / 2,
                            LONG(m_windowWidth - zoomWidth) / 2 + (LONG)zoomWidth,
                            LONG(m_windowHeight - zoomHeight) / 2 + (LONG)zoomHeight
                        };

                        // now copy the zoomed inner box to the effect texture
                        m_copy.Render(m_deferred.Get(), m_effectCanvasTexture, zoomedRect.left, zoomedRect.top, RECT_WIDTH(zoomedRect), RECT_HEIGHT(zoomedRect),
                            m_gameTexture, innerRect.left, innerRect.top, RECT_WIDTH(innerRect), RECT_HEIGHT(innerRect));

                        m_zoomRendered = true;
                    }
                }
                else
                {
                    // clear the inner box in the effect texture
                    ComPtr<ID3D11DeviceContext1> deferred1 = nullptr;
                    m_deferred.As(&deferred1);
                    if (deferred1)
                    {
                        float color[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
                        D3D11_RECT rects[2] = { m_blackBars[2].toRect(), m_blackBars[3].toRect() };
                        deferred1->ClearView(m_effectCanvasTexture.GetRTV(), color, &rects[0], 2);
                    }
                }
            }
        }
    }

    float ditherScale = 0.0f;
    if (m_settings.dithering)
    {
        float strength = std::clamp(m_settings.ditherStrength, 0.0f, 16.0f);
        DXGI_FORMAT backFormat = GetDesktopFormat().format;
        if (backFormat == DXGI_FORMAT_B8G8R8A8_UNORM)
            ditherScale = strength / 255.0f;
        else if (backFormat == DXGI_FORMAT_R10G10B10A2_UNORM)
            ditherScale = strength / 1023.0f;
    }

    m_quad.Present(m_deferred.Get(), m_effectCanvasTexture.GetSRV(), rtv_back, m_windowWidth, m_windowHeight, ditherScale);

    m_deferred->OMSetRenderTargets(1, &rtv_back, nullptr);
    if (m_showConfigWindow)
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

    ComPtr<ID3D11CommandList> cmdlist = nullptr;
    HRESULT hr;
    hr = m_deferred->FinishCommandList(FALSE, &cmdlist);

    if (cmdlist)
    {
        m_immediate->ExecuteCommandList(cmdlist.Get(), TRUE);
    }
}

void AmbientLight::Present()
{
    if (m_showConfigWindow || m_clearConfigWindow)
    {
        m_clearConfigWindow = false;
        m_swapchain->Present(1, 0);
        m_presented = true;
    }
    else if (m_zoomRendered)
    {
        // if zoom is enabled with inner bars, always present the whole backbuffer to avoid artifacts on the zoomed inner box
        m_swapchain->Present(1, 0);
        m_presented = true;
    }
    else if (m_fadingOut || IsBarTransitionActive() || m_forceFullPresentFrames > 0)
    {
        // Present full backbuffer while bars are fading/resizing so vacated regions are properly updated
        if (m_forceFullPresentFrames > 0)
            m_forceFullPresentFrames--;
        m_swapchain->Present(1, 0);
        m_presented = true;
    }
    else
    {
        if (!m_presented)
        {
            memset(m_dirtyRects, 0, sizeof(m_dirtyRects));
            int numRects = 0;
            for (auto& bar : m_blackBars)
            {
                D3D11_BOX box = bar.toBox();
                if (IS_BOX_EMPTY(box))
                    continue;
                m_dirtyRects[numRects].left = box.left;
                m_dirtyRects[numRects].top = box.top;
                m_dirtyRects[numRects].right = box.right;
                m_dirtyRects[numRects].bottom = box.bottom;
                numRects++;
                if (numRects == 2)
                    break;
            }

            DXGI_PRESENT_PARAMETERS param = {};
            param.DirtyRectsCount = numRects;
            param.pDirtyRects = m_dirtyRects;
            param.pScrollOffset = nullptr;
            param.pScrollRect = nullptr;

            HRESULT hr = m_swapchain->Present1(1, 0, &param);
            if (FAILED(hr))
            {
                // in case of error, try normal present
                hr = m_swapchain->Present(1, 0);
            }
            m_presented = true;
        }
        else
        {
            m_presented = false;
        }
    }
}

void AmbientLight::Detect()
{
    if (m_settings.effectsEnabled && m_settings.useAutoDetection)
    {
        if (m_detectionTimer.HasElapsed(m_settings.autoDetectionTime))
        {
            m_capture.Capture();
            ComPtr<ID3D11Texture2D> desktopTexture = m_capture.GetDesktopTexture();
            if (!desktopTexture)
                return;

            TextureView desktopTextureView;
            desktopTextureView.CreateViews(m_device.Get(), desktopTexture.Get(), false, true, false);
            m_detection.Detect(m_immediate.Get(), desktopTextureView);

            std::vector<BlackBar> detected = m_detection.GetDetectedBars();

            if (m_blackBars.empty())
            {
                // Initial detection: commit immediately without confirmation delay
                UpdateBlackBars(detected);
                m_pendingBlackBars.clear();
                m_pendingBarCount = 0;
            }
            else if (AreBarsSimilar(detected, m_blackBars, m_settings.autoDetectionJitterTolerance))
            {
                // Within jitter deadzone of current bars: cancel any pending change
                m_pendingBlackBars.clear();
                m_pendingBarCount = 0;
            }
            else
            {
                // Require consecutive matching detections before committing a bar layout change
                if (AreBarsSimilar(detected, m_pendingBlackBars, m_settings.autoDetectionJitterTolerance))
                {
                    m_pendingBarCount++;
                    m_pendingBlackBars = detected;
                }
                else
                {
                    m_pendingBlackBars = detected;
                    m_pendingBarCount = 1;
                }

                if (m_pendingBarCount >= m_settings.autoDetectionConfirmCount)
                {
                    UpdateBlackBars(m_pendingBlackBars);
                    m_pendingBlackBars.clear();
                    m_pendingBarCount = 0;
                }
            }
        }
    }
}

void AmbientLight::SetHighResTimer(bool enable)
{
    if (enable == m_highResTimerActive)
        return;

    if (enable)
        timeBeginPeriod(1);
    else
        timeEndPeriod(1);

    m_highResTimerActive = enable;
}

void AmbientLight::Wait()
{
    // if we presented a frame, use frame rate setting
    if (m_presented || m_effectRendered)
    {
        SetHighResTimer(true);
        INT64 now = 0;
        double elapsedMs = 0.0;
        double frameTime = 1000.0 / m_frameRate;

        QueryPerformanceCounter((LARGE_INTEGER*)&now);
        if (m_lastPresentTime != 0)
        {
            ScopedPerfTimer sleepTimer(m_sleepPerfTimer);
            elapsedMs = (double)((now - m_lastPresentTime) * 1000) / m_perfFreq;

            while (elapsedMs < frameTime)
            {
                double remaining = frameTime - elapsedMs;
                if (remaining > 1.5)
                {
                    Sleep(1);
                }
                else
                {
                    Sleep(0);
                }

                QueryPerformanceCounter((LARGE_INTEGER*)&now);
                elapsedMs = (double)((now - m_lastPresentTime) * 1000) / m_perfFreq;
            }
        }

        QueryPerformanceCounter((LARGE_INTEGER*)&now);
        m_lastPresentTime = now;
    }
    else if (m_settings.effectsEnabled && m_settings.useAutoDetection)
    {
        SetHighResTimer(false);
        // if we didn't render, wait up to 1 second until next detection, waking immediately on window messages
		ULONGLONG timeSinceLastDetect = m_detectionTimer.Elapsed();
		if (timeSinceLastDetect < (ULONGLONG)m_settings.autoDetectionTime)
		{
			ULONGLONG remaining = (ULONGLONG)m_settings.autoDetectionTime - timeSinceLastDetect;
			MsgWaitForMultipleObjects(0, nullptr, FALSE, min(1000, (DWORD)remaining), QS_ALLINPUT);
		}
    }
    else
    {
        SetHighResTimer(false);
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 100, QS_ALLINPUT);
    }
}

void AmbientLight::ShowConfigWindow(bool show)
{
    if (show != m_showConfigWindow)
    {
        m_clearConfigWindow = true;
        m_showConfigWindow = show;
        ResetUIInput(show);
        if (!show && GetCapture() == m_hwnd)
            ReleaseCapture();
        DWORD dwExStyle = GetWindowLong(m_hwnd, GWL_EXSTYLE);

        dwExStyle = show ? dwExStyle & ~WS_EX_TRANSPARENT : dwExStyle | WS_EX_TRANSPARENT;
        SetWindowLong(m_hwnd, GWL_EXSTYLE, dwExStyle);
    }
}

std::string AmbientLight::GetDebugString()
{
    static std::string debugStr;
    static ULONGLONG lastLogTime = 0;
    ULONGLONG currentTime = GetTickCount64();
    if (1000 < (currentTime - lastLogTime))
    {
        lastLogTime = currentTime;

        UINT ref = m_device->AddRef();
        ref = m_device->Release();

        auto format = GetDesktopFormat();
        std::string formatStr = (format.format == DXGI_FORMAT_B8G8R8A8_UNORM) ? "BGRA8" :
            (format.format == DXGI_FORMAT_R10G10B10A2_UNORM) ? "RGBA10" :
            (format.format == DXGI_FORMAT_R16G16B16A16_FLOAT) ? "RGBAF16" : "Unknown";
        std::string colorSpaceStr = DXGIColorSpaceToString(format.colorSpace);

        char logBuffer[512] = { 0 };
        sprintf_s(logBuffer, 
            "- Format: %s\n"
            "- ColorSpace: %s\n"
            "- Performance (ms):\n"
            "%s\n%s\n%s\n%s\n%s\n"
            "- DX ref %u\n",
            formatStr.c_str(), colorSpaceStr.c_str(),
            m_framePerfTimer.ToString().c_str(),
            m_capturePerfTimer.ToString().c_str(),
            m_renderPerfTimer.ToString().c_str(),
            m_detectPerfTimer.ToString().c_str(),
            m_sleepPerfTimer.ToString().c_str(),
            ref
        );

        debugStr = logBuffer;

#ifdef _DEBUG
        OutputDebugStringA(logBuffer);
#endif
    }
    return debugStr;
}
