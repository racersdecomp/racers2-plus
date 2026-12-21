// Unit 0x4994e0 - 0x49a370: the game's own DirectShow video renderer (a class derived from the SDK's
// CBaseVideoRenderer, which is in the strmbase code at 0x49b000 and later: its constructor is
// 0x49d070, its destructor 0x49d130, and the 49 slots of its primary vtable at 0x53489c, with the
// IBaseFilter / IAMovieSetup / IQualProp / IQualityControl subobject vtables at 0x534860 /
// 0x53484c / 0x534828 / 0x534814, are the SDK's, with the game's overrides at 0x499a70, 0x499ac0
// and 0x499d30). The class follows the DX8 SDK's texture3d sample (CTextureRenderer) but cuts the
// picture into a grid of small textures, because the display's textures are limited in size.
// 0x4994e0 / 0x4994f0 are the compiler-generated initialiser of this unit's TWOPI (not annotated).
// 0x4999c0 / 0x4999d0 are the SDK's DECLARE_IUNKNOWN AddRef / Release for the IBaseFilter subobject
// (return GetOwner()->AddRef() / Release(), this adjusted by 8: m_pUnknown); 0x49a300 .. 0x49a360
// are the compiler's adjustor thunks (sub [esp+4], N; jmp) into them and into 0x49d220.
//
// The members start at 0x148 (CBaseVideoRenderer is 0x148 in this SDK) and the object is 0x278
// bytes. Each video frame is split into tiles; every tile has a system-memory texture (locked and
// filled with the converted pixels) and a default-pool texture that UpdateTexture copies it into
// and that is drawn as a screen-space quad.
#include "Game Code/Movies/DirectShow Renderer.h"

#include "Engine/Direct3D/D3D Renderer Setup.h"
#include "Engine/Render/Models.h"

#include <stdlib.h>
#include "Game Code/Front End/Lego Cheats.h"
#include "Engine/Windows/Window Setup.h"

#pragma comment(lib, "ole32.lib")

#include "Engine/Direct3D/D3D Renderer Setup.h"
#include "platform/Platform.h"

// GUIDs from strmiids.lib referenced by this unit:
// GLOBAL: LEGORACERS2 0x534c88
// FORMAT_VideoInfo

// GLOBAL: LEGORACERS2 0x534cf8
// MEDIATYPE_Video

// GLOBAL: LEGORACERS2 0x534ce8
// MEDIASUBTYPE_RGB24

// The strmiids GUIDs (IID_IGraphBuilder 0x534b68, CLSID_FilterGraph
// 0x534cc8, IID_IBaseFilter 0x534bf8, CLSID_MPEG1Splitter 0x534cb8, CLSID_DSoundRender 0x534ca8) cannot be
// defined here (strmiids.obj is one object: LNK2005), so they are annotated declarations.
// GLOBAL: LEGORACERS2 0x534b68
extern "C" const GUID IID_IGraphBuilder;
// GLOBAL: LEGORACERS2 0x534cc8
extern "C" const GUID CLSID_FilterGraph;
// GLOBAL: LEGORACERS2 0x534bf8
extern "C" const GUID IID_IBaseFilter;
// GLOBAL: LEGORACERS2 0x534cb8
extern "C" const GUID CLSID_MPEG1Splitter;
// GLOBAL: LEGORACERS2 0x534ca8
extern "C" const GUID CLSID_DSoundRender;
// The renderer's class id, as in the DirectX SDK's texture-renderer sample (UNSURE-NAME: the sample's name).
// Its __uuidof data and the two interface ids below are the compiler's uuid COMDATs in .data (0x549698
// IMediaEvent, 0x5496a8 IMediaControl, 0x549770 this one), placed with the unit's strings.
struct __declspec(uuid("{71771540-2017-11cf-ae26-0020afd79767}")) CLSID_TextureRenderer;
#ifdef __MINGW32__ // PORT: mingw's __uuidof needs the ids declared this way
__CRT_UUID_DECL(CLSID_TextureRenderer, 0x71771540, 0x2017, 0x11cf, 0xae, 0x26, 0x00, 0x20, 0xaf, 0xd7, 0x97, 0x67)
__CRT_UUID_DECL(IMediaEvent, 0x56a868b6, 0x0ad4, 0x11ce, 0xb0, 0x3a, 0x00, 0x20, 0xaf, 0x0b, 0xa7, 0x70)
#endif

// GLOBAL: LEGORACERS2 0x549698
// _GUID_56a868b6_0ad4_11ce_b03a_0020af0ba770

