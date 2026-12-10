#pragma once

#include "ambient_effect.h"
#include "DirectXMath.h"

using namespace DirectX;

class ContactBlurEffect : public IAmbientEffect
{
public:
    ContactBlurEffect();
    ~ContactBlurEffect() override;

    HRESULT Initialize(ComPtr<ID3D11Device> device, ComPtr<ID3D11DeviceContext> context,
                       UINT gameWidth, UINT gameHeight, UINT windowWidth, UINT windowHeight,
                       DXGI_FORMAT format, DXGI_COLOR_SPACE_TYPE colorSpace = DXGI_COLOR_SPACE_RGB_FULL_G22_NONE_P709) override;

    void UpdateSettings(const AppSettings& settings) override;

    bool RequiresBarProjection() const override { return false; }

    HRESULT Render(const AmbientRenderContext& ctx, TextureView& target) override;

private:
    __declspec(align(16))
    struct ContactBlurConstants
    {
        XMUINT4 barRect;         // x: left, y: top, z: width, w: height
        UINT barPosition;        // 0: Top, 1: Bottom, 2: Left, 3: Right
        UINT mirrored;           // 1 or 0
        float stretchFactor;
        float falloff;
        float clearZone;
        float maxBlur;
        XMFLOAT2 gameResolution;
        XMFLOAT2 padding;
    };

    ComPtr<ID3D11Device> m_device;
    ComPtr<ID3D11DeviceContext> m_context;
    ComPtr<ID3D11ComputeShader> m_shader;
    ComPtr<ID3D11SamplerState> m_samplerState;
    ComPtr<ID3D11Buffer> m_constantBuffer;

    TextureView m_canvasTexture;

    UINT m_gameWidth = 0;
    UINT m_gameHeight = 0;
    UINT m_windowWidth = 0;
    UINT m_windowHeight = 0;
    DXGI_FORMAT m_format = DXGI_FORMAT_UNKNOWN;

    float m_falloff = DEFAULT_CONTACT_BLUR_FALLOFF;
    float m_clearZone = DEFAULT_CONTACT_BLUR_CLEAR_ZONE;
    float m_maxBlur = DEFAULT_CONTACT_BLUR_MAX_BLUR;
    float m_stretchFactor = DEFAULT_STRETCH_FACTOR;
    bool m_mirrored = DEFAULT_MIRRORED;
};
