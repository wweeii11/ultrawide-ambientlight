#pragma once

#include "../common.h"
#include "../settings.h"
#include <memory>
#include <vector>

struct AmbientRenderContext
{
    ID3D11DeviceContext* context;
    const TextureView& source;
    const std::vector<BlackBar>& blackBars;
    UINT gameWidth;
    UINT gameHeight;
    UINT windowWidth;
    UINT windowHeight;
};

inline UINT GetEffectColorMode(DXGI_FORMAT format, DXGI_COLOR_SPACE_TYPE colorSpace)
{
    if (format == DXGI_FORMAT_R16G16B16A16_FLOAT)
        return 2; // scRGB (Linear BT.709)
    if (format == DXGI_FORMAT_R10G10B10A2_UNORM && colorSpace == DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020)
        return 1; // HDR10 (PQ BT.2020)
    return 0; // SDR
}

class IAmbientEffect
{
public:
    virtual ~IAmbientEffect() = default;

    // Initialize or resize D3D resources when device, dimensions, format, or color space changes
    virtual HRESULT Initialize(ComPtr<ID3D11Device> device, ComPtr<ID3D11DeviceContext> context,
                               UINT gameWidth, UINT gameHeight, UINT windowWidth, UINT windowHeight,
                               DXGI_FORMAT format, DXGI_COLOR_SPACE_TYPE colorSpace = DXGI_COLOR_SPACE_RGB_FULL_G22_NONE_P709) = 0;

    // Called when configuration settings update
    virtual void UpdateSettings(const AppSettings& settings) = 0;

    // Whether AmbientLight should perform default zoom & bar slicing (m_copy) on target,
    // or whether the effect already produced a canvas-sized texture with bars in place.
    virtual bool RequiresBarProjection() const { return true; }

    // Executes the effect.
    // ctx: Full render context (context, source game texture, black bar geometry, dimensions)
    // target: Output TextureView produced by the effect
    virtual HRESULT Render(const AmbientRenderContext& ctx, TextureView& target) = 0;
};