// GLOBAL: LEGORACERS2 0x5496a8
// _GUID_56a868b1_0ad4_11ce_b03a_0020af0ba770

// GLOBAL: LEGORACERS2 0x549770
// _GUID_71771540_2017_11cf_ae26_0020afd79767

// The Direct3D device (0x58b8f0).


// Plays the movie file p_file in a filter graph of its own (MPEG splitter -> the game's audio and
// video renderers) and returns when it ends; with p_skippable (or the cheat command-line switch)
// Escape ends it early.
// FUNCTION: LEGORACERS2 0x499500
int PlayMovieFile(const char* p_file, int p_skippable)
{
	// NULL-initialised in the original's store order; pin has no initialiser (only Next() writes it)
	IPin* splitterIn = NULL;
	IPin* rendererIn = NULL;
	IPin* audioIn = NULL;
	IPin* sourceOut = NULL;
	IPin* splitterAudio = NULL;
	IPin* splitterVideo = NULL;
	IBaseFilter* audioRenderer = NULL;
	IBaseFilter* splitter = NULL;
	IGraphBuilder* graph = NULL;
	IMediaControl* control = NULL;
	IMediaEvent* events = NULL;
	IBaseFilter* source;
	IEnumPins* enumPins;
	IPin* pin;
	PIN_INFO pinInfo;
	HRESULT hr;
	WCHAR wideName[0x104];

	MultiByteToWideChar(0, 0, p_file, -1, wideName, 0x104);

	if (HasCommandLineSwitch(g_cheatSwitch)) {
		p_skippable = 1;
	}

	if (CoCreateInstance(CLSID_FilterGraph, NULL, CLSCTX_INPROC_SERVER, IID_IGraphBuilder, (void**) &graph) == 0) {
		if (CoCreateInstance(CLSID_MPEG1Splitter, NULL, CLSCTX_INPROC_SERVER, IID_IBaseFilter, (void**) &splitter) == 0) {
			if (CoCreateInstance(CLSID_DSoundRender, NULL, CLSCTX_INPROC_SERVER, IID_IBaseFilter, (void**) &audioRenderer) == 0) {
				if (graph->AddFilter(splitter, L"MPEGSPLITTER") == 0) {
					// STRING: LEGORACERS2 0x54972c
					if (graph->AddFilter(audioRenderer, L"ATDAUDIORENDERER") == 0) {
						cMovieRenderer* renderer = new cMovieRenderer(NULL, &hr);
						IBaseFilter* rendererFilter = renderer;

						// STRING: LEGORACERS2 0x549704
						if (graph->AddFilter(rendererFilter, L"ATDTEXTURERENDERER") == 0) {
							if (graph->AddSourceFilter(wideName, L"SOURCE", &source) == 0) {
								// the audio renderer's input pin, found by its name
								audioRenderer->EnumPins(&enumPins);
								while (enumPins->Next(1, &pin, NULL) == 0) {
									pin->QueryPinInfo(&pinInfo);
									pin->Release();
									if (pinInfo.dir == PINDIR_INPUT) {
										break;
									}
								}
								enumPins->Release();

								hr = splitter->FindPin(L"Input", &splitterIn);
								hr = rendererFilter->FindPin(L"In", &rendererIn);
								hr = audioRenderer->FindPin(pinInfo.achName, &audioIn);
								hr = source->FindPin(L"Output", &sourceOut);
								hr = graph->Connect(sourceOut, splitterIn);
								// STRING: LEGORACERS2 0x5496c4
								hr = splitter->FindPin(L"Audio", &splitterAudio);
								hr = splitter->FindPin(L"Video", &splitterVideo);
								hr = graph->Connect(splitterAudio, audioIn);
								hr = graph->Connect(splitterVideo, rendererIn);

								if (graph->QueryInterface(__uuidof(IMediaControl), (void**) &control) == 0) {
									if (graph->QueryInterface(__uuidof(IMediaEvent), (void**) &events) == 0) {
										renderer->CopyFrame();
										control->Run();
										Platform::KeyHit(Platform::eKey_Escape);

										if (renderer->IsPlaying(events) == 1) {
											do {
												Platform::Delay(100);
												if (p_skippable == 1 && Platform::KeyHit(Platform::eKey_Escape)) {
													break;
												}
											} while (renderer->IsPlaying(events) == 1);
										}

										control->Stop();
										events->Release();
									}

									control->Release();
								}

								if (sourceOut != NULL) {
									sourceOut->Release();
								}

								if (rendererIn != NULL) {
									rendererIn->Release();
								}

								if (audioIn != NULL) {
									audioIn->Release();
								}

								if (splitterVideo != NULL) {
									splitterVideo->Release();
								}

								if (splitterAudio != NULL) {
									splitterAudio->Release();
								}

								if (splitterIn != NULL) {
									splitterIn->Release();
								}

								graph->RemoveFilter(source);
								source->Release();
							}

							graph->RemoveFilter(rendererFilter);
						}

						graph->RemoveFilter(audioRenderer);
					}

					graph->RemoveFilter(splitter);
				}

				audioRenderer->Release();
			}

			splitter->Release();
		}

		graph->Release();
	}

	return 1;
}
// FUNCTION: LEGORACERS2 0x499920
cMovieRenderer::cMovieRenderer(LPUNKNOWN p_unknown, HRESULT* p_result)
	: CBaseVideoRenderer(__uuidof(CLSID_TextureRenderer), NULL, p_unknown, p_result), m_numTextures(0)
{
	for (int i = 0; i < 8; i++) {
		m_SysTextures[i] = NULL;
		m_Textures[i] = NULL;
	}

	*p_result = 0;
}

