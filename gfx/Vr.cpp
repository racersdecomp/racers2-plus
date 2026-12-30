// PLUS: a headset over OpenXR, with SDL's GPU device. See Vr.h.

#include "gfx/Vr.h"

#include <SDL3/SDL.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "Game Code/Game Control/Plus Settings.h"

#ifdef _WIN32
#include <windows.h>
#include <stdio.h>
#endif

int HasCommandLineSwitch(const char* p_switch); // Window Setup.h

#if defined(_WIN32) && defined(__has_include)
#if __has_include(<openxr/openxr.h>)
#define LR2_OPENXR
#include <openxr/openxr.h>
#include <SDL3/SDL_openxr.h>
#endif
#endif

namespace Vr
{
namespace
{

#ifdef _WIN32
// SteamVR's own loader, where it is installed: the game ships none. -> 0: there is none.
int RuntimeLoader(char* p_path, unsigned int p_size)
{
	HKEY key;
	if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Khronos\\OpenXR\\1", 0, KEY_QUERY_VALUE | KEY_WOW64_64KEY, &key)) {
		return 0;
	}
	char runtime[MAX_PATH] = "";
	DWORD size = sizeof(runtime) - 1;
	RegQueryValueExA(key, "ActiveRuntime", NULL, NULL, (BYTE*) runtime, &size);
	RegCloseKey(key);
	char* end = strrchr(runtime, '\\');
	if (!end) {
		return 0;
	}
	*end = 0;
	snprintf(p_path, p_size, "%s\\bin\\win64\\openxr_loader.dll", runtime);
	return GetFileAttributesA(p_path) != INVALID_FILE_ATTRIBUTES;
}

#endif

int s_seated;

// The chase camera stays as the game has it, the head where it is. A car is a toy seen from a chair; from its own seat it
// is of a size to sit in.
float Unit()
{
	const char* scale = getenv(s_seated ? "LR2_VR_SEAT_SCALE" : "LR2_VR_SCALE");
	float unit = scale ? (float) atof(scale) : 0.0f;
	return unit > 0.0f ? unit : s_seated ? 2.0f : 6.0f;
}

// p_x, p_y, p_z, p_q: the eye's place (metres) and turn as OpenXR has them (y up, -z ahead); p_tan: left, right, up, down.
void Eye(sEye& p_eye, const float* p_at, const float* p_q, const float* p_tan, float p_unit)
{
	const float x = p_q[0], y = p_q[1], z = p_q[2], w = p_q[3];
	const float right[3] = {1 - 2 * (y * y + z * z), 2 * (x * y + w * z), 2 * (x * z - w * y)};
	const float up[3] = {2 * (x * y - w * z), 1 - 2 * (x * x + z * z), 2 * (y * z + w * x)};
	const float back[3] = {2 * (x * z + w * y), 2 * (y * z - w * x), 1 - 2 * (x * x + y * y)};
	// The eye's right, up and ahead as sums over the game's (x, y, z, 1), whose z is ahead.
	float across[4] = {right[0], right[1], -right[2], 0};
	float above[4] = {up[0], up[1], -up[2], 0};
	float ahead[4] = {-back[0], -back[1], back[2], 0};
	for (int i = 0; i < 3; i++) {
		across[3] -= right[i] * p_at[i] * p_unit;
		above[3] -= up[i] * p_at[i] * p_unit;
		ahead[3] += back[i] * p_at[i] * p_unit;
	}
	const float wide = p_tan[1] - p_tan[0], high = p_tan[2] - p_tan[3];
	for (int i = 0; i < 4; i++) {
		p_eye.m_x[i] = (2 * across[i] - (p_tan[1] + p_tan[0]) * ahead[i]) / wide;
		p_eye.m_y[i] = (2 * above[i] - (p_tan[2] + p_tan[3]) * ahead[i]) / high;
		p_eye.m_w[i] = ahead[i];
	}
}

void FakeFrame(sFrame* p_frame)
{
	const float turn = (float) atof(getenv("LR2_VR_FAKE")) * 3.14159265f / 180.0f;
	const float q[4] = {0, (float) sin(turn / 2), 0, (float) cos(turn / 2)};
	const float tans[4] = {-1.0f, 1.0f, 1.0f, -1.0f};
	p_frame->m_width = p_frame->m_height = 640;
	p_frame->m_unit = Unit();
	for (int i = 0; i < 2; i++) {
		const float side = i ? 0.032f : -0.032f;
		const float at[3] = {side * (float) cos(turn), 0, -side * (float) sin(turn)};
		Eye(p_frame->m_eyes[i], at, q, tans, p_frame->m_unit);
	}
}

#ifdef LR2_OPENXR

#define LR2_XR_FUNCTIONS(F)                                                                                            \
	F(xrPollEvent) F(xrBeginSession) F(xrEndSession) F(xrWaitFrame) F(xrBeginFrame) F(xrEndFrame) F(xrLocateViews)    \
	F(xrEnumerateViewConfigurationViews) F(xrCreateReferenceSpace) F(xrDestroySpace) F(xrDestroySession)              \
	F(xrAcquireSwapchainImage) F(xrWaitSwapchainImage) F(xrReleaseSwapchainImage)
#define LR2_DECLARE(name) PFN_##name s_##name;
LR2_XR_FUNCTIONS(LR2_DECLARE)

XrInstance s_instance;
XrSystemId s_system;
XrSession s_session;
XrSpace s_space;
int s_running;
int s_begun; // a frame is open
XrFrameState s_state;
XrView s_views[2];
XrCompositionLayerProjectionView s_layerViews[2];
int s_drawn;

struct sChain {
	XrSwapchain m_chain;
	SDL_GPUTexture** m_images;
	unsigned int m_width, m_height;
} s_chains[2];
SDL_GPUTextureFormat s_format;

int Failed(const char* p_what, XrResult p_result)
{
	SDL_Log("vr: %s failed (%d)", p_what, (int) p_result);
	return 0;
}

int CreateChains(SDL_GPUDevice* p_gpu)
{
	XrViewConfigurationView sizes[2] = {{XR_TYPE_VIEW_CONFIGURATION_VIEW}, {XR_TYPE_VIEW_CONFIGURATION_VIEW}};
	Uint32 count = 0;
	XrResult result = s_xrEnumerateViewConfigurationViews(
		s_instance, s_system, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, 2, &count, sizes);
	if (XR_FAILED(result) || count != 2) {
		return Failed("the views", result);
	}
	int formats = 0;
	SDL_GPUTextureFormat* list = SDL_GetGPUXRSwapchainFormats(p_gpu, s_session, &formats);
	if (!list || formats <= 0) {
		return Failed("the image formats", XR_ERROR_RUNTIME_FAILURE);
	}
	// The game's bytes are gamma coded, so an sRGB image takes them as they are.
	s_format = list[0];
	for (int i = 0; i < formats; i++) {
		if (list[i] == SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM_SRGB) {
			s_format = list[i];
		}
	}
	SDL_free(list);
	for (int i = 0; i < 2; i++) {
		XrSwapchainCreateInfo info = {XR_TYPE_SWAPCHAIN_CREATE_INFO};
		info.usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT | XR_SWAPCHAIN_USAGE_SAMPLED_BIT;
		info.sampleCount = info.faceCount = info.arraySize = info.mipCount = 1;
		info.width = s_chains[i].m_width = sizes[i].recommendedImageRectWidth;
		info.height = s_chains[i].m_height = sizes[i].recommendedImageRectHeight;
		result = SDL_CreateGPUXRSwapchain(
			p_gpu, s_session, &info, s_format, &s_chains[i].m_chain, &s_chains[i].m_images);
		if (XR_FAILED(result)) {
			return Failed("an eye's images", result);
		}
	}
	SDL_Log("vr: eyes of %u x %u, format %d", s_chains[0].m_width, s_chains[0].m_height, (int) s_format);
	return 1;
}

void Events(SDL_GPUDevice* p_gpu)
{
	XrEventDataBuffer event = {XR_TYPE_EVENT_DATA_BUFFER};
	while (s_xrPollEvent(s_instance, &event) == XR_SUCCESS) {
		if (event.type == XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED) {
			const XrSessionState state = ((XrEventDataSessionStateChanged*) &event)->state;
			if (state == XR_SESSION_STATE_READY) {
				XrSessionBeginInfo begin = {XR_TYPE_SESSION_BEGIN_INFO};
				begin.primaryViewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
				if (XR_SUCCEEDED(s_xrBeginSession(s_session, &begin))) {
					s_running = s_chains[0].m_chain || CreateChains(p_gpu);
				}
			}
			else if (state == XR_SESSION_STATE_STOPPING) {
				s_xrEndSession(s_session);
				s_running = 0;
			}
			else if (state == XR_SESSION_STATE_EXITING || state == XR_SESSION_STATE_LOSS_PENDING) {
				s_running = 0;
			}
		}
		event.type = XR_TYPE_EVENT_DATA_BUFFER;
		event.next = 0;
	}
}

SDL_GPUDevice* OpenDevice(unsigned int p_formats, bool p_debug)
{
	char loader[MAX_PATH];
	if (GetFileAttributesA("openxr_loader.dll") == INVALID_FILE_ATTRIBUTES && RuntimeLoader(loader, sizeof(loader))) {
		SDL_SetHint(SDL_HINT_OPENXR_LIBRARY, loader);
	}
	SDL_PropertiesID props = SDL_CreateProperties();
	SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_SPIRV_BOOLEAN,
		(p_formats & SDL_GPU_SHADERFORMAT_SPIRV) != 0);
	SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_DXIL_BOOLEAN,
		(p_formats & SDL_GPU_SHADERFORMAT_DXIL) != 0);
	SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_DEBUGMODE_BOOLEAN, p_debug);
	SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_XR_ENABLE_BOOLEAN, true);
	SDL_SetPointerProperty(props, SDL_PROP_GPU_DEVICE_CREATE_XR_INSTANCE_POINTER, &s_instance);
	SDL_SetPointerProperty(props, SDL_PROP_GPU_DEVICE_CREATE_XR_SYSTEM_ID_POINTER, &s_system);
	SDL_SetStringProperty(props, SDL_PROP_GPU_DEVICE_CREATE_XR_APPLICATION_NAME_STRING, "LEGO Racers 2 Plus");
	SDL_GPUDevice* gpu = SDL_CreateGPUDeviceWithProperties(props);
	SDL_DestroyProperties(props);
	if (!gpu) {
		SDL_Log("vr: no device for a headset: %s", SDL_GetError());
		return 0;
	}
	PFN_xrGetInstanceProcAddr get = (PFN_xrGetInstanceProcAddr) SDL_OpenXR_GetXrGetInstanceProcAddr();
	int found = get != 0;
