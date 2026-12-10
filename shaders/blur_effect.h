#pragma once

#include "ambient_effect.h"
#include "blur.h"
#include "copy.h"

class BlurEffect : public IAmbientEffect
{
public:
    BlurEffect();
    ~BlurEffect() override;

    HRESULT Initialize(ComPtr<ID3D11Device> device, ComPtr<ID3D11DeviceContext> context,
                       UINT gameWidth, UINT gameHeight, UINT windowWidth, UINT windowHeight,
                       DXGI_FORMAT format, DXGI_COLOR_SPACE_TYPE colorSpace = DXGI_COLOR_SPACE_RGB_FULL_G22_NONE_P709) override;

    void UpdateSettings(const AppSettings& settings) override;

    bool RequiresBarProjection() const override { return true; }

    HRESULT Render(const AmbientRenderContext& ctx, TextureView& target) override;

private:
    void RecreateBuffers();

    ComPtr<ID3D11Device> m_device;
    ComPtr<ID3D11DeviceContext> m_context;

    Blur m_blur;
    Copy m_copy;
    TextureView m_downsampledTexture;

    UINT m_width = 0;
    UINT m_height = 0;
    DXGI_FORMAT m_format = DXGI_FORMAT_UNKNOWN;

    UINT m_mipmapLevels = DEFAULT_MIPMAP_LEVELS;
    UINT m_blurPasses = DEFAULT_BLUR_PASSES;
    UINT m_blurSamples = DEFAULT_BLUR_SAMPLES;
};
