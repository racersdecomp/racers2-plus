#ifndef GFX_TYPES_H
#define GFX_TYPES_H

// The data gfx::Device takes and gives. Our own definitions, no Direct3D header: the structures have the layout of
// Direct3D 8's (gfx/DeviceD3D8.cpp checks it and casts), and the numbers are Direct3D 8's (gfx/D3D8Names.h).

namespace gfx
{
// The enumerations only carry the numbers: their named values are in gfx/D3D8Names.h. The last value keeps every
// 32-bit number (FOURCC formats) in their range.
enum CubeFace { c_cubeFaceForce = 0x7fffffff };
enum DeviceType { c_deviceTypeForce = 0x7fffffff };
enum Format { c_formatForce = 0x7fffffff };
enum LightType { c_lightTypeForce = 0x7fffffff };
enum MultiSampleType { c_multiSampleForce = 0x7fffffff };
enum Pool { c_poolForce = 0x7fffffff };
enum PrimitiveType { c_primitiveTypeForce = 0x7fffffff };
enum RenderState { c_renderStateForce = 0x7fffffff };
enum ResourceType { c_resourceTypeForce = 0x7fffffff };
enum StageState { c_stageStateForce = 0x7fffffff };
enum SwapEffect { c_swapEffectForce = 0x7fffffff };
enum TransformState { c_transformStateForce = 0x7fffffff };

typedef long Result; // 0 is success

#pragma pack(push, 4)

struct ColourValue {
	float r, g, b, a;
};

struct Vector3 {
	float x, y, z;
};

struct Matrix {
	union {
		struct {
			float _11, _12, _13, _14;
			float _21, _22, _23, _24;
			float _31, _32, _33, _34;
			float _41, _42, _43, _44;
		};
		float m[4][4];
	};
};

struct Light {
	LightType Type;
	ColourValue Diffuse;
	ColourValue Specular;
	ColourValue Ambient;
	Vector3 Position;
	Vector3 Direction;
	float Range;
	float Falloff;
	float Attenuation0;
	float Attenuation1;
	float Attenuation2;
	float Theta;
	float Phi;
};

struct Material {
	ColourValue Diffuse;
	ColourValue Ambient;
	ColourValue Specular;
	ColourValue Emissive;
	float Power;
};

struct Viewport {
	unsigned long X;
	unsigned long Y;
	unsigned long Width;
	unsigned long Height;
	float MinZ;
	float MaxZ;
};

struct DisplayMode {
	unsigned int Width;
	unsigned int Height;
	unsigned int RefreshRate;
	gfx::Format Format;
};

struct LockedRect {
	int Pitch;
	void* pBits;
};

struct SurfaceDesc {
	gfx::Format Format;
	ResourceType Type;
	unsigned long Usage;
	gfx::Pool Pool;
	unsigned int Size;
	gfx::MultiSampleType MultiSampleType;
	unsigned int Width;
	unsigned int Height;
};

struct PresentParams {
	unsigned int BackBufferWidth;
	unsigned int BackBufferHeight;
	Format BackBufferFormat;
	unsigned int BackBufferCount;
	gfx::MultiSampleType MultiSampleType;
	gfx::SwapEffect SwapEffect;
	void* hDeviceWindow;
	int Windowed;
	int EnableAutoDepthStencil;
	Format AutoDepthStencilFormat;
	unsigned long Flags;
	unsigned int FullScreen_RefreshRateInHz;
	unsigned int FullScreen_PresentationInterval;
};

struct AdapterIdentifier {
	char Driver[512];
	char Description[512];
	long long DriverVersion;
	unsigned long VendorId;
	unsigned long DeviceId;
	unsigned long SubSysId;
	unsigned long Revision;
	unsigned char DeviceIdentifier[16];
	unsigned long WHQLLevel;
};

struct Caps {
	gfx::DeviceType DeviceType;
	unsigned int AdapterOrdinal;
	unsigned long Caps1; // D3DCAPS8's "Caps"
	unsigned long Caps2;
	unsigned long Caps3;
	unsigned long PresentationIntervals;
	unsigned long CursorCaps;
	unsigned long DevCaps;
	unsigned long PrimitiveMiscCaps;
	unsigned long RasterCaps;
	unsigned long ZCmpCaps;
	unsigned long SrcBlendCaps;
	unsigned long DestBlendCaps;
	unsigned long AlphaCmpCaps;
	unsigned long ShadeCaps;
	unsigned long TextureCaps;
	unsigned long TextureFilterCaps;
	unsigned long CubeTextureFilterCaps;
	unsigned long VolumeTextureFilterCaps;
	unsigned long TextureAddressCaps;
	unsigned long VolumeTextureAddressCaps;
	unsigned long LineCaps;
	unsigned long MaxTextureWidth, MaxTextureHeight;
	unsigned long MaxVolumeExtent;
	unsigned long MaxTextureRepeat;
	unsigned long MaxTextureAspectRatio;
	unsigned long MaxAnisotropy;
	float MaxVertexW;
	float GuardBandLeft;
	float GuardBandTop;
	float GuardBandRight;
	float GuardBandBottom;
	float ExtentsAdjust;
	unsigned long StencilCaps;
	unsigned long FVFCaps;
	unsigned long TextureOpCaps;
	unsigned long MaxTextureBlendStages;
	unsigned long MaxSimultaneousTextures;
	unsigned long VertexProcessingCaps;
	unsigned long MaxActiveLights;
	unsigned long MaxUserClipPlanes;
	unsigned long MaxVertexBlendMatrices;
	unsigned long MaxVertexBlendMatrixIndex;
	float MaxPointSize;
	unsigned long MaxPrimitiveCount;
	unsigned long MaxVertexIndex;
	unsigned long MaxStreams;
	unsigned long MaxStreamStride;
	unsigned long VertexShaderVersion;
	unsigned long MaxVertexShaderConst;
	unsigned long PixelShaderVersion;
	float MaxPixelShaderValue;
};

#pragma pack(pop)
} // namespace gfx

#endif // GFX_TYPES_H
