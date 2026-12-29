// The SDL GPU backend's shader: screen-space (XYZRHW) and transformed (XYZ) vertices, Direct3D 8's vertex lighting,
// texture coordinate generation and transforms, two texture stages (2D or cube), alpha test and specular add.
// tools/build_shaders.py compiles it into screen_shaders.h.

#ifdef VERTEX

cbuffer PerDraw : register(b0, space1)
{
	float4 viewport; // left, top, 2 / width, 2 / height
	int4 vertexMode; // transformed (0: screen space), lit, local viewer, VR (0: none, 1: the scene, 2: the floating panel, 3: a placed sprite, 5: over the whole view)
	float4 clipX;    // the columns of world * view * projection (Direct3D's row vectors)
	float4 clipY;
	float4 clipZ;
	float4 clipW;
	float4 cameraX; // the columns of world * view
	float4 cameraY;
	float4 cameraZ;
	int4 sources; // diffuse, specular, ambient, emissive from: 0 the material, 1 vertex diffuse, 2 vertex specular
	float4 materialDiffuse;
	float4 materialSpecular;
	float4 materialAmbient;
	float4 materialEmissive;
	float4 globalAmbient; // w: the material's power
	// Stage 0 and 1: coordinate source (0, 1: the vertex's set; 2 normal, 3 position, 4 reflection vector, all in camera
	// space) and the number of transformed coordinates (0: not transformed).
	int4 coordinates;
	float4 texture0X; // the columns of the texture matrices
	float4 texture0Y;
	float4 texture0Z;
	float4 texture1X;
	float4 texture1Y;
	float4 texture1Z;
	float4 eyeX;      // VR: the clip x, y and w of an eye, for a camera space point
	float4 eyeY;
	float4 eyeW;
	float4 vrDepth;   // the projection's two numbers for z
	float4 unproject; // picture to camera space at w 1: x, y; the mirroring
	float4 place;     // the draw's viewport in the whole picture: size, centre
	float4 panel;     // half width, half height, distance (a placed sprite: xy its anchor in the picture); a placed sprite's depth (0: at infinity)
};

struct Light {
	float4 diffuse;
	float4 specular;
	float4 ambient;
	float4 position;    // camera space; w: D3DLIGHTTYPE
	float4 direction;   // camera space, unit; w: range
	float4 attenuation; // constant, linear, quadratic; w: falloff
	float4 cone;        // cos(theta / 2), cos(phi / 2)
};

cbuffer Lights : register(b1, space1)
{
	int4 lightCount;
	Light lights[8];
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
	float3 uv0 : TEXCOORD2; // stage 0's coordinates
	float3 uv1 : TEXCOORD3; // stage 1's
	float4 pos : SV_Position;
};

float4 Source(int source, float4 material, float4 diffuse, float4 specular)
{
	return source == 1 ? diffuse : source == 2 ? specular : material;
}

