#ifndef COLOR_COMMON_HLSLI
#define COLOR_COMMON_HLSLI

static const float3 LUMA_WEIGHTS_709 = float3(0.2126f, 0.7152f, 0.0722f);
static const float3 LUMA_WEIGHTS_2020 = float3(0.2627f, 0.6780f, 0.0593f);

float3 DecodePQ(float3 v)
{
    const float m1 = 0.1593017578125f;
    const float m2 = 78.84375f;
    const float c1 = 0.8359375f;
    const float c2 = 18.8515625f;
    const float c3 = 18.6875f;
    float3 v_pow = pow(max(v, 0.00001f), 1.0f / m2);
    return pow(max(v_pow - c1, 0.0f) / (c2 - c3 * v_pow), 1.0f / m1);
}

// colorMode: 0 = SDR (gamma 2.2), 1 = HDR10 (PQ BT.2020), 2 = scRGB (Linear BT.709)
float ComputePerceptualLuma(float3 rgb, uint colorMode)
{
    if (colorMode == 1)
    {
        float3 lin = DecodePQ(saturate(rgb));
        return saturate(dot(lin, LUMA_WEIGHTS_2020) * 10.0f);
    }
    else if (colorMode == 2)
    {
        return saturate(dot(max(rgb, 0.0f), LUMA_WEIGHTS_709));
    }
    else
    {
        float3 lin = pow(max(rgb, 0.0f), 2.2f);
        return saturate(dot(lin, LUMA_WEIGHTS_709));
    }
}

float3 ExtractBrightColor(float3 rgb, uint colorMode, float threshold, float softKnee, float saturationBoost)
{
    float luma = ComputePerceptualLuma(rgb, colorMode);
    float knee = threshold * softKnee + 1e-5f;
    float soft = luma - threshold + knee;
    soft = clamp(soft, 0.0f, 2.0f * knee);
    soft = (soft * soft) / (4.0f * knee + 1e-5f);
    float contribution = max(soft, luma - threshold) / max(luma, 1e-5f);
    contribution = saturate(contribution);

    float3 result = rgb * contribution;
    if (saturationBoost != 1.0f)
    {
        float outLuma = dot(result, LUMA_WEIGHTS_709);
        result = max(0.0f, lerp(float3(outLuma, outLuma, outLuma), result, saturationBoost));
    }
    return result;
}

float3 AdjustSaturation(float3 rgb, float saturation)
{
    float luma = dot(rgb, LUMA_WEIGHTS_709);
    return max(0.0f, lerp(float3(luma, luma, luma), rgb, saturation));
}

#endif