#define LR2_LOAD(name) found = found && XR_SUCCEEDED(get(s_instance, #name, (PFN_xrVoidFunction*) &s_##name));
	LR2_XR_FUNCTIONS(LR2_LOAD)
	XrSessionCreateInfo session = {XR_TYPE_SESSION_CREATE_INFO};
	XrReferenceSpaceCreateInfo space = {XR_TYPE_REFERENCE_SPACE_CREATE_INFO};
	space.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_LOCAL;
	space.poseInReferenceSpace.orientation.w = 1.0f;
	XrResult result = XR_ERROR_RUNTIME_FAILURE;
	if (found) {
		result = SDL_CreateGPUXRSession(gpu, &session, &s_session);
	}
	if (XR_SUCCEEDED(result)) {
		result = s_xrCreateReferenceSpace(s_session, &space, &s_space);
	}
	if (XR_FAILED(result)) {
		Failed("the session", result);
		SDL_DestroyGPUDevice(gpu);
		return 0;
	}
	return gpu;
}

int BeginXr(SDL_GPUDevice* p_gpu, sFrame* p_frame)
{
	Events(p_gpu);
	if (!s_running) {
		return 0;
	}
	XrFrameWaitInfo wait = {XR_TYPE_FRAME_WAIT_INFO};
	XrFrameBeginInfo begin = {XR_TYPE_FRAME_BEGIN_INFO};
	s_state.type = XR_TYPE_FRAME_STATE;
	s_state.next = 0;
	if (XR_FAILED(s_xrWaitFrame(s_session, &wait, &s_state)) || XR_FAILED(s_xrBeginFrame(s_session, &begin))) {
		return 0;
	}
	s_begun = 1;
	s_drawn = 0;
	if (!s_state.shouldRender) {
		return 0;
	}
	XrViewState views = {XR_TYPE_VIEW_STATE};
	XrViewLocateInfo locate = {XR_TYPE_VIEW_LOCATE_INFO};
	locate.viewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
	locate.displayTime = s_state.predictedDisplayTime;
	locate.space = s_space;
	s_views[0].type = s_views[1].type = XR_TYPE_VIEW;
	Uint32 count = 0;
	if (XR_FAILED(s_xrLocateViews(s_session, &locate, &views, 2, &count, s_views)) || count != 2 ||
		!(views.viewStateFlags & XR_VIEW_STATE_ORIENTATION_VALID_BIT)) {
		return 0;
	}
	p_frame->m_width = s_chains[0].m_width;
	p_frame->m_height = s_chains[0].m_height;
	p_frame->m_unit = Unit();
	for (int i = 0; i < 2; i++) {
		const XrPosef& pose = s_views[i].pose;
		const XrFovf& fov = s_views[i].fov;
		const float at[3] = {pose.position.x, pose.position.y, pose.position.z};
		const float q[4] = {pose.orientation.x, pose.orientation.y, pose.orientation.z, pose.orientation.w};
		const float tans[4] = {
			(float) tan(fov.angleLeft), (float) tan(fov.angleRight), (float) tan(fov.angleUp), (float) tan(fov.angleDown)};
		Eye(p_frame->m_eyes[i], at, q, tans, p_frame->m_unit);
	}
	return 1;
}