// Direct3D 8's fixed-function vertex lighting, in camera space.
void Lighting(float3 position, float3 normal, float4 diffuse, float4 specular, out float4 colour, out float4 shine)
{
	float4 md = Source(sources.x, materialDiffuse, diffuse, specular);
	float4 ms = Source(sources.y, materialSpecular, diffuse, specular);
	float4 ma = Source(sources.z, materialAmbient, diffuse, specular);
	float4 me = Source(sources.w, materialEmissive, diffuse, specular);
	float3 ambient = globalAmbient.rgb;
	float3 direct = 0.0;
	float3 highlight = 0.0;
	float3 viewer = vertexMode.z ? -normalize(position) : float3(0.0, 0.0, -1.0);
	for (int n = 0; n < lightCount.x; n++) {
		Light light = lights[n];
		float3 l = -light.direction.xyz;
		float strength = 1.0;
		if (light.position.w != 3.0) { // not directional
			float3 to = light.position.xyz - position;
			float distance = length(to);
			if (distance > light.direction.w) {
				continue;
			}
			l = distance > 0.0 ? to / distance : float3(0.0, 0.0, 0.0);
			float divisor = light.attenuation.x + light.attenuation.y * distance +
							light.attenuation.z * distance * distance;
			strength = divisor > 0.0 ? 1.0 / divisor : 1.0;
			if (light.position.w == 2.0) { // spot
				float rho = dot(light.direction.xyz, -l);
				if (rho <= light.cone.y) {
					strength = 0.0;
				}
				else if (rho <= light.cone.x) {
					strength *= pow(max((rho - light.cone.y) / (light.cone.x - light.cone.y), 0.000001),
						light.attenuation.w);
				}
			}
		}
		ambient += light.ambient.rgb * strength;
		float nl = dot(normal, l);
		if (nl > 0.0) {
			direct += light.diffuse.rgb * (nl * strength);
			float nh = dot(normal, normalize(l + viewer));
			if (nh > 0.0) {
				highlight += light.specular.rgb * (pow(nh, globalAmbient.w) * strength);
			}
		}
	}
	colour = saturate(float4(me.rgb + ma.rgb * ambient + md.rgb * direct, md.a));
	shine = saturate(float4(ms.rgb * highlight, specular.a));
}

float3 Coordinates(int2 mode, float4 columnX, float4 columnY, float4 columnZ, VSIn i, float3 position, float3 normal,
	float3 reflection)
{
	float4 c = float4(mode.x == 1 ? i.uv1 : i.uv0, 1.0, 0.0);
	if (mode.x >= 2) {
		c = float4(mode.x == 2 ? normal : mode.x == 3 ? position : reflection, 1.0);
	}
	if (mode.y == 0) {
		return c.xyz;
	}
	return float3(dot(c, columnX), dot(c, columnY), dot(c, columnZ));
}

// A camera space point as an eye of a headset sees it.
float4 Eye(float3 v)
{
	float4 p = float4(v, 1.0);
	float w = dot(p, eyeW);
	return float4(dot(p, eyeX), dot(p, eyeY), vrDepth.x * w + vrDepth.y, w);
}

// The flat picture, on a panel before the player: the depth stays the flat one.
float4 Panel(float4 flat)
{
	float2 n = flat.xy / flat.w * place.xy + place.zw;
	float4 seen = Eye(float3(n * panel.xy, panel.z));
	return float4(seen.xy, flat.z / flat.w * seen.w, seen.w);
}

// A sprite of the screen placed in the world, along the camera's ray through it: the depth stays the flat one.
float4 World(float4 flat)
{
	float2 ray = (flat.xy / flat.w * place.xy + place.zw) * unproject.xy;
	float4 p = float4(ray, 1.0, 0.0);
	if (panel.w > 0.0) {
		// about the group's anchor, on a plane square to the line from the head to it
		float3 anchor = float3(panel.xy * unproject.xy, 1.0) * panel.w;
		float3 facing = normalize(anchor);
		float3 right = normalize(cross(float3(0.0, 1.0, 0.0), facing));
		float3 up = cross(facing, right);
		float2 off = ray * panel.w - anchor.xy;
		p = float4(anchor + right * off.x + up * off.y, 1.0);
	}
	float w = dot(p, eyeW);
	return float4(dot(p, eyeX), dot(p, eyeY), flat.z / flat.w * w, w);
}

