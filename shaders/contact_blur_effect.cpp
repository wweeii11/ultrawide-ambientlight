#include "contact_blur_effect.h"
#include "contact_blur_main_bin.h"
#include <algorithm>

ContactBlurEffect::ContactBlurEffect()
{
}

ContactBlurEffect::~ContactBlurEffect()
{
}

HRESULT ContactBlurEffect::Initialize(ComPtr<ID3D11Device> device, ComPtr<ID3D11DeviceContext> context,
                                      UINT gameWidth, UINT gameHeight, UINT windowWidth, UINT windowHeight,
                                      DXGI_FORMAT format, DXGI_COLOR_SPACE_TYPE colorSpace)
{
    HRESULT hr = S_OK;
    if (m_device != device)
    {
        m_shader = nullptr;
        m_samplerState = nullptr;
        m_constantBuffer = nullptr;
        m_canvasTexture.Clear();
    }
    m_device = device;
    m_context = context;
    m_gameWidth = gameWidth;
    m_gameHeight = gameHeight;
    m_windowWidth = windowWidth;
    m_windowHeight = windowHeight;
    m_format = format;

    if (!m_shader)
    {
        hr = device->CreateComputeShader(g_contact_blur_main, sizeof(g_contact_blur_main), nullptr, &m_shader);
        RETURN_IF_FAILED(hr);

        D3D11_SAMPLER_DESC samplerDesc = {};
        samplerDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        samplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
        samplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
        samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        samplerDesc.ComparisonFunc = D3D11_COMPARISON_NEVER;
        samplerDesc.MinLOD = 0;
        samplerDesc.MaxLOD = D3D11_FLOAT32_MAX;
        hr = device->CreateSamplerState(&samplerDesc, &m_samplerState);
        RETURN_IF_FAILED(hr);

        D3D11_BUFFER_DESC bufferDesc = {};
        bufferDesc.Usage = D3D11_USAGE_DEFAULT;
        bufferDesc.ByteWidth = sizeof(ContactBlurConstants);
        bufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        hr = device->CreateBuffer(&bufferDesc, nullptr, &m_constantBuffer);
        RETURN_IF_FAILED(hr);
    }

    if (windowWidth > 0 && windowHeight > 0)
    {
        m_canvasTexture.RecreateTexture(device.Get(), format, windowWidth, windowHeight);
    }

    return hr;
}

void ContactBlurEffect::UpdateSettings(const AppSettings& settings)
{
    m_falloff = std::clamp(settings.contactBlurFalloff, 0.2f, 4.0f);
    m_clearZone = std::clamp(settings.contactBlurClearZone, 0.0f, 0.85f);
    m_maxBlur = std::clamp(settings.contactBlurMaxBlur, 0.1f, 3.0f);
    m_stretchFactor = settings.stretchFactor;
    m_mirrored = true; // Reflective surface always mirrors inward across the border

    if (m_device && m_windowWidth > 0 && m_windowHeight > 0 && m_format != DXGI_FORMAT_UNKNOWN)
    {
        m_canvasTexture.RecreateTexture(m_device.Get(), m_format, m_windowWidth, m_windowHeight);
    }
}

HRESULT ContactBlurEffect::Render(const AmbientRenderContext& ctx, TextureView& target)
{
    if (!ctx.context || !ctx.source.GetTexture() || !m_canvasTexture.GetTexture() || !m_shader)
        return E_FAIL;

    // 1. Generate full mip chain for trilinear variable LOD
    if (ctx.source.GetSRV())
    {
        ctx.context->GenerateMips(ctx.source.GetSRV());
    }

    // 2. Clear canvas texture
    float clearColor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    ID3D11RenderTargetView* rtv = m_canvasTexture.GetRTV();
    if (rtv)
    {
        ctx.context->ClearRenderTargetView(rtv, clearColor);
    }

    // 3. Set compute shader and bindings
    ctx.context->CSSetShader(m_shader.Get(), nullptr, 0);
    ctx.context->CSSetSamplers(0, 1, m_samplerState.GetAddressOf());

    ID3D11ShaderResourceView* srv = ctx.source.GetSRV();
    ctx.context->CSSetShaderResources(0, 1, &srv);

    ID3D11UnorderedAccessView* uav = m_canvasTexture.GetUAV();
    ctx.context->CSSetUnorderedAccessViews(0, 1, &uav, nullptr);

    ctx.context->CSSetConstantBuffers(0, 1, m_constantBuffer.GetAddressOf());

    // 4. Dispatch compute shader for each active black bar
    for (const auto& bar : ctx.blackBars)
    {
        D3D11_RECT rect = bar.toRect();
        UINT barW = bar.width;
        UINT barH = bar.height;
        if (barW == 0 || barH == 0)
            continue;

        ContactBlurConstants cb = {};
        cb.barRect = XMUINT4((UINT)rect.left, (UINT)rect.top, barW, barH);
        cb.barPosition = static_cast<UINT>(bar.position);
        cb.mirrored = m_mirrored ? 1 : 0;
        cb.stretchFactor = m_stretchFactor;
        cb.falloff = m_falloff;
        cb.clearZone = m_clearZone;
        cb.maxBlur = m_maxBlur;
        cb.gameResolution = XMFLOAT2((float)ctx.gameWidth, (float)ctx.gameHeight);

        ctx.context->UpdateSubresource(m_constantBuffer.Get(), 0, nullptr, &cb, sizeof(cb), 0);

        ctx.context->Dispatch((barW + 15) / 16, (barH + 15) / 16, 1);
    }

    // 5. Unbind compute resources
    uav = nullptr;
    ctx.context->CSSetUnorderedAccessViews(0, 1, &uav, nullptr);
    srv = nullptr;
    ctx.context->CSSetShaderResources(0, 1, &srv);

    target = m_canvasTexture;
    return S_OK;
}
