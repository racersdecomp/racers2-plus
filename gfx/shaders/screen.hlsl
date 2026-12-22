// The SDL GPU backend's shader: screen-space (XYZRHW) and transformed (XYZ) vertices, Direct3D 8's two texture stages,
// alpha test and specular add. tools/build_shaders.py compiles it into screen_shaders.h.

#ifdef VERTEX

cbuffer PerDraw : register(b0, space1)
{
	float4 viewport; // left, top, 2 / width, 2 / height
	int4 vertexMode; // 1: transformed by world, view and projection; 0: screen space
	float4 clipX;    // the columns of world * view * projection (Direct3D's row vectors)
	float4 clipY;
	float4 clipZ;
	float4 clipW;
};

struct VSIn {
	float4 pos : TEXCOORD0;      // x, y in target pixels, z, 1 / w
	float4 diffuse : TEXCOORD1;  // D3DCOLOR: B, G, R, A in memory
	float4 specular : TEXCOORD2;
	float2 uv0 : TEXCOORD3;
	float2 uv1 : TEXCOORD4;
	float3 normal : TEXCOORD5;
};

struct VSOut {
	float4 diffuse : TEXCOORD0;
	float4 specular : TEXCOORD1;
	float2 uv0 : TEXCOORD2;
	float2 uv1 : TEXCOORD3;
	float4 pos : SV_Position;
};

VSOut main(VSIn i)
{
	VSOut o;
	// Direct3D 8 has its pixel centres at whole numbers: half a pixel right and down.
	if (vertexMode.x) {
		float4 p = float4(i.pos.xyz, 1.0);
		float4 clip = float4(dot(p, clipX), dot(p, clipY), dot(p, clipZ), dot(p, clipW));
		clip.x += 0.5 * viewport.z * clip.w;
		clip.y -= 0.5 * viewport.w * clip.w;
		o.pos = clip;
	}
	else {
		float x = (i.pos.x + 0.5 - viewport.x) * viewport.z - 1.0;
		float y = 1.0 - (i.pos.y + 0.5 - viewport.y) * viewport.w;
		float w = i.pos.w > 0.0 ? 1.0 / i.pos.w : 1.0;
		o.pos = float4(x * w, y * w, i.pos.z * w, w);
	}
	o.diffuse = i.diffuse.bgra;
	o.specular = i.specular.bgra;
	o.uv0 = i.uv0;
	o.uv1 = i.uv1;
	return o;
}

#else

#ifdef SPIRV
#define COMBINED(n) [[vk::combinedImageSampler]] [[vk::binding(n, 2)]]
#else
#define COMBINED(n)
#endif
COMBINED(0) Texture2D texture0 : register(t0, space2);
COMBINED(0) SamplerState sampler0 : register(s0, space2);
COMBINED(1) Texture2D texture1 : register(t1, space2);
COMBINED(1) SamplerState sampler1 : register(s1, space2);

// The numbers are Direct3D 8's (D3DTOP_*, D3DTA_*, D3DCMP_*).
cbuffer Stages : register(b0, space3)
{
	float4 factor;
	int4 colour0; // colour op, arg 1, arg 2, texture coordinate set
	int4 alpha0;  // alpha op, arg 1, arg 2, unused
	int4 colour1;
	int4 alpha1;
	int4 misc; // alpha test function (0: off), reference, specular add, unused
};

struct VSOut {
	float4 diffuse : TEXCOORD0;
	float4 specular : TEXCOORD1;
	float2 uv0 : TEXCOORD2;
	float2 uv1 : TEXCOORD3;
};

float4 Argument(int a, float4 diffuse, float4 current, float4 texel, float4 specular)
{
	int source = a & 15;
	float4 v = source == 0 ? diffuse : source == 1 ? current : source == 2 ? texel : source == 3 ? factor : specular;
	if (a & 16) {
		v = 1.0 - v;
	}
	return (a & 32) ? v.aaaa : v;
}

float4 Operation(int op, float4 a, float4 b, float4 diffuse, float4 current, float4 texel)
{
	float4 r = a; // D3DTOP_SELECTARG1
	if (op == 3) r = b;
	else if (op == 4) r = a * b;
	else if (op == 5) r = a * b * 2.0;
	else if (op == 6) r = a * b * 4.0;
	else if (op == 7) r = a + b;
	else if (op == 8) r = a + b - 0.5;
	else if (op == 12) r = lerp(b, a, diffuse.a);
	else if (op == 13) r = lerp(b, a, texel.a);
	else if (op == 14) r = lerp(b, a, factor.a);
	else if (op == 16) r = lerp(b, a, current.a);
	return saturate(r);
}

float4 Stage(int4 colour, int4 alpha, float4 diffuse, float4 current, float4 texel, float4 specular)
{
	float3 c = Operation(colour.x, Argument(colour.y, diffuse, current, texel, specular),
		Argument(colour.z, diffuse, current, texel, specular), diffuse, current, texel).rgb;
	float a = current.a;
	if (alpha.x != 1) {
		a = Operation(alpha.x, Argument(alpha.y, diffuse, current, texel, specular),
			Argument(alpha.z, diffuse, current, texel, specular), diffuse, current, texel).a;
	}
	return float4(c, a);
}

float4 main(VSOut i) : SV_Target0
{
	// Both are sampled whatever the stages do: derivatives need the same flow for every pixel.
	float4 texel0 = texture0.Sample(sampler0, colour0.w == 1 ? i.uv1 : i.uv0);
	float4 texel1 = texture1.Sample(sampler1, colour1.w == 1 ? i.uv1 : i.uv0);
	float4 c = i.diffuse;
	if (colour0.x != 1) { // D3DTOP_DISABLE ends the stages
		c = Stage(colour0, alpha0, i.diffuse, c, texel0, i.specular);
		if (colour1.x != 1) {
			c = Stage(colour1, alpha1, i.diffuse, c, texel1, i.specular);
		}
	}
	if (misc.z) {
		c.rgb = saturate(c.rgb + i.specular.rgb);
	}
	if (misc.x) {
		int a = (int) (c.a * 255.0 + 0.5);
		int r = misc.y;
		int f = misc.x;
		bool pass = f == 8 || (f == 2 && a < r) || (f == 3 && a == r) || (f == 4 && a <= r) || (f == 5 && a > r) ||
					(f == 6 && a != r) || (f == 7 && a >= r);
		if (!pass) {
			discard;
		}
	}
	return c;
}

#endif