VSOut main(VSIn i)
{
	VSOut o;
	// Direct3D 8 has its pixel centres at whole numbers. The backend shifts the viewport half a pixel right and down:
	// added here, in floats, it would round differently from vertex to vertex.
	o.diffuse = i.diffuse.bgra;
	o.specular = i.specular.bgra;
	if (vertexMode.x) {
		float4 p = float4(i.pos.xyz, 1.0);
		float4 clip = float4(dot(p, clipX), dot(p, clipY), dot(p, clipZ), dot(p, clipW));
		o.pos = clip;
		if (vertexMode.w == 2) {
			o.pos = Panel(clip);
		}
		float3 position = float3(dot(p, cameraX), dot(p, cameraY), dot(p, cameraZ));
		float3 normal = float3(dot(i.normal, cameraX.xyz), dot(i.normal, cameraY.xyz), dot(i.normal, cameraZ.xyz));
		float3 eye = vertexMode.z ? -normalize(position) : float3(0.0, 0.0, -1.0);
		float3 reflection = 2.0 * dot(eye, normal) * normal - eye;
		if (vertexMode.w == 1) {
			o.pos = Eye(position * float3(unproject.z, 1.0, 1.0));
		}
		if (vertexMode.y) {
			Lighting(position, normal, i.diffuse.bgra, i.specular.bgra, o.diffuse, o.specular);
		}
		o.uv0 = Coordinates(coordinates.xy, texture0X, texture0Y, texture0Z, i, position, normal, reflection);
		o.uv1 = Coordinates(coordinates.zw, texture1X, texture1Y, texture1Z, i, position, normal, reflection);
	}
	else {
		float x = (i.pos.x - viewport.x) * viewport.z - 1.0;
		float y = 1.0 - (i.pos.y - viewport.y) * viewport.w;
		float w = i.pos.w > 0.0 ? 1.0 / i.pos.w : 1.0;
		o.pos = float4(x * w, y * w, i.pos.z * w, w);
		if (vertexMode.w == 1) {
			// a particle: its rhw is not the distance's, which the depth value gives back
			// (negative: behind the car's camera, where a head can look)
			float off = i.pos.z - vrDepth.x;
			float away = vrDepth.y / (abs(off) < 0.000001 ? -0.000001 : off);
			o.pos = Eye(float3(x * away * unproject.x, y * away * unproject.y, away));
		}
		else if (vertexMode.w == 2) {
			o.pos = Panel(o.pos);
		}
		else if (vertexMode.w == 3) {
			o.pos = World(o.pos);
		}
		else if (vertexMode.w == 5) {
			o.pos.xy = (o.pos.xy / o.pos.w * place.xy + place.zw) * 4.0 * o.pos.w; // well past every edge
		}
		o.uv0 = float3(coordinates.x == 1 ? i.uv1 : i.uv0, 0.0);
		o.uv1 = float3(coordinates.z == 1 ? i.uv1 : i.uv0, 0.0);
	}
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
COMBINED(2) TextureCube cube0 : register(t2, space2);
COMBINED(2) SamplerState cubeSampler0 : register(s2, space2);
COMBINED(3) TextureCube cube1 : register(t3, space2);
COMBINED(3) SamplerState cubeSampler1 : register(s3, space2);

// The numbers are Direct3D 8's (D3DTOP_*, D3DTA_*, D3DCMP_*).
cbuffer Stages : register(b0, space3)
{
	float4 factor;
	int4 colour0; // colour op, arg 1, arg 2, unused
	int4 alpha0;  // alpha op, arg 1, arg 2, unused
	int4 colour1;
	int4 alpha1;
	int4 misc; // alpha test function (0: off), reference, specular add, the stages with a cube map (bits)
};

struct VSOut {
	float4 diffuse : TEXCOORD0;
	float4 specular : TEXCOORD1;
	float3 uv0 : TEXCOORD2;
	float3 uv1 : TEXCOORD3;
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
	// All are sampled whatever the stages do: derivatives need the same flow for every pixel.
	float4 flat0 = texture0.Sample(sampler0, i.uv0.xy);
	float4 flat1 = texture1.Sample(sampler1, i.uv1.xy);
	float4 round0 = cube0.Sample(cubeSampler0, i.uv0);
	float4 round1 = cube1.Sample(cubeSampler1, i.uv1);
	float4 texel0 = (misc.w & 1) ? round0 : flat0;
	float4 texel1 = (misc.w & 2) ? round1 : flat1;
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
