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

// Direct3D's long and unsigned long: 32 bits everywhere.
#ifdef __LP64__
typedef int Long;
typedef unsigned int ULong;
#else
typedef long Long;
typedef unsigned long ULong;
#endif

typedef Long Result; // 0 is success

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
	ULong X;
	ULong Y;
	ULong Width;
	ULong Height;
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
	ULong Usage;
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
	ULong Flags;
	unsigned int FullScreen_RefreshRateInHz;
	unsigned int FullScreen_PresentationInterval;
};

struct AdapterIdentifier {
	char Driver[512];
	char Description[512];
	long long DriverVersion;
	ULong VendorId;
	ULong DeviceId;
	ULong SubSysId;
	ULong Revision;
	unsigned char DeviceIdentifier[16];
	ULong WHQLLevel;
};

struct Caps {
	gfx::DeviceType DeviceType;
	unsigned int AdapterOrdinal;
	ULong Caps1; // D3DCAPS8's "Caps"
	ULong Caps2;
	ULong Caps3;
	ULong PresentationIntervals;
	ULong CursorCaps;
	ULong DevCaps;
	ULong PrimitiveMiscCaps;
	ULong RasterCaps;
	ULong ZCmpCaps;
	ULong SrcBlendCaps;
	ULong DestBlendCaps;
	ULong AlphaCmpCaps;
	ULong ShadeCaps;
	ULong TextureCaps;
	ULong TextureFilterCaps;
	ULong CubeTextureFilterCaps;
	ULong VolumeTextureFilterCaps;
	ULong TextureAddressCaps;
	ULong VolumeTextureAddressCaps;
	ULong LineCaps;
	ULong MaxTextureWidth, MaxTextureHeight;
	ULong MaxVolumeExtent;
	ULong MaxTextureRepeat;
	ULong MaxTextureAspectRatio;
	ULong MaxAnisotropy;
	float MaxVertexW;
	float GuardBandLeft;
	float GuardBandTop;
	float GuardBandRight;
	float GuardBandBottom;
	float ExtentsAdjust;
	ULong StencilCaps;
	ULong FVFCaps;
	ULong TextureOpCaps;
	ULong MaxTextureBlendStages;
	ULong MaxSimultaneousTextures;
	ULong VertexProcessingCaps;
	ULong MaxActiveLights;
	ULong MaxUserClipPlanes;
	ULong MaxVertexBlendMatrices;
	ULong MaxVertexBlendMatrixIndex;
	float MaxPointSize;
	ULong MaxPrimitiveCount;
	ULong MaxVertexIndex;
	ULong MaxStreams;
	ULong MaxStreamStride;
	ULong VertexShaderVersion;
	ULong MaxVertexShaderConst;
	ULong PixelShaderVersion;
	float MaxPixelShaderValue;
};

#pragma pack(pop)
} // namespace gfx

#endif // GFX_TYPES_H
