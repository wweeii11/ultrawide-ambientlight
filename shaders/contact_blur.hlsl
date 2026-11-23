cbuffer ContactBlurParams : register(b0)
{
    uint4 barRect;         // x: left, y: top, z: width, w: height (in canvas pixels)
    uint barPosition;      // 0: Top, 1: Bottom, 2: Left, 3: Right
    uint mirrored;         // 1 if mirrored inward, 0 if edge clamp
    float stretchFactor;   // e.g. 2.0 -> samples 0.5x deep into the game
    float falloff;         // curve exponent for diffusion transition (e.g. 1.5)
    float clearZone;       // fraction of bar with 100% clear reflection (e.g. 0.25 = 25%)
    float maxBlur;         // frosted glass diffusion strength at outer display bezel
    float2 gameResolution; // (gameWidth, gameHeight)
    float2 padding;
};

Texture2D<float4> gGameTexture : register(t0);
RWTexture2D<float4> gOutput : register(u0);
SamplerState samLinear : register(s0);

// 12-tap Poisson-disc distribution for smooth isotropic frosted glass diffusion
static const float2 TAP_OFFSETS[12] = {
    float2( 0.0000,  0.0000), // Center tap
    float2( 0.5278, -0.0858),
    float2(-0.0400,  0.5360),
    float2(-0.6704, -0.1799),
    float2(-0.4194, -0.6160),
    float2( 0.4404, -0.6393),
    float2(-0.1472, -0.9162),
    float2( 0.9097,  0.1415),
    float2( 0.3994,  0.8871),
    float2(-0.7397,  0.6094),
    float2(-0.9576, -0.2227),
    float2( 0.3236,  0.4287)
};

[numthreads(16, 16, 1)]
void main(uint3 DTid : SV_DispatchThreadID)
{
    uint x = DTid.x;
    uint y = DTid.y;

    if (x >= barRect.z || y >= barRect.w)
        return;

    uint2 outCoord = uint2(barRect.x + x, barRect.y + y);

    float t = 0.0f;
    float2 baseUV = float2(0.0f, 0.0f);
    float safeStretch = max(0.1f, stretchFactor);

    // Compute normalized distance t from contact edge (0 = contact edge, 1 = display outer bezel)
    // and mirrored reflection UV coordinate.
    // Stretch setting is inverse of how far to sample into the game area (stretch 2.0 => 0.5x sampling depth).
    if (barPosition == 2) // Left Bar (contact edge on the right)
    {
        t = float(barRect.z - 1 - x) / max(1.0f, float(barRect.z));
        float v = (float(outCoord.y) + 0.5f) / gameResolution.y;
        float sampleDepth = (mirrored > 0) ? (t * float(barRect.z) / (safeStretch * gameResolution.x)) : 0.0f;
        baseUV = float2(saturate(sampleDepth), saturate(v));
    }
    else if (barPosition == 3) // Right Bar (contact edge on the left)
    {
        t = float(x) / max(1.0f, float(barRect.z));
        float v = (float(outCoord.y) + 0.5f) / gameResolution.y;
        float sampleDepth = (mirrored > 0) ? (t * float(barRect.z) / (safeStretch * gameResolution.x)) : 0.0f;
        baseUV = float2(saturate(1.0f - sampleDepth), saturate(v));
    }
    else if (barPosition == 0) // Top Bar (contact edge on the bottom)
    {
        t = float(barRect.w - 1 - y) / max(1.0f, float(barRect.w));
        float u = (float(outCoord.x) + 0.5f) / gameResolution.x;
        float sampleDepth = (mirrored > 0) ? (t * float(barRect.w) / (safeStretch * gameResolution.y)) : 0.0f;
        baseUV = float2(saturate(u), saturate(sampleDepth));
    }
    else // Bottom Bar (barPosition == 1, contact edge on the top)
    {
        t = float(y) / max(1.0f, float(barRect.w));
        float u = (float(outCoord.x) + 0.5f) / gameResolution.x;
        float sampleDepth = (mirrored > 0) ? (t * float(barRect.w) / (safeStretch * gameResolution.y)) : 0.0f;
        baseUV = float2(saturate(u), saturate(1.0f - sampleDepth));
    }

    t = saturate(t);

    // Reflective surface with frosted glass diffusion:
    // For t <= clearZone (e.g. first 20-30% of bar): diffusion = 0 -> crystal-clear mirror reflection!
    // For t > clearZone: diffusion smoothly ramps up to 1.0 -> frosted glass diffusion.
    float diffusion = 0.0f;
    float safeClearZone = clamp(clearZone, 0.0f, 0.85f);
    if (t > safeClearZone)
    {
        float ramp = (t - safeClearZone) / (1.0f - safeClearZone);
        diffusion = pow(saturate(ramp), max(0.2f, falloff));
    }

    // Inside the clear reflection zone: sample native Mip 0 with zero spread (pure sharp mirror reflection)
    if (diffusion <= 0.0001f)
    {
        gOutput[outCoord] = gGameTexture.SampleLevel(samLinear, baseUV, 0.0f);
        return;
    }

    // Frosted glass: controlled trilinear Mip LOD + radial Poisson-disc kernel
    float maxLod = 3.5f * maxBlur;
    float lod = diffusion * maxLod;

    // Spread radius in pixels on the game texture
    float maxSpread = 28.0f * maxBlur;
    float spreadRadius = diffusion * maxSpread;
    float2 texelSize = 1.0f / gameResolution;
    float2 spreadUV = spreadRadius * texelSize;

    float4 color = float4(0.0f, 0.0f, 0.0f, 0.0f);
    float totalWeight = 0.0f;

    [unroll]
    for (int i = 0; i < 12; i++)
    {
        float2 offset = TAP_OFFSETS[i] * spreadUV;
        float2 sampleUV = saturate(baseUV + offset);
        
        // Gaussian radial weighting for smooth frosted glass blur
        float distSq = dot(TAP_OFFSETS[i], TAP_OFFSETS[i]);
        float weight = exp(-2.0f * distSq);
        
        color += gGameTexture.SampleLevel(samLinear, sampleUV, lod) * weight;
        totalWeight += weight;
    }

    color /= totalWeight;
    gOutput[outCoord] = color;
}