// SYNTHETIC: LEGORACERS2 0x4999e0
// cMovieRenderer::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x499a00
cMovieRenderer::~cMovieRenderer()
{
	for (int i = m_numTextures - 1; i >= 0; i--) {
		if (m_Textures[i] != NULL) {
			m_Textures[i]->Release();
		}

		if (m_SysTextures[i] != NULL) {
			m_SysTextures[i]->Release();
		}
	}
}

// CheckMediaType-like (0 = RGB24 video, 1 = refuse); `this` is unused.
// FUNCTION: LEGORACERS2 0x499a70
HRESULT cMovieRenderer::CheckMediaType(const CMediaType* p_type)
{
	HRESULT result = 1;

	if (p_type->formattype == FORMAT_VideoInfo) {
		if (p_type->majortype == MEDIATYPE_Video) {
			if (p_type->subtype == MEDIASUBTYPE_RGB24) {
				result = 0;
			}
		}
	}
	return result;
}

// Picks the texture format and builds the tile grid for the video's size.
// FUNCTION: LEGORACERS2 0x499ac0
HRESULT cMovieRenderer::SetMediaType(const CMediaType* p_type)
{
	VIDEOINFO* info = (VIDEOINFO*) p_type->pbFormat;
	IDirect3DDevice8* device = g_display.m_pDevice;
	int i = 0;

	m_Ready = 0;

	switch (info->bmiHeader.biBitCount) {
	case 0x18:
		m_BytesPerPixel = 3;
		break;
	case 0x20:
		m_BytesPerPixel = 4;
		break;
	default:
		return 0;
	}

	int formats[7];
	formats[0] = D3DFMT_X8R8G8B8;
	formats[1] = D3DFMT_A8R8G8B8;
	formats[2] = D3DFMT_R5G6B5;
	formats[3] = D3DFMT_X1R5G5B5;
	formats[4] = D3DFMT_A1R5G5B5;
	formats[5] = D3DFMT_A4R4G4B4;
	formats[6] = D3DFMT_X4R4G4B4;

	int* candidate = formats;
	for (; i < 7; i++, candidate++) {
		if (g_display.IsTextureFormatSupported((D3DFORMAT) *candidate) == 1) {
			m_Format = (D3DFORMAT) formats[i];
			break;
		}
	}

	if (i == 7) {
		return 0;
	}

	m_FormatInfo.SetFormat(m_Format);
	m_Width = info->bmiHeader.biWidth;
	m_Height = abs(info->bmiHeader.biHeight);
	m_TileWidth = m_Width;
	m_Pitch = (m_BytesPerPixel * m_Width + 3) & ~3;
	m_TileHeight = m_Height;
	g_display.ClampTextureSize(&m_TileWidth, &m_TileHeight, 0);

	m_Rows = 0;
	m_Cols = 0;
	if (m_Width > 0) {
		int x = 0;
		do {
			m_Cols++;
			x += m_TileWidth;
		} while (x < m_Width);
	}

	if (m_Height > 0) {
		int y = 0;
		do {
			m_Rows++;
			y += m_TileHeight;
		} while (y < m_Height);
	}

	m_numTextures = m_Rows * m_Cols;

	for (int n = 0; n < m_numTextures; n++) {
		device->CreateTexture(m_TileWidth, m_TileHeight, 1, 0, m_Format, D3DPOOL_SYSTEMMEM, &m_SysTextures[n]);
		device->CreateTexture(m_TileWidth, m_TileHeight, 1, 0, m_Format, D3DPOOL_DEFAULT, &m_Textures[n]);
	}

	IDirect3DSurface8* surface = NULL;
	device->GetBackBuffer(0, D3DBACKBUFFER_TYPE_MONO, &surface);
	surface->GetDesc(&m_Desc);
	surface->Release();

	cBGRA specular(0, 0, 0, 0);

	for (int v = 0; v < 4; v++) {
		m_Vertices[v].m_Z = 0.5f;
		m_Vertices[v].m_Rhw = 2.0f;
		m_Vertices[v].m_Diffuse = 0xffffffff;
		m_Vertices[v].m_Specular = specular;
	}

	m_Ready = 1;
	return 0;
}

