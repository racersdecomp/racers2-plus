// PLUS: bloom and a little colour over a race's picture. Two passes: the bright parts into a half-size texture, whose
// smaller levels are its blur; then that added to the picture, and the colours graded.

cbuffer Post : register(b0, space3)
{
	float4 pass; // x: 0 the bright parts, 1 the composite; y, z: one over the size of the pass's target
};

#ifdef VERTEX

float4 main(uint index : SV_VertexID) : SV_Position
{
	return float4(index == 1 ? 3.0 : -1.0, index == 2 ? 3.0 : -1.0, 0.0, 1.0); // one triangle over everything
}

#else

#ifdef SPIRV
#define COMBINED(n) [[vk::combinedImageSampler]] [[vk::binding(n, 2)]]
#else
#define COMBINED(n)
#endif
COMBINED(0) Texture2D scene : register(t0, space2);
COMBINED(0) SamplerState sceneSampler : register(s0, space2);
COMBINED(1) Texture2D bloom : register(t1, space2);
COMBINED(1) SamplerState bloomSampler : register(s1, space2);

static const float c_threshold = 0.78; // of the strongest channel: brighter than this glows
static const float c_glow = 0.6;
static const float c_saturation = 1.12;
static const float c_contrast = 0.14; // of the way to an S curve

// Four taps around: a level's texels do not show as squares.
float3 Blurred(float2 uv, float level, float2 texel)
{
	float2 d = texel * exp2(level);
	return (bloom.SampleLevel(bloomSampler, uv + float2(d.x, d.y), level).rgb +
			bloom.SampleLevel(bloomSampler, uv + float2(-d.x, d.y), level).rgb +
			bloom.SampleLevel(bloomSampler, uv + float2(d.x, -d.y), level).rgb +
			bloom.SampleLevel(bloomSampler, uv + float2(-d.x, -d.y), level).rgb) *
		   0.25;
}

float4 main(float4 pos : SV_Position) : SV_Target0
{
	float2 uv = pos.xy * pass.yz;
	float4 colour = scene.SampleLevel(sceneSampler, uv, 0.0);
	float3 blur = Blurred(uv, 1.0, pass.yz) + Blurred(uv, 2.0, pass.yz) + Blurred(uv, 3.0, pass.yz);
	if (pass.x == 0.0) {
		// Squared, so that the merely light (a pale sky, snow) glows far less than the bright (lamps, lava, flames).
		float strongest = max(colour.r, max(colour.g, colour.b));
		float over = saturate((strongest - c_threshold) / (1.0 - c_threshold));
		return float4(colour.rgb * over * over, 1.0);
	}
	float3 c = colour.rgb + blur * (c_glow / 3.0) * (1.0 - colour.rgb * 0.9); // none to speak of where it is bright already: snow keeps its grain
	float grey = dot(c, float3(0.299, 0.587, 0.114));
	c = saturate(lerp(float3(grey, grey, grey), c, c_saturation));
	c = lerp(c, c * c * (3.0 - 2.0 * c), c_contrast);
	return float4(c, colour.a);
}

#endif
