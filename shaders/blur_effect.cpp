#include "blur_effect.h"
#include <algorithm>

BlurEffect::BlurEffect()
{
}

BlurEffect::~BlurEffect()
{
}

HRESULT BlurEffect::Initialize(ComPtr<ID3D11Device> device, ComPtr<ID3D11DeviceContext> context,
                               UINT gameWidth, UINT gameHeight, UINT windowWidth, UINT windowHeight,
                               DXGI_FORMAT format, DXGI_COLOR_SPACE_TYPE colorSpace)
{
    if (m_device != device)
    {
        m_downsampledTexture.Clear();
    }
    m_device = device;
    m_context = context;
    m_width = gameWidth;
    m_height = gameHeight;
    m_format = format;

    m_copy.Initialize(device, context);
    RecreateBuffers();
    return S_OK;
}

void BlurEffect::UpdateSettings(const AppSettings& settings)
{
    m_mipmapLevels = std::clamp(settings.mipmapLevels, 0u, 12u);
    m_blurPasses = std::clamp(settings.blurPasses, 0u, 128u);
    m_blurSamples = std::clamp(settings.blurSamples / 2 * 2 + 1, 1u, 63u);

    RecreateBuffers();
}

void BlurEffect::RecreateBuffers()
{
    if (!m_device || m_width == 0 || m_height == 0 || m_format == DXGI_FORMAT_UNKNOWN)
        return;

    UINT mipWidth = (std::max)(1u, m_width >> m_mipmapLevels);
    UINT mipHeight = (std::max)(1u, m_height >> m_mipmapLevels);

    m_downsampledTexture.RecreateTexture(m_device.Get(), m_format, mipWidth, mipHeight);
    m_blur.Initialize(m_device, m_context, mipWidth, mipHeight, m_blurSamples);
}

HRESULT BlurEffect::Render(const AmbientRenderContext& ctx, TextureView& target)
{
    if (!ctx.context || !ctx.source.GetTexture() || !m_downsampledTexture.GetTexture())
        return E_FAIL;

    // Generate mipmaps on the captured game texture
    if (ctx.source.GetSRV())
    {
        ctx.context->GenerateMips(ctx.source.GetSRV());
    }

    // Extract and format-convert the requested mip level to the 16-bit float downsampled texture
    m_copy.Render(ctx.context, m_downsampledTexture, ctx.source, Copy::FlipNone, 1.0f, {}, (float)m_mipmapLevels);

    // Apply separable Gaussian blur passes
    if (m_blurPasses > 0)
    {
        m_blur.Render(ctx.context, m_downsampledTexture, m_blurPasses);
    }

    target = m_downsampledTexture;
    return S_OK;
}