// A new frame: converts it into the system textures, draws the tiles and copies the system textures
// to the default-pool ones.
// FUNCTION: LEGORACERS2 0x499d30
HRESULT cMovieRenderer::DoRenderSample(IMediaSample* p_sample)
{
	IDirect3DTexture8** sysTextures = m_SysTextures;

	if (m_SysTextures[0] != NULL) {
		int bytesPerPixel = m_BytesPerPixel;
		cTextureEntrySub info = m_FormatInfo;
		IDirect3DDevice8* device = g_display.m_pDevice;
		unsigned char* source;
		D3DLOCKED_RECT locked;

		p_sample->GetPointer(&source);

		int index;
		int row;
		int height;
		int col;
		int width;

		for (row = 0, index = 0; row < m_Rows; row++) {
			for (col = 0; col < m_Cols; col++, index++) {
				if (m_SysTextures[index]->LockRect(0, &locked, NULL, 0) != 0) {
					return E_FAIL;
				}

				unsigned char* src =
					source + (m_Width * m_TileHeight * row + m_TileWidth * col) * m_BytesPerPixel;
				unsigned char* dst = (unsigned char*) locked.pBits;

				width = m_Width - m_TileWidth * col < m_TileWidth ? m_Width - m_TileWidth * col : m_TileWidth;

				height = m_Height - m_TileHeight * row;
				if (!(height < m_TileHeight)) {
					height = m_TileHeight;
				}

				int srcPad = m_Pitch - m_BytesPerPixel * width;
				int dstPad = locked.Pitch - info.m_Bytes * width;

				// The two pixel loops are hand-written assembly in the original (it saves and
				// reloads `this` around them and keeps every operand in memory).
				if (m_BytesPerPixel >= 3) {
					if (info.m_Bytes == 4) {
						width--;
						srcPad += m_BytesPerPixel;
						dstPad += info.m_Bytes;

						// the last pixel of a row is read as 3 bytes so that nothing past the
						// end of the sample is touched
						__asm {
							mov esi, src
							mov edi, dst
							mov ebx, bytesPerPixel
							mov edx, height
							mov ecx, width
						copy32:
							mov eax, [esi]
							add esi, ebx
							mov [edi], eax
							add edi, 4
							dec ecx
							jnz copy32
							mov al, [esi + 2]
							mov ecx, width
							shl eax, 16
							mov ax, [esi]
							add esi, srcPad
							mov [edi], eax
							add edi, dstPad
							dec edx
							jnz copy32
						}
					}
					else if (info.m_Bytes == 2) {
						__asm {
							mov esi, src
							mov edi, dst
							mov edx, width
						copy16:
							movzx ebx, byte ptr [esi]
							mov cl, info.m_bBits
							shr ebx, cl
							mov cl, info.m_bShift
							movzx eax, byte ptr [esi + 1]
							shl ebx, cl
							mov cl, info.m_GBits
							shr eax, cl
							mov cl, info.m_GShift
							shl eax, cl
							or ebx, eax
							movzx eax, byte ptr [esi + 2]
							mov cl, info.m_RBits
							add esi, bytesPerPixel
							shr eax, cl
							mov cl, info.m_RShift
							shl eax, cl
							or ebx, eax
							mov [edi], bx
							add edi, 2
							dec edx
							jnz copy16
							mov edx, width
							add esi, srcPad
							add edi, dstPad
							dec height
							jnz copy16
						}
					}
				}

				if (m_SysTextures[index]->UnlockRect(0) != 0) {
					return E_FAIL;
				}
			}
		}

		if (device->BeginScene() == 0) {
			g_display.SetZBuffer(0);
			g_display.SetTransparency(tNotTransparent);

			g_display.SetRenderState(D3DRS_ALPHATESTENABLE, 0);

			g_display.m_StreamSource = 0;
			if (g_display.m_VertexShader != (D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1)) {
				g_display.m_VertexShader = (D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1);
				g_display.m_pDevice->SetVertexShader((D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1));
			}

			float scaleX = (float) (int) m_Desc.Width / (float) m_Width;
			float scaleY = (float) (int) m_Desc.Height / (float) m_Height;
			float top = 0.0f;

			for (row = 0; row < m_Rows; row++) {
				float left = 0.0f;
				int tileHeight = m_TileHeight;
				bytesPerPixel = m_Rows - row - 1;
				height = m_Height - bytesPerPixel * tileHeight;
				float vFraction;

				if (height < tileHeight) {
					vFraction = (float) height / (float) tileHeight;
				}
				else {
					vFraction = 1.0f;
				}

				float quadHeight = (float) tileHeight * vFraction;
				quadHeight *= scaleY;

				int base = (m_Rows - row - 1) * m_Cols;

				for (int tileCol = 0; tileCol < m_Cols; tileCol++) {
					int tileWidth = m_TileWidth;
					width = m_Width - tileWidth * tileCol;
					float uFraction;

					if (width < tileWidth) {
						uFraction = (float) width / (float) tileWidth;
					}
					else {
						uFraction = 1.0f;
					}

					float right = (float) tileWidth * uFraction * scaleX + left;
					float bottom = quadHeight + top;

					m_Vertices[2].m_X = left;
					m_Vertices[0].m_X = left;
					m_Vertices[1].m_Y = top;
					m_Vertices[0].m_Y = top;
					m_Vertices[3].m_Y = bottom;
					m_Vertices[2].m_Y = bottom;
					m_Vertices[2].m_Tu = 0.0f;
					m_Vertices[0].m_Tu = 0.0f;
					m_Vertices[1].m_Tv = vFraction;
					m_Vertices[3].m_X = right;
					m_Vertices[1].m_X = right;
					m_Vertices[0].m_Tv = vFraction;
					m_Vertices[3].m_Tv = 0.0f;
					m_Vertices[3].m_Tu = uFraction;
					m_Vertices[1].m_Tu = uFraction;
					m_Vertices[2].m_Tv = 0.0f;

					device->SetTexture(0, m_Textures[base + tileCol]);
					device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, m_Vertices, sizeof(sMovieVertex));

					left += (float) tileWidth * uFraction * scaleX;
				}

				top = quadHeight + top;
			}

			device->SetTexture(0, NULL);
		}

		device->EndScene();
		gpRenderer->DisplayBackSurface();

		for (int n = 0; n < m_numTextures; n++) {
			device->UpdateTexture(sysTextures[n], sysTextures[n + 8]);
		}
	}

	return 0;
}

