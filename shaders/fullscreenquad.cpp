#include "fullscreenquad.h"
#include "d3dcompiler.h"

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "d3dcompiler.lib")
#pragma comment(lib, "dxgi.lib")

using namespace DirectX;

const char* QUAD_VS = R"(

struct VS_INPUT
{
    float3 Pos : POSITION;
    float2 Tex : TEXCOORD0;
};

struct PS_INPUT
{
    float4 Pos : SV_POSITION;
    float2 Tex : TEXCOORD0;
};

PS_INPUT VS(VS_INPUT input)
{
    PS_INPUT output;
    output.Pos = float4(input.Pos, 1.0f);
    output.Tex = input.Tex;
    return output;
}

)";

const char* QUAD_PS = R"(

cbuffer PresentParams : register(b0)
{
    float ditherScale;
    float3 padding;
};

Texture2D<float4> gInput : register(t0);

struct PS_INPUT
{
    float4 Pos : SV_POSITION;
    float2 Tex : TEXCOORD0;
};

float IGN(float2 p)
{
    return frac(52.9829189f * frac(dot(p, float2(0.06711056f, 0.00583715f))));
}

float4 PS(PS_INPUT input) : SV_TARGET
{
    int2 coord = int2(input.Pos.xy);
    float4 c = gInput.Load(int3(coord, 0));
    if (ditherScale > 0.0f && c.a > 0.0f)
    {
        float n1 = IGN(float2(coord));
        float n2 = IGN(float2(coord) + float2(5.588238f, 5.588238f));
        float dither = (n1 - n2) * ditherScale;
        c.rgb = clamp(c.rgb + dither, 0.0f, c.a);
    }
    return c;
}

)";

__declspec(align(16))
struct Vertex
{
    XMFLOAT3 position;
    XMFLOAT2 texCoord;
};

FullScreenQuad::FullScreenQuad()
{
}

FullScreenQuad::~FullScreenQuad()
{
}

HRESULT FullScreenQuad::Initialize(ComPtr<ID3D11Device> device, ComPtr<ID3D11DeviceContext> context)
{
    HRESULT hr = S_OK;
    if (m_device != device)
    {
        m_vertexShader = nullptr;
        m_pixelShader = nullptr;
        m_vertexLayout = nullptr;
        m_vertexBuffer = nullptr;
        m_params = nullptr;
    }

    m_device = device;
    m_context = context;

    if (!m_vertexShader)
    {
        ID3DBlob* errorBlob = nullptr;

        // Compile and create vertex shader
        ID3DBlob* vsBlob = nullptr;
        hr = D3DCompile(QUAD_VS, strlen(QUAD_VS), "VS", nullptr, nullptr, "VS", "vs_4_0", 0, 0, &vsBlob, &errorBlob);
        if (errorBlob) errorBlob->Release();
        RETURN_IF_FAILED(hr);
        hr = m_device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, &m_vertexShader);
        if (FAILED(hr))
        {
            vsBlob->Release();
            return hr;
        }

        // Create input layout
        D3D11_INPUT_ELEMENT_DESC layout[] =
        {
            { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
            { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        };
        UINT numElements = ARRAYSIZE(layout);

        hr = device->CreateInputLayout(layout, numElements, vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), &m_vertexLayout);
        vsBlob->Release();
        RETURN_IF_FAILED(hr);

        // Compile and create pixel shader
        ID3DBlob* psBlob = nullptr;
        errorBlob = nullptr;
        hr = D3DCompile(QUAD_PS, strlen(QUAD_PS), "PS", nullptr, nullptr, "PS", "ps_4_0", 0, 0, &psBlob, &errorBlob);
        if (errorBlob) errorBlob->Release();
        RETURN_IF_FAILED(hr);
        hr = m_device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr, &m_pixelShader);
        psBlob->Release();
        RETURN_IF_FAILED(hr);

        // Define a simple quad with texture coordinates
        Vertex quadVertices[] =
        {
            { XMFLOAT3(-1.0f, -1.0f, 0.0f), XMFLOAT2(0.0f, 1.0f) },
            { XMFLOAT3(-1.0f, 1.0f, 0.0f), XMFLOAT2(0.0f, 0.0f) },
            { XMFLOAT3(1.0f, -1.0f, 0.0f), XMFLOAT2(1.0f, 1.0f) },
            { XMFLOAT3(1.0f, 1.0f, 0.0f), XMFLOAT2(1.0f, 0.0f) },
        };

        D3D11_BUFFER_DESC bufferDesc = {};
        bufferDesc.Usage = D3D11_USAGE_DEFAULT;
        bufferDesc.ByteWidth = sizeof(quadVertices);
        bufferDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;

        D3D11_SUBRESOURCE_DATA initData = {};
        initData.pSysMem = quadVertices;

        hr = device->CreateBuffer(&bufferDesc, &initData, &m_vertexBuffer);
        RETURN_IF_FAILED(hr);

        D3D11_BUFFER_DESC cbDesc = {};
        cbDesc.Usage = D3D11_USAGE_DEFAULT;
        cbDesc.ByteWidth = sizeof(PresentParams);
        cbDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        hr = device->CreateBuffer(&cbDesc, nullptr, &m_params);
        RETURN_IF_FAILED(hr);
    }

    return hr;
}

HRESULT FullScreenQuad::Render(ID3D11DeviceContext* context)
{
    // Set the vertex buffer
    context->IASetInputLayout(m_vertexLayout.Get());

    UINT stride = sizeof(Vertex);
    UINT offset = 0;
    context->IASetVertexBuffers(0, 1, m_vertexBuffer.GetAddressOf(), &stride, &offset);

    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);

    context->VSSetShader(m_vertexShader.Get(), nullptr, 0);

    return S_OK;
}

HRESULT FullScreenQuad::Present(ID3D11DeviceContext* context, ID3D11ShaderResourceView* sourceSRV,
                                ID3D11RenderTargetView* targetRTV, UINT width, UINT height, float ditherScale)
{
    if (!context || !sourceSRV || !targetRTV || !m_pixelShader)
        return E_FAIL;

    PresentParams cb = {};
    cb.ditherScale = ditherScale;
    context->UpdateSubresource(m_params.Get(), 0, nullptr, &cb, sizeof(cb), 0);

    D3D11_VIEWPORT vp = {};
    vp.TopLeftX = 0.0f;
    vp.TopLeftY = 0.0f;
    vp.Width = (float)width;
    vp.Height = (float)height;
    vp.MinDepth = 0.0f;
    vp.MaxDepth = 1.0f;

    context->OMSetRenderTargets(1, &targetRTV, nullptr);
    context->OMSetBlendState(nullptr, nullptr, 0xFFFFFFFF);
    context->RSSetViewports(1, &vp);

    Render(context);
    context->PSSetShader(m_pixelShader.Get(), nullptr, 0);
    context->PSSetConstantBuffers(0, 1, m_params.GetAddressOf());
    context->PSSetShaderResources(0, 1, &sourceSRV);

    context->Draw(4, 0);

    ID3D11ShaderResourceView* nullSRV = nullptr;
    context->PSSetShaderResources(0, 1, &nullSRV);
    context->PSSetShader(nullptr, nullptr, 0);

    return S_OK;
}