void CopyXr(SDL_GPUCommandBuffer* p_commands, SDL_GPUTexture* const p_eyes[2])
{
	int done = 0;
	for (int i = 0; i < 2; i++) {
		XrSwapchainImageAcquireInfo acquire = {XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO};
		XrSwapchainImageWaitInfo wait = {XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};
		XrSwapchainImageReleaseInfo release = {XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};
		wait.timeout = XR_INFINITE_DURATION;
		Uint32 image = 0;
		if (XR_FAILED(s_xrAcquireSwapchainImage(s_chains[i].m_chain, &acquire, &image))) {
			continue;
		}
		if (XR_SUCCEEDED(s_xrWaitSwapchainImage(s_chains[i].m_chain, &wait))) {
			SDL_GPUTexture* to = s_chains[i].m_images[image];
			if (s_format == SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM_SRGB) {
				SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(p_commands);
				SDL_GPUTextureLocation from = {p_eyes[i]}, into = {to};
				SDL_CopyGPUTextureToTexture(pass, &from, &into, s_chains[i].m_width, s_chains[i].m_height, 1, false);
				SDL_EndGPUCopyPass(pass);
			}
			else {
				SDL_GPUBlitInfo blit;
				SDL_zero(blit);
				blit.source.texture = p_eyes[i];
				blit.destination.texture = to;
				blit.source.w = blit.destination.w = s_chains[i].m_width;
				blit.source.h = blit.destination.h = s_chains[i].m_height;
				blit.load_op = SDL_GPU_LOADOP_DONT_CARE;
				SDL_BlitGPUTexture(p_commands, &blit);
			}
			done++;
		}
		s_xrReleaseSwapchainImage(s_chains[i].m_chain, &release);
		XrCompositionLayerProjectionView& view = s_layerViews[i];
		memset(&view, 0, sizeof(view));
		view.type = XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW;
		view.pose = s_views[i].pose;
		view.fov = s_views[i].fov;
		view.subImage.swapchain = s_chains[i].m_chain;
		view.subImage.imageRect.extent.width = (int) s_chains[i].m_width;
		view.subImage.imageRect.extent.height = (int) s_chains[i].m_height;
	}
	s_drawn = done == 2;
}

