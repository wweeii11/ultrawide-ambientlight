#pragma once

#include "direct_bar_effect.h"
#include "DirectXMath.h"

using namespace DirectX;

class VirtualLedEffect : public DirectBarEffectBase
{
public:
    VirtualLedEffect();
    ~VirtualLedEffect() override;

    HRESULT Initialize(ComPtr<ID3D11Device> device, ComPtr<ID3D11DeviceContext> context,
                       UINT gameWidth, UINT gameHeight, UINT windowWidth, UINT windowHeight,
                       DXGI_FORMAT format, DXGI_COLOR_SPACE_TYPE colorSpace = DXGI_COLOR_SPACE_RGB_FULL_G22_NONE_P709) override;

    void UpdateSettings(const AppSettings& settings) override;

    HRESULT Render(const AmbientRenderContext& ctx, TextureView& target) override;

private:
    __declspec(align(16))
    struct LedConstants
    {
        XMUINT4 barRect;
        UINT barPosition;
        UINT mirrored;
        UINT zoneCount;
        float stretchFactor;

        float spread;
        float falloff;
        float saturation;
        float sampleDepth;

        XMFLOAT2 gameResolution;
        XMFLOAT2 padding;
    };

    ComPtr<ID3D11ComputeShader> m_shader;

    UINT m_zoneCount = DEFAULT_LED_ZONE_COUNT;
    float m_spread = DEFAULT_LED_SPREAD;
    float m_falloff = DEFAULT_LED_FALLOFF;
    float m_saturation = DEFAULT_LED_SATURATION;
    float m_sampleDepth = DEFAULT_LED_SAMPLE_DEPTH;
    float m_stretchFactor = DEFAULT_STRETCH_FACTOR;
    bool m_mirrored = DEFAULT_MIRRORED;
};
