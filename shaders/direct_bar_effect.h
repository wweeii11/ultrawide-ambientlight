#pragma once

#include "ambient_effect.h"

// Shared base for effects that render directly into the black bar regions of a window-sized canvas.
class DirectBarEffectBase : public IAmbientEffect
{
public:
    bool RequiresBarProjection() const override { return false; }

protected:
    HRESULT InitializeBase(ComPtr<ID3D11Device> device, ComPtr<ID3D11DeviceContext> context,
                           UINT gameWidth, UINT gameHeight, UINT windowWidth, UINT windowHeight,
                           DXGI_FORMAT format, DXGI_COLOR_SPACE_TYPE colorSpace, UINT constantBufferSize)
    {
        HRESULT hr = S_OK;
        if (m_device != device)
        {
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
        m_colorSpace = colorSpace;
        m_colorMode = GetEffectColorMode(format, colorSpace);

        if (!m_samplerState)
        {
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
        }

        if (!m_constantBuffer && constantBufferSize > 0)
        {
            D3D11_BUFFER_DESC bufferDesc = {};
            bufferDesc.Usage = D3D11_USAGE_DEFAULT;
            bufferDesc.ByteWidth = constantBufferSize;
            bufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
            hr = device->CreateBuffer(&bufferDesc, nullptr, &m_constantBuffer);
            RETURN_IF_FAILED(hr);
        }

        if (windowWidth > 0 && windowHeight > 0 && format != DXGI_FORMAT_UNKNOWN)
        {
            m_canvasTexture.RecreateTexture(device.Get(), format, windowWidth, windowHeight);
        }

        return hr;
    }

    void EnsureCanvasTexture()
    {
        if (m_device && m_windowWidth > 0 && m_windowHeight > 0 && m_format != DXGI_FORMAT_UNKNOWN)
        {
            m_canvasTexture.RecreateTexture(m_device.Get(), m_format, m_windowWidth, m_windowHeight);
        }
    }

    void ClearCanvas(ID3D11DeviceContext* context)
    {
        float clearColor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
        if (ID3D11RenderTargetView* rtv = m_canvasTexture.GetRTV())
        {
            context->ClearRenderTargetView(rtv, clearColor);
        }
    }

    template <typename TConstants, typename FillFn>
    void DispatchBars(ID3D11DeviceContext* context, ID3D11ComputeShader* shader,
                      ID3D11ShaderResourceView* sourceSRV, const std::vector<BlackBar>& blackBars,
                      FillFn&& fillConstants)
    {
        ClearCanvas(context);

        context->CSSetShader(shader, nullptr, 0);
        context->CSSetSamplers(0, 1, m_samplerState.GetAddressOf());
        context->CSSetShaderResources(0, 1, &sourceSRV);

        ID3D11UnorderedAccessView* uav = m_canvasTexture.GetUAV();
        context->CSSetUnorderedAccessViews(0, 1, &uav, nullptr);
        context->CSSetConstantBuffers(0, 1, m_constantBuffer.GetAddressOf());

        for (const auto& bar : blackBars)
        {
            if (bar.width == 0 || bar.height == 0)
                continue;

            TConstants cb = {};
            fillConstants(bar, cb);
            context->UpdateSubresource(m_constantBuffer.Get(), 0, nullptr, &cb, sizeof(cb), 0);
            context->Dispatch((bar.width + 15) / 16, (bar.height + 15) / 16, 1);
        }

        uav = nullptr;
        context->CSSetUnorderedAccessViews(0, 1, &uav, nullptr);
        ID3D11ShaderResourceView* nullSRV = nullptr;
        context->CSSetShaderResources(0, 1, &nullSRV);
    }

    ComPtr<ID3D11Device> m_device;
    ComPtr<ID3D11DeviceContext> m_context;
    ComPtr<ID3D11SamplerState> m_samplerState;
    ComPtr<ID3D11Buffer> m_constantBuffer;
    TextureView m_canvasTexture;

    UINT m_gameWidth = 0;
    UINT m_gameHeight = 0;
    UINT m_windowWidth = 0;
    UINT m_windowHeight = 0;
    DXGI_FORMAT m_format = DXGI_FORMAT_UNKNOWN;
    DXGI_COLOR_SPACE_TYPE m_colorSpace = DXGI_COLOR_SPACE_RGB_FULL_G22_NONE_P709;
    UINT m_colorMode = 0;
};