void EndXr()
{
	if (!s_begun) {
		return;
	}
	s_begun = 0;
	XrCompositionLayerProjection layer = {XR_TYPE_COMPOSITION_LAYER_PROJECTION};
	layer.space = s_space;
	layer.viewCount = 2;
	layer.views = s_layerViews;
	const XrCompositionLayerBaseHeader* layers[1] = {(const XrCompositionLayerBaseHeader*) &layer};
	XrFrameEndInfo end = {XR_TYPE_FRAME_END_INFO};
	end.displayTime = s_state.predictedDisplayTime;
	end.environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
	end.layerCount = s_drawn ? 1 : 0;
	end.layers = layers;
	s_xrEndFrame(s_session, &end);
}

#endif // LR2_OPENXR

struct sPlaced {
	const void* m_key;
	sPlacing m_placing;
} s_placed[64];
int s_numPlaced;

} // namespace

void Place(const void* p_key, const sPlacing& p_placing)
{
	int i = 0;
	while (i < s_numPlaced && s_placed[i].m_key != p_key) {
		i++;
	}
	if (i == 64) {
		return;
	}
	if (i == s_numPlaced) {
		s_numPlaced++;
	}
	s_placed[i].m_key = p_key;
	s_placed[i].m_placing = p_placing;
}

