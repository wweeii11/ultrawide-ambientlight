#include "led_effect.h"
#include "led_main_bin.h"
#include <algorithm>

VirtualLedEffect::VirtualLedEffect()
{
}

VirtualLedEffect::~VirtualLedEffect()
{
}

HRESULT VirtualLedEffect::Initialize(ComPtr<ID3D11Device> device, ComPtr<ID3D11DeviceContext> context,
                                     UINT gameWidth, UINT gameHeight, UINT windowWidth, UINT windowHeight,
                                     DXGI_FORMAT format, DXGI_COLOR_SPACE_TYPE colorSpace)
{
    if (m_device != device)
    {
        m_shader = nullptr;
    }

    HRESULT hr = InitializeBase(device, context, gameWidth, gameHeight, windowWidth, windowHeight,
                                format, colorSpace, sizeof(LedConstants));
    RETURN_IF_FAILED(hr);

    if (!m_shader)
    {
        hr = device->CreateComputeShader(g_led_main, sizeof(g_led_main), nullptr, &m_shader);
        RETURN_IF_FAILED(hr);
    }

    return S_OK;
}

void VirtualLedEffect::UpdateSettings(const AppSettings& settings)
{
    m_zoneCount = std::clamp(settings.ledZoneCount, 2u, 32u);
    m_spread = std::clamp(settings.ledSpread, 0.25f, 3.0f);
    m_falloff = std::clamp(settings.ledFalloff, 0.0f, 4.0f);
    m_saturation = std::clamp(settings.ledSaturation, 0.5f, 2.5f);
    m_sampleDepth = std::clamp(settings.ledSampleDepth, 0.01f, 0.45f);
    m_stretchFactor = settings.stretchFactor;
    m_mirrored = settings.mirrored;

    EnsureCanvasTexture();
}

HRESULT VirtualLedEffect::Render(const AmbientRenderContext& ctx, TextureView& target)
{
    if (!ctx.context || !ctx.source.GetTexture() || !m_canvasTexture.GetTexture() || !m_shader)
        return E_FAIL;

    if (ctx.source.GetSRV())
    {
        ctx.context->GenerateMips(ctx.source.GetSRV());
    }

    DispatchBars<LedConstants>(ctx.context, m_shader.Get(), ctx.source.GetSRV(), ctx.blackBars,
        [&](const BlackBar& bar, LedConstants& cb)
        {
            D3D11_RECT rect = bar.toRect();
            cb.barRect = XMUINT4((UINT)rect.left, (UINT)rect.top, bar.width, bar.height);
            cb.barPosition = static_cast<UINT>(bar.position);
            cb.mirrored = m_mirrored ? 1 : 0;
            cb.zoneCount = m_zoneCount;
            cb.stretchFactor = m_stretchFactor;
            cb.spread = m_spread;
            cb.falloff = m_falloff;
            cb.saturation = m_saturation;
            cb.sampleDepth = m_sampleDepth;
            cb.gameResolution = XMFLOAT2((float)ctx.gameWidth, (float)ctx.gameHeight);
        });

    target = m_canvasTexture;
    return S_OK;
}
