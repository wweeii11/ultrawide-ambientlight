#ifndef BAR_COMMON_HLSLI
#define BAR_COMMON_HLSLI

// Computes canvas output coordinate, normalized distance t from contact edge (0 = contact, 1 = outer bezel),
// and mirrored/stretched UV coordinate into the game texture.
void ComputeBarMapping(
    uint2 localXY,
    uint4 barRect,
    uint barPosition,
    uint mirrored,
    float stretchFactor,
    float2 gameResolution,
    out uint2 outCoord,
    out float t,
    out float2 baseUV)
{
    outCoord = uint2(barRect.x + localXY.x, barRect.y + localXY.y);
    float safeStretch = max(0.1f, stretchFactor);
    t = 0.0f;
    baseUV = float2(0.0f, 0.0f);

    if (barPosition == 2) // Left Bar (contact edge on the right)
    {
        t = float(barRect.z - 1 - localXY.x) / max(1.0f, float(barRect.z));
        float v = (float(outCoord.y) + 0.5f) / gameResolution.y;
        float sampleDepth = (mirrored > 0) ? (t * float(barRect.z) / (safeStretch * gameResolution.x)) : 0.0f;
        baseUV = float2(saturate(sampleDepth), saturate(v));
    }
    else if (barPosition == 3) // Right Bar (contact edge on the left)
    {
        t = float(localXY.x) / max(1.0f, float(barRect.z));
        float v = (float(outCoord.y) + 0.5f) / gameResolution.y;
        float sampleDepth = (mirrored > 0) ? (t * float(barRect.z) / (safeStretch * gameResolution.x)) : 0.0f;
        baseUV = float2(saturate(1.0f - sampleDepth), saturate(v));
    }
    else if (barPosition == 0) // Top Bar (contact edge on the bottom)
    {
        t = float(barRect.w - 1 - localXY.y) / max(1.0f, float(barRect.w));
        float u = (float(outCoord.x) + 0.5f) / gameResolution.x;
        float sampleDepth = (mirrored > 0) ? (t * float(barRect.w) / (safeStretch * gameResolution.y)) : 0.0f;
        baseUV = float2(saturate(u), saturate(sampleDepth));
    }
    else // Bottom Bar (barPosition == 1, contact edge on the top)
    {
        t = float(localXY.y) / max(1.0f, float(barRect.w));
        float u = (float(outCoord.x) + 0.5f) / gameResolution.x;
        float sampleDepth = (mirrored > 0) ? (t * float(barRect.w) / (safeStretch * gameResolution.y)) : 0.0f;
        baseUV = float2(saturate(u), saturate(1.0f - sampleDepth));
    }

    t = saturate(t);
}

#endif