void Place(const void* p_key, float p_depth)
{
	const sPlacing placing = {p_depth, 1, {0, 0}, {0, 0}, c_placedSize};
	Place(p_key, placing);
}

namespace
{
const sPlacing* s_under;
} // namespace

void Under(const sPlacing* p_placing)
{
	s_under = p_placing;
}

int Placed(const void* p_key, sPlacing* p_placing)
{
	for (int i = 0; i < s_numPlaced; i++) {
		if (s_placed[i].m_key == p_key) {
			*p_placing = s_placed[i].m_placing;
			return 1;
		}
	}
	if (s_under) {
		*p_placing = *s_under;
		return 1;
	}
	return 0;
}

void Forget()
{
	s_numPlaced = 0;
}

int Fake()
{
	static const int fake = getenv("LR2_VR_FAKE") != 0;
	return fake;
}

namespace
{
int s_noHeadset; // there was none to open: the game is flat after all
} // namespace

int Wanted()
{
	if (Fake()) {
		return 1;
	}
#ifdef _WIN64
	static const int chosen = (HasCommandLineSwitch("/vr") || PlusSettings::Get(PlusSettings::eVr) == 1) && Available();
	return chosen && !s_noHeadset;
#else
	return 0;
#endif
}

#ifdef _WIN32
namespace
{
int s_switching;

#ifdef _WIN64
enum { c_again = 77 }; // the exit code of a restarted game that wants to be restarted once more

// What this program may commit: a 64-bit one that runs away takes the machine with it (PORTING.md).
void CapMemory()
{
	HANDLE job = CreateJobObjectA(NULL, NULL);
	JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits;
	memset(&limits, 0, sizeof(limits));
	limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_PROCESS_MEMORY;
	limits.ProcessMemoryLimit = (size_t) 4096 * 1024 * 1024;
	if (job && SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof(limits))) {
		AssignProcessToJobObject(job, GetCurrentProcess()); // the handle stays open: the limit with it
	}
}

// Runs this program again and waits. -> its exit code, -1: it did not start
int RunAgain(const char* p_args)
{
	static char args[2048], line[4096];
	snprintf(args, sizeof(args), "%s", p_args);
	for (char* at = strstr(args, "/vr"); at; at = strstr(at, "/vr")) {
		memset(at, ' ', 3); // the setting now says which it is
	}
	char own[MAX_PATH];
	GetModuleFileNameA(NULL, own, sizeof(own));
	snprintf(line, sizeof(line), "\"%s\" %s", own, args);
	SetEnvironmentVariableA("LR2_RESTARTED", "1"); // the single instance is the first one, waiting
	STARTUPINFOA start;
	PROCESS_INFORMATION info;
	memset(&start, 0, sizeof(start));
	start.cb = sizeof(start);
	if (!CreateProcessA(own, line, NULL, NULL, FALSE, 0, NULL, NULL, &start, &info)) {
		return -1;
	}
	AllowSetForegroundWindow(info.dwProcessId);
	WaitForSingleObject(info.hProcess, INFINITE);
	DWORD result = 0;
	GetExitCodeProcess(info.hProcess, &result);
	CloseHandle(info.hThread);
	CloseHandle(info.hProcess);
	return (int) result;
}
#endif
} // namespace

