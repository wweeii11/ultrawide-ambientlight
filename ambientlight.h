#pragma once

#include "common.h"
#include "capture.h"
#include "dcomp.h"
#include "shaders/copy.h"
#include "shaders/blur.h"
#include "shaders/ambient_effect.h"
#include "shaders/blur_effect.h"
#include "shaders/contact_blur_effect.h"
#include "shaders/led_effect.h"
#include "shaders/fullscreenquad.h"
#include "shaders/vignette.h"
#include "shaders/detect.h"

class AmbientLight
{
public:
    AmbientLight();
    ~AmbientLight();

    HRESULT Initialize(HWND hwnd);

    void Render();

    LRESULT WndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);

    RECT GetPresentRect();
private:
    struct DesktopFormat
    {
        DXGI_FORMAT format;
        DXGI_COLOR_SPACE_TYPE colorSpace;
    };


    AppSettings m_settings;
    void UpdateSettings();
    void ValidateSettings();
    void UpdateGameDimensions();
    void UpdateBlackBars(const std::vector<BlackBar>& newBars);
    static bool AreBarsSimilar(const std::vector<BlackBar>& a, const std::vector<BlackBar>& b, UINT tolerancePx);

    void EnsureEffect();
    std::unique_ptr<IAmbientEffect> CreateEffect(EffectType type);

    DesktopFormat GetDesktopFormat();

    HWND m_hwnd;
    bool m_resetUiPosition;

    ComPtr<ID3D11Device> m_device;
    ComPtr<ID3D11DeviceContext> m_immediate;
    ComPtr<ID3D11DeviceContext> m_deferred;
    ComPtr<IDXGISwapChain1> m_swapchain;
    ComPtr<IDCompositionDevice> m_dcompDevice;
    ComPtr<IDCompositionTarget> m_dcompTarget;
    ComPtr<IDCompositionVisual> m_dcompVisual;

    DesktopCapture m_capture;
    std::unique_ptr<IAmbientEffect> m_activeEffect;
    EffectType m_currentEffectType;
    Copy m_copy;
    FullScreenQuad m_quad;
    Vignette m_vignette;
    Detection m_detection;
    ElapsedTimer m_detectionTimer;

    bool m_ready;
    bool m_effectRendered;
    bool m_presented;
    bool m_zoomRendered;

    UINT m_gameWidth;
    UINT m_gameHeight;
    
    UINT m_windowWidth;
    UINT m_windowHeight;
    
    UINT m_effectZoom;

    std::vector<BlackBar> m_blackBars;
    std::vector<BlackBar> m_pendingBlackBars;
    UINT m_pendingBarCount = 0;

    RECT m_dirtyRects[2];

    UINT m_frameRate;
    INT64 m_lastPresentTime;
    INT64 m_perfFreq;

    PerfTimer m_framePerfTimer = { "frame" };
    PerfTimer m_renderPerfTimer = { "render" };
    PerfTimer m_detectPerfTimer = { "detect" };
    PerfTimer m_sleepPerfTimer = { "sleep" };
    PerfTimer m_capturePerfTimer = { "capture" };

    TextureView m_gameTexture;
    TextureView m_temporalTextures[2];
    TextureView m_processedEffectTexture;
    TextureView m_effectCanvasTexture;

    bool m_temporalReady = false;
    INT64 m_lastTemporalTime = 0;
    UINT m_temporalIndex = 0;

    bool m_fadingOut = false;
    INT64 m_fadeOutStartTime = 0;
    INT64 m_barTransitionEndTime = 0;
    UINT m_forceFullPresentFrames = 0;

    HRESULT CreateOffscreen(DXGI_FORMAT format);
    HRESULT CreateGameTextures(DXGI_FORMAT format);

    bool ShouldRenderEffect();
    bool ShouldFadeOut();
    bool IsBarTransitionActive() const;
    void ApplyTemporalBlend(const TextureView& currentCanvas);
    bool RenderEffects();
    void RenderFadeOut();
    void RenderConfig();
    void RenderBackBuffer();
    void ClearEffects();

    void Present();
    void Detect();
    void Wait();
    void SetHighResTimer(bool enable);

    bool m_highResTimerActive = false;

    void ShowConfigWindow(bool show);
    bool m_showConfigWindow;
    bool m_clearConfigWindow;

    HotkeyManager m_hotkeyManager;

    std::string GetDebugString();
};