// Polls the filter graph's event queue: true unless the event is EC_COMPLETE (the compiler keeps the
// code in the parameter's slot).
// FUNCTION: LEGORACERS2 0x49a1e0
int cMovieRenderer::IsPlaying(IMediaEvent* p_events)
{
	LONG_PTR param2;
	LONG_PTR param1;

	long code;
	p_events->GetEvent(&code, &param1, &param2, 0);
	return 1 != code;
}

// Hand-written fill (see D3D Renderer Setup.cpp): the original has the sequence with the destination in a
// spilled local, which a macro reproduces.
#define ZERO_MEMORY(p_dst, p_size, p_label)                                                       \
	{                                                                                              \
		__asm mov edx, p_size __asm mov eax, 0 __asm mov ecx, edx __asm mov edi, p_dst             \
		__asm shr ecx, 2 __asm jecxz p_label##_bytes __asm rep stosd __asm p_label##_bytes:        \
		__asm mov ecx, edx __asm and ecx, 3 __asm je p_label##_done __asm rep stosb                \
		__asm p_label##_done:                                                                      \
	}

// Clears every video texture to black and uploads it.
// FUNCTION: LEGORACERS2 0x49a210
void cMovieRenderer::CopyFrame()
{
	IDirect3DTexture8** tex = m_SysTextures;
	int index;
	int rowBytes;
	int row;
	char* dst;
	D3DLOCKED_RECT locked;

	if (m_SysTextures[0] != 0) {
		index = 0;
		rowBytes = m_FormatInfo.m_Bytes * m_TileWidth;
		for (; index < m_numTextures; index++, tex++) {
			if ((*tex)->LockRect(0, &locked, 0, 0) != 0) {
				return;
			}
			dst = (char*) locked.pBits;
			for (row = 0; row < m_TileHeight; row++) {
				ZERO_MEMORY(dst, rowBytes, row_clear);
				dst += locked.Pitch;
			}
			if ((*tex)->UnlockRect(0) != 0) {
				return;
			}
			g_display.m_pDevice->UpdateTexture(*tex, tex[8]);
		}
	}
}