int Available()
{
#ifdef _WIN64
	char path[MAX_PATH];
	return RuntimeLoader(path, sizeof(path)) || GetFileAttributesA("openxr_loader.dll") != INVALID_FILE_ATTRIBUTES;
#else
	return 0;
#endif
}

void Switch(int p_on)
{
	PlusSettings::Set(PlusSettings::eVr, p_on);
	s_switching = 1;
}

int Switching()
{
	return s_switching;
}

char* Start(char* p_args)
{
#ifdef _WIN64
	CapMemory();
	if (Wanted() && !Fake()) {
		static char args[2048];
		snprintf(args, sizeof(args), "%s /windowed /width 1280 /height 960", p_args);
		SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1"); // the headset's software takes the focus
		return args;
	}
#endif
	return p_args;
}

// One first process stays, and each switch is a fresh one below it: what started the game still sees it running.
int Finish(const char* p_args)
{
#ifdef _WIN64
	if (getenv("LR2_RESTARTED")) {
		return c_again;
	}
	int code = RunAgain(p_args);
	while (code == c_again) {
		code = RunAgain(p_args);
	}
	return code < 0 ? 0 : code;
#else
	(void) p_args;
	return 0;
#endif
}
#else
int Available()
{
	return 0;
}
void Switch(int)
{
}
int Switching()
{
	return 0;
}
char* Start(char* p_args)
{
	return p_args;
}
int Finish(const char*)
{
	return 0;
}
#endif

SDL_GPUDevice* CreateDevice(unsigned int p_formats, bool p_debug)
{
#ifdef LR2_OPENXR
	if (!Fake()) {
		SDL_GPUDevice* gpu = OpenDevice(p_formats, p_debug);
		s_noHeadset = !gpu;
		return gpu;
	}
#else
	(void) p_formats;
	(void) p_debug;
#endif
	return 0;
}

void Close(SDL_GPUDevice* p_gpu)
{
#ifdef LR2_OPENXR
	if (!s_session) {
		return;
	}
	SDL_WaitForGPUIdle(p_gpu);
	for (int i = 0; i < 2; i++) {
		if (s_chains[i].m_chain) {
			SDL_DestroyGPUXRSwapchain(p_gpu, s_chains[i].m_chain, s_chains[i].m_images);
		}
	}
	memset(s_chains, 0, sizeof(s_chains));
	s_xrDestroySpace(s_space);
	s_xrDestroySession(s_session);
	s_session = XR_NULL_HANDLE;
	s_running = s_begun = 0;
#else
	(void) p_gpu;
#endif
}

int Begin(SDL_GPUDevice* p_gpu, sFrame* p_frame)
{
	if (Fake()) {
		FakeFrame(p_frame);
		return 1;
	}
#ifdef LR2_OPENXR
	if (s_session) {
		return BeginXr(p_gpu, p_frame);
	}
#else
	(void) p_gpu;
#endif
	return 0;
}

void Copy(SDL_GPUCommandBuffer* p_commands, SDL_GPUTexture* const p_eyes[2])
{
#ifdef LR2_OPENXR
	if (s_session) {
		CopyXr(p_commands, p_eyes);
	}
#else
	(void) p_commands;
	(void) p_eyes;
#endif
}

void End()
{
#ifdef LR2_OPENXR
	if (s_session) {
		EndXr();
	}
#endif
}

void Seated(int p_seated)
{
	s_seated = p_seated != 0;
}

int Running()
{
#ifdef LR2_OPENXR
	return s_running;
#else
	return 0;
#endif
}

} // namespace Vr
