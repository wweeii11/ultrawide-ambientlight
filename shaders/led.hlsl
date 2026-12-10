#include "bar_common.hlsli"
#include "color_common.hlsli"

cbuffer LedParams : register(b0)
{
    uint4 barRect;
    uint barPosition;
    uint mirrored;
    uint zoneCount;
    float stretchFactor;

    float spread;
    float falloff;
    float saturation;
    float sampleDepth;

    float2 gameResolution;
    float2 padding;
};

Texture2D<float4> gGameTexture : register(t0);
RWTexture2D<float4> gOutput : register(u0);
SamplerState samLinear : register(s0);

[numthreads(16, 16, 1)]
void main(uint3 DTid : SV_DispatchThreadID)
{
    if (DTid.x >= barRect.z || DTid.y >= barRect.w)
        return;

    uint2 outCoord;
    float t;
    float2 baseUV;
    ComputeBarMapping(DTid.xy, barRect, barPosition, mirrored, stretchFactor, gameResolution, outCoord, t, baseUV);

    uint count = clamp(zoneCount, 2u, 32u);
    float zoneWidth = 1.0f / float(count);

    // Coordinate along the border edge (v for Left/Right, u for Top/Bottom)
    float edgeCoord = (barPosition >= 2) ? baseUV.y : baseUV.x;
    float depth = clamp(sampleDepth, 0.01f, 0.45f);

    // Physical LED cone: softer base width at the border (t=0), fanning out as t increases
    float coneSigma = zoneWidth * max(0.25f, spread) * (0.42f + 0.90f * t);

    float3 accumColor = 0.0f;
    float accumWeight = 0.0f;

    [loop]
    for (uint i = 0; i < count; i++)
    {
        float zoneCenter = (float(i) + 0.5f) * zoneWidth;
        float distAlong = abs(edgeCoord - zoneCenter);

        if (distAlong > coneSigma * 3.5f)
            continue;

        // Average across the border strip [0 .. depth] using 4 evenly spaced taps
        float3 ledColor = 0.0f;
        [unroll]
        for (int s = 0; s < 4; s++)
        {
            float d = ((float(s) + 0.5f) * 0.25f) * depth;
            float2 zoneUV;
            if (barPosition == 2)      zoneUV = float2(d, zoneCenter);
            else if (barPosition == 3) zoneUV = float2(1.0f - d, zoneCenter);
            else if (barPosition == 0) zoneUV = float2(zoneCenter, d);
            else                       zoneUV = float2(zoneCenter, 1.0f - d);

            ledColor += gGameTexture.SampleLevel(samLinear, zoneUV, 4.0f).rgb;
        }
        ledColor *= 0.25f;

        float w = exp(-0.5f * (distAlong * distAlong) / (coneSigma * coneSigma));
        accumColor += ledColor * w;
        accumWeight += w;
    }

    // Always normalize color cleanly, then apply a gentle bulb scallop modulation
    // so valleys between LEDs dim softly instead of forming harsh dark cones.
    float3 finalColor = accumColor / max(1e-5f, accumWeight);
    finalColor = AdjustSaturation(finalColor, saturation);

    float bulbScallop = lerp(0.55f, 1.0f, saturate(accumWeight));
    float hotspot = 1.0f + 0.25f * exp(-t * 5.0f);
    finalColor *= exp(-t * max(0.0f, falloff)) * hotspot * bulbScallop;

    gOutput[outCoord] = float4(finalColor, 1.0f);
}
