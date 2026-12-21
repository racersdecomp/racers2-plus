// One compilation unit, 0x49a5f0 - 0x49b930: the application object (cLegoRacer2Application) and its settings
// dialog. It starts with the maths.h 2 pi initialiser (0x49a5f0/0x49a600) and its .rdata (pi at
// 0x534984, then cLegoRacer2Application's and cApp's vtables, then the 0.901 at 0x534ac4) and .data (0x549780 -
// 0x549880) are contiguous. The next function, 0x49ae10, constructs an unrelated class (vtable
// 0x534ac8, strings from 0x549880 on): cLegoWorld, defined below in this unit. cLegoRacer2Application's slots 0, 1 and 33 (0x49b5d0, 0x49b780, 0x49b5a0)
// sit after that class's code and the others it does not define here (0x479030, 0x486a70,
// 0x493550) are further away, so they are left to the units they belong to.
#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Load World.h"

#include "Engine/Render/Display Options.h"
#include "Engine/Render/Renderer.h"
#include "Engine/Core/File Support.h"
#include "Engine/Core/File Support Generic.h"
#include "Game Code/Game Control/Game Data.h"
#include "Engine/Core/Misc.h"
#include <string.h>
#include <stdio.h>
#include "Engine/Windows/Window Setup.h"

// cLegoWorld (formerly gmworld.cpp; the same unit in the original, PS2 Load World.cpp)
#include "Game Code/Game Control/Game Control.h"
#include "Engine/Core/Asm Memory.h"
#include "Engine/Core/Memory.h"
#include "Engine/Core/ClassRegister.h"
#include "Engine/Render/Visualization Objects Internal.h"
#include "Engine/Core/Timer bars.h"

// match-only GUARD-PAD (rules D35, D37): 10 unused class-static declarations move 2 of 2 guards of this unit to the original
// .bss place. Likely stands in for class statics the original headers declared; remove when header work finds them.
struct sGuardPad {
	static int s_pad00, s_pad01, s_pad02, s_pad03, s_pad04, s_pad05, s_pad06, s_pad07, s_pad08, s_pad09;
};

// 0x49a5f0, 0x49a600: dynamic initialiser for maths.h's TWOPI (compiler-generated).

// GLOBAL: LEGORACERS2 0x549780
int g_buttonCheckStates[2] = {BST_UNCHECKED, BST_CHECKED}; // BM_SETCHECK state per bool. UNSURE-NAME

// GLOBAL: LEGORACERS2 0x549788
const char* cLegoRacer2Application::m_pConfigFileDirName = "Saved Games";

// GLOBAL: LEGORACERS2 0x54978c
const char* cLegoRacer2Application::m_pConfigFileName = "LR2.cfg";

// The config record's magic word. Its uses below fold to the immediate; the definition itself is the
// unreferenced .rdata word between the unit's pi block and the vtables (PS2 dead-strips it).
// GLOBAL: LEGORACERS2 0x534990
const int cLegoRacer2Application::m_ConfigMagicNumber = 0xc0f1c0f1;

// FUNCTION: LEGORACERS2 0x49a610
cLegoRacer2Application::cLegoRacer2Application()
{
	LoadConfigFile();
}

// SYNTHETIC: LEGORACERS2 0x49a6b0
// cApplication::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x49a760
cApplication* cApplication::GetApp()
{
#ifdef __clang__ // PORT: the constructor calls GetApp() again (LoadConfigFile -> cFile). VC6 sets the static's guard before the
	// constructor runs, clang after it: endless recursion. Same order as VC6 by hand (no atexit destructor: it does nothing).
	static double storage[(sizeof(cLegoRacer2Application) + 7) / 8];
	static bool built = false;
	if (!built) {
		built = true;
		new (storage) cLegoRacer2Application;
	}
	return (cLegoRacer2Application*) storage;
#else
	static cLegoRacer2Application GameApp;
	return &GameApp;
#endif
}

// 0x49a7a0: compiler-generated destructor thunk for GameApp, registered with atexit.

// FUNCTION: LEGORACERS2 0x49a7b0
int cLegoRacer2Application::memGetMaxMallocs() const
{
	return 0x6d60;
}

// FUNCTION: LEGORACERS2 0x49a7c0
int cLegoRacer2Application::GetMaxcObjects() const
{
	return 1500;
}

// FUNCTION: LEGORACERS2 0x49a7d0
const char* cLegoRacer2Application::GetAppName() const
{
	return "LEGO Racers 2";
}

// FUNCTION: LEGORACERS2 0x49a7e0
int cLegoRacer2Application::memGetHeapSize() const
{
	return 0x1900000;
}

// Slot 0x7c: `return 1`, folded with Weapon Icespikes.cpp's identical 0x486a70.
// FUNCTION: LEGORACERS2 0x486a70 FOLDED
int cLegoRacer2Application::IsNTSCBuild()
{
	return 1;
}

// FUNCTION: LEGORACERS2 0x49a7f0
int cLegoRacer2Application::GetMainIconHandle() const
{
	return 101;
}

BOOL CALLBACK FUN_0049a820(HWND p_hDlg, UINT p_msg, WPARAM p_wParam, LPARAM p_lParam);

// FUNCTION: LEGORACERS2 0x49a800
void cLegoRacer2Application::RenderingOptions()
{
	DialogBoxParamA(g_appState.m_HInstance, MAKEINTRESOURCE(102), NULL, FUN_0049a820, 0);
}

// Rendering options dialog (resource 102).
// FUNCTION: LEGORACERS2 0x49a820
BOOL CALLBACK FUN_0049a820(HWND p_hDlg, UINT p_msg, WPARAM p_wParam, LPARAM p_lParam)
{
	HKEY key;
	DWORD disposition;
	DWORD value;
	DWORD size;

	switch (p_msg) {
	case WM_INITDIALOG:
		RegCreateKeyExA(
			HKEY_LOCAL_MACHINE,
			"Software\\Attention To Detail\\Rendering Options",
			0,
			"",
			0,
			KEY_ALL_ACCESS,
			NULL,
			&key,
			&disposition
		);

		size = sizeof(value);
		if (RegQueryValueExA(key, "Dithering", NULL, NULL, (LPBYTE) &value, &size) == ERROR_SUCCESS) {
			gpDisplayChars->m_Dithering = value;
		}
		if (RegQueryValueExA(key, "AntiAliasing", NULL, NULL, (LPBYTE) &value, &size) == ERROR_SUCCESS) {
			gpDisplayChars->m_AntiAliasing = value;
		}
		if (RegQueryValueExA(key, "WriteOnlyVBs", NULL, NULL, (LPBYTE) &value, &size) == ERROR_SUCCESS) {
			gpDisplayChars->m_WriteOnlyVBs = value;
		}
		if (RegQueryValueExA(key, "LargeVBs", NULL, NULL, (LPBYTE) &value, &size) == ERROR_SUCCESS) {
			gpDisplayChars->m_LargeVBs = value;
		}
		if (RegQueryValueExA(key, "HardwareTransformAndLighting", NULL, NULL, (LPBYTE) &value, &size) == ERROR_SUCCESS) {
			gpDisplayChars->m_HardwareTnL = value;
		}
		if (RegQueryValueExA(key, "NVidia", NULL, NULL, (LPBYTE) &value, &size) == ERROR_SUCCESS) {
			gpDisplayChars->m_Nvidia = value;
		}
		if (RegQueryValueExA(key, "VSync", NULL, NULL, (LPBYTE) &value, &size) == ERROR_SUCCESS) {
			gpDisplayChars->m_Vsync = value;
		}
		if (RegQueryValueExA(key, "TripleBuffer", NULL, NULL, (LPBYTE) &value, &size) == ERROR_SUCCESS) {
			gpDisplayChars->m_TripleBuffer = value;
		}

		SendDlgItemMessageA(p_hDlg, 1000, BM_SETCHECK, g_buttonCheckStates[gpDisplayChars->m_Dithering], 0);
		SendDlgItemMessageA(p_hDlg, 1001, BM_SETCHECK, g_buttonCheckStates[gpDisplayChars->m_AntiAliasing], 0);
		SendDlgItemMessageA(p_hDlg, 1002, BM_SETCHECK, g_buttonCheckStates[gpDisplayChars->m_WriteOnlyVBs], 0);
		SendDlgItemMessageA(p_hDlg, 1003, BM_SETCHECK, g_buttonCheckStates[gpDisplayChars->m_LargeVBs], 0);
		SendDlgItemMessageA(p_hDlg, 1004, BM_SETCHECK, g_buttonCheckStates[gpDisplayChars->m_HardwareTnL], 0);
		SendDlgItemMessageA(p_hDlg, 1005, BM_SETCHECK, g_buttonCheckStates[gpDisplayChars->m_Nvidia], 0);
		SendDlgItemMessageA(p_hDlg, 1006, BM_SETCHECK, g_buttonCheckStates[gpDisplayChars->m_Vsync], 0);
		SendDlgItemMessageA(p_hDlg, 1007, BM_SETCHECK, g_buttonCheckStates[gpDisplayChars->m_TripleBuffer], 0);

		RegCloseKey(key);
		break;

	case WM_COMMAND:
		if (LOWORD(p_wParam) == IDOK) {
			RegCreateKeyExA(
				HKEY_LOCAL_MACHINE,
				"Software\\Attention To Detail\\Rendering Options",
				0,
				"",
				0,
				KEY_ALL_ACCESS,
				NULL,
				&key,
				&disposition
			);

			gpDisplayChars->m_Dithering = SendDlgItemMessageA(p_hDlg, 1000, BM_GETCHECK, 0, 0) == BST_CHECKED;
			gpDisplayChars->m_AntiAliasing = SendDlgItemMessageA(p_hDlg, 1001, BM_GETCHECK, 0, 0) == BST_CHECKED;
			gpDisplayChars->m_WriteOnlyVBs = SendDlgItemMessageA(p_hDlg, 1002, BM_GETCHECK, 0, 0) == BST_CHECKED;
			gpDisplayChars->m_LargeVBs = SendDlgItemMessageA(p_hDlg, 1003, BM_GETCHECK, 0, 0) == BST_CHECKED;
			gpDisplayChars->m_HardwareTnL = SendDlgItemMessageA(p_hDlg, 1004, BM_GETCHECK, 0, 0) == BST_CHECKED;
			gpDisplayChars->m_Nvidia = SendDlgItemMessageA(p_hDlg, 1005, BM_GETCHECK, 0, 0) == BST_CHECKED;
			gpDisplayChars->m_Vsync = SendDlgItemMessageA(p_hDlg, 1006, BM_GETCHECK, 0, 0) == BST_CHECKED;
			gpDisplayChars->m_TripleBuffer = SendDlgItemMessageA(p_hDlg, 1007, BM_GETCHECK, 0, 0) == BST_CHECKED;

			value = gpDisplayChars->m_Dithering;
			RegSetValueExA(key, "Dithering", 0, REG_DWORD, (const BYTE*) &value, sizeof(value));
			value = gpDisplayChars->m_AntiAliasing;
			RegSetValueExA(key, "AntiAliasing", 0, REG_DWORD, (const BYTE*) &value, sizeof(value));
			value = gpDisplayChars->m_WriteOnlyVBs;
			RegSetValueExA(key, "WriteOnlyVBs", 0, REG_DWORD, (const BYTE*) &value, sizeof(value));
			value = gpDisplayChars->m_LargeVBs;
			RegSetValueExA(key, "LargeVBs", 0, REG_DWORD, (const BYTE*) &value, sizeof(value));
			value = gpDisplayChars->m_HardwareTnL;
			RegSetValueExA(key, "HardwareTransformAndLighting", 0, REG_DWORD, (const BYTE*) &value, sizeof(value));
			value = gpDisplayChars->m_Nvidia;
			RegSetValueExA(key, "NVidia", 0, REG_DWORD, (const BYTE*) &value, sizeof(value));
			value = gpDisplayChars->m_Vsync;
			RegSetValueExA(key, "VSync", 0, REG_DWORD, (const BYTE*) &value, sizeof(value));
			value = gpDisplayChars->m_TripleBuffer;
			RegSetValueExA(key, "TripleBuffer", 0, REG_DWORD, (const BYTE*) &value, sizeof(value));

			RegCloseKey(key);
			EndDialog(p_hDlg, IDOK);
			return TRUE;
		}

		if (LOWORD(p_wParam) == IDCANCEL) {
			EndDialog(p_hDlg, IDCANCEL);
			return TRUE;
		}
		break;

	default:
		return FALSE;
	}

	return TRUE;
}

// FUNCTION: LEGORACERS2 0x49ada0
int cFile::UserFunc_GetFileSysMode()
{
	return tFileSysModeCD;
}

// FUNCTION: LEGORACERS2 0x49adb0
float cLegoRacer2Application::GetVersionNumber() const
{
	return 0.901f;
}

// Out of line and not annotated: the original's copy is folded into the shared function named in the comment
// (an inline body folds into a different shared group in our link).
// Slots 0x44 and 0x48: the shared empty function 0x479030.
// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cLegoRacer2Application::PerformPreEngineInit()
{
}

// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cLegoRacer2Application::PerformPostEngineInit()
{
}

// Font used by the profiler's screen output (0x4e71c0 and others).
// FUNCTION: LEGORACERS2 0x49adc0
void TimeBar_UserFunc_SetParams(float& p_size, int& p_unk, sFileName& p_name)
{
	p_unk = 0;
	p_size = 66.666664f;
	p_name = sFileName("game data\\fonts\\print_font.tga");
}

// The world object (cLegoWorld) in the application unit 0x49ae10 - 0x49b5a0: it loads a world file
// (.WRL) and creates, initialises, shuts down and deletes its objects layer by layer. The file
// format and the load order.


// FUNCTION: LEGORACERS2 0x49ae10
cLegoWorld::cLegoWorld(sFileName& p_name)
	: cWorld(p_name), NumObjects(0), pLayerManager(NULL), NumObjectsLoaded(0),
	  NumLayerMasksLoaded(0)
{
}

// Loads the world file: reads it whole into a temporary block, drops the records the game does
// not want (every cAIQuad, and the detail objects when the detail level is low), copies the
// others into one buffer, then creates and initialises the layer manager. The other objects are
// created later, per layer, by LoadLayerMask.
// FUNCTION: LEGORACERS2 0x49ae80
void cLegoWorld::InitialiseObject()
{
	if (!(GetControl().GetMemAlloced())) {
		int size = cApplication::GetApp()->GetMaxcObjects() * sizeof(cObject*);
		ppLoadedObjects = (cObject**) cMemorySystem::GetMemorySys()->GetMemory(size, "cObject Pointer List");
		ppSortedObjects = (cObject**) cMemorySystem::GetMemorySys()->GetMemory(size, "cObject Pointer sorted List");
	}

	// Memory tag of the world file buffers ("Loading world <file>").
	static char LoadingMessage[MAX_PATH];

	cObject::InitialiseObject();

	sObjectDesc* layerDesc = NULL;

	cFile file(FileName.Name, tFileRead, 0);
	int fileSize = file.Size();

	sprintf(LoadingMessage, "Loading world %s", FileName.Name);

	char* data = (char*) cMemorySystem::GetMemorySys()->GetMemoryHigh(fileSize, LoadingMessage);
	file.Read(data, fileSize, 1);

	char* first = data + 8; // after the file header ('RC2W', version)
	int keptSize = 0;
	int skippedSize = 0;
	char* end = data + fileSize;
	char* dst;
	char* next;

	for (next = first; next < end;) {
		sObjectRecordHeader* header = (sObjectRecordHeader*) next;
		next += sizeof(sObjectRecordHeader);
		int descSize = *(int*) next;
		next += sizeof(int);
		dst = next;
		next += descSize;

		int drop = !strcmp(header->m_Name.Name, "cAIQuad") ||
			(((sObjectDesc*) dst)->State.EyeCandyness && gpRenderer->GetDetailLevel() <= 1);
		if (drop) {
			((sObjectDesc*) dst)->State.StripInGame = 1;
		}
		else {
			((sObjectDesc*) dst)->State.StripInGame = 0;
			keptSize += descSize + sizeof(sObjectRecordHeader) + sizeof(int);
		}
	}

	pWorldFile = (sGmWorldRecord*) cMemorySystem::GetMemorySys()->GetMemory(fileSize, LoadingMessage);
	dst = (char*) pWorldFile;

	sGmWorldRecord* layerRecord;
	int layerDescSize;

	for (next = first; next < end;) {
		char* record = next;
		next += sizeof(sObjectRecordHeader);
		int descSize = *(int*) next;
		next += sizeof(int);
		sObjectDesc* desc = (sObjectDesc*) next;
		next += descSize;

		if (desc->State.StripInGame) {
			skippedSize += descSize + sizeof(sObjectRecordHeader) + sizeof(int);
			continue;
		}

		int recordSize = descSize + sizeof(sObjectRecordHeader) + sizeof(int);
		COPY_VARS(dst, record, recordSize, gmCopy);
		pObjInits[NumObjects] = (sGmWorldRecord*) dst;

		if (!strcmp(desc->ObjName.Name, "ceLayerManager")) {
			layerDesc = &((sGmWorldRecord*) dst)->m_Desc;
			layerRecord = (sGmWorldRecord*) dst;
			layerDescSize = descSize;
		}

		dst += recordSize;
		NumObjects++;
	}

	cMemorySystem::GetMemorySys()->FreeMemory(data);

	pLayerManager = (cLayerManager*) g_objectFactoryList.ObjectFactory(
		layerRecord->m_Header.m_Name,
		layerDescSize,
		layerDesc,
		1
	);
	pLayerManager->InitialiseObject();
}

// FUNCTION: LEGORACERS2 0x49b120
void cLegoWorld::ShutDownObject()
{
	if (pLayerManager != NULL) {
		pLayerManager->ShutDownObject();

		if (pLayerManager != NULL) {
			delete pLayerManager;
		}
	}

	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	mm->FreeMemory(pWorldFile);
	cObject::ShutDownObject();
	mm = cMemorySystem::GetMemorySys();
	mm->FreeMemory(ppSortedObjects);
	mm = cMemorySystem::GetMemorySys();
	mm->FreeMemory(ppLoadedObjects);
}

// Pushes a frame for the layer p_name and creates every kept object whose layer (description
// flags bits 5-12) is in that layer's mask. Bit 0xfd of the mask is forced to p_a.
// FUNCTION: LEGORACERS2 0x49b190
void cLegoWorld::LoadLayerMask(const String24& p_name, int p_a)
{
	LoadedLayerMasks[NumLayerMasksLoaded].m_Name = p_name;
	LoadedLayerMasks[NumLayerMasksLoaded].m_First = NumObjectsLoaded;
	LoadedLayerMasks[NumLayerMasksLoaded].m_Universal = p_a;

	cLayerMask mask;
	for (int j = 0; j < 8; j++) {
		mask.Bits[j] = 0;
	}

	pLayerManager->GetLayerMask(p_name, mask);

	if (mask.IsLayerOn(0xfd) != p_a) {
		mask.FlipLayer(0xfd);
	}

	for (int i = 0; i < NumObjects; i++) {
		sObjectDesc* desc = &pObjInits[i]->m_Desc;

		unsigned char layer = desc->State.LayerNumber;
		if (mask.IsLayerOn(layer)) {
			const String24& name = pObjInits[i]->m_Header.m_Name;
			ppLoadedObjects[NumObjectsLoaded] = g_objectFactoryList.ObjectFactory(
				name,
				pObjInits[i]->m_DescSize,
				desc,
				1
			);

			// A factory may return 1 for "nothing to keep".
			if (ppLoadedObjects[NumObjectsLoaded] != (cObject*) 1) {
				NumObjectsLoaded++;
			}
		}
	}

	LoadedLayerMasks[NumLayerMasksLoaded].m_Count = NumObjectsLoaded - LoadedLayerMasks[NumLayerMasksLoaded].m_First;
	NumLayerMasksLoaded++;
}

// Pops the newest frame and destroys the objects it owns (the name argument is not used).
// FUNCTION: LEGORACERS2 0x49b2e0
void cLegoWorld::RemoveLayerMask(const String24& p_name)
{
	NumLayerMasksLoaded--;
	int count = LoadedLayerMasks[NumLayerMasksLoaded].m_Count;

	for (int i = 0; i < count; i++) {
		NumObjectsLoaded--;
		cObject* object = ppLoadedObjects[NumObjectsLoaded];

		if (object != NULL) {
			delete object;
		}

		ppLoadedObjects[NumObjectsLoaded] = NULL;
	}
}

// Sorts the objects by type category (stable insertion sort), then for every frame, oldest first,
// initialises (slot 4) every object in that frame's layer mask, advancing the loading bar from
// p_from to p_to.
// FUNCTION: LEGORACERS2 0x49b340
void cLegoWorld::InitialiseGameObjects(float p_from, float p_to)
{
	int i;
	cObject** dst = ppSortedObjects;
	cObject** src = ppLoadedObjects;

	for (i = NumObjectsLoaded; i > 0; i--) {
		*dst++ = *src++;
	}

	for (i = 0; i < NumObjectsLoaded; i++) {
		cObject** p = &ppSortedObjects[i];
		cObject* object = *p;
		int category = object->Type.m_mainType;

		for (int j = i; j > 0 && category < p[-1]->Type.m_mainType; j--, p--) {
			*p = p[-1];
		}

		*p = object;
	}

	float step = p_to - p_from;
	if (NumObjectsLoaded != 0) {
		step = step / NumObjectsLoaded;
	}

	float pos = p_from;
	cLoadingScreensManager* progress = gTheGameManager.pLoadingScreensManager;
	sFrame* frame = LoadedLayerMasks;

	for (int f = NumLayerMasksLoaded; f > 0; f--, frame++) {
		cLayerMask mask;
		for (int j = 0; j < 8; j++) {
			mask.Bits[j] = 0;
		}

		pLayerManager->GetLayerMask(frame->m_Name, mask);

		if (mask.IsLayerOn(0xfd) != frame->m_Universal) {
			mask.FlipLayer(0xfd);
		}

		cObject** objects = ppSortedObjects;
		for (int n = NumObjectsLoaded; n > 0; n--, objects++) {
			cObject* object = *objects;

			if (mask.IsLayerOn(object->GetControl().LayerNumber)) {
				object->InitialiseObject();
				pos += step;
				progress->SetLoadingProgress(pos);
				progress->Update(0);
			}
		}
	}
}

// For every frame, newest first, shuts down (slot 7) every object in that frame's layer mask,
// walking the sorted list backwards.
// FUNCTION: LEGORACERS2 0x49b4d0
void cLegoWorld::ShutdownGameObjects()
{
	sFrame* frame = &LoadedLayerMasks[NumLayerMasksLoaded - 1];

	for (int f = NumLayerMasksLoaded; f > 0; f--, frame--) {
		cLayerMask mask;
		for (int j = 0; j < 8; j++) {
			mask.Bits[j] = 0;
		}

		pLayerManager->GetLayerMask(frame->m_Name, mask);

		if (mask.IsLayerOn(0xfd) != frame->m_Universal) {
			mask.FlipLayer(0xfd);
		}

		cObject** objects = &ppSortedObjects[NumObjectsLoaded - 1];
		for (int n = NumObjectsLoaded; n > 0; n--, objects--) {
			cObject* object = *objects;

			if (mask.IsLayerOn(object->GetControl().LayerNumber)) {
				object->ShutDownObject();
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x49b5a0
void cLegoRacer2Application::SetGraphicsSettings(const sAppGraphicsSettings& p_settings, int p_save)
{
	m_Mode = p_settings;

	if (p_save) {
		SaveConfigFile();
	}
}

// The record that is written to LR2.cfg (a function-local static in the original).
struct sAppSettingsRecord {
	int m_magic;
	sAppGraphicsSettings m_mode;
};

// Loads the display mode from <user directory>\<cLegoRacer2Application::m_pConfigFileDirName>\LR2.cfg: a 16-byte record (magic,
// width, height, bits per pixel). Defaults to 640x480x16 when the file is missing or invalid.
// FUNCTION: LEGORACERS2 0x49b5d0
void cLegoRacer2Application::LoadConfigFile()
{
	m_Mode = sAppGraphicsSettings(640, 480, 16);

	cFileCat::GetFileCat()->SetFlags(1, 1);

	sFileName path;
	gTheGameManager.GetUserDataPath(path.Name, 0);
	strcat(path.Name, "\\");
	strcat(path.Name, cLegoRacer2Application::m_pConfigFileDirName);
	strcat(path.Name, "\\");
	strcat(path.Name, cLegoRacer2Application::m_pConfigFileName);

	if (cFile::FileExists(path.Name)) {
		cFile file(path.Name, tFileRead, 0);

		int size = file.Size();
		if (size == 0x10) {
			sAppSettingsRecord record;
			file.Read(&record, size, 1);
			file.CloseFile();

			if (record.m_magic == m_ConfigMagicNumber) {
				m_Mode = record.m_mode;
			}
		}
	}

	cFileCat::GetFileCat()->SetFlags(1, 0);
}

// Saves the display mode to LR2.cfg (creating the directory first).
// FUNCTION: LEGORACERS2 0x49b780
void cLegoRacer2Application::SaveConfigFile()
{
	cFileCat::GetFileCat()->SetFlags(1, 1);

	sFileName path;
	gTheGameManager.GetUserDataPath(path.Name, 0);
	strcat(path.Name, "\\");
	strcat(path.Name, cLegoRacer2Application::m_pConfigFileDirName);
	CreateDirectoryA(path.Name, NULL);
	strcat(path.Name, "\\");
	strcat(path.Name, cLegoRacer2Application::m_pConfigFileName);

	static sAppSettingsRecord s_record;
	s_record.m_magic = m_ConfigMagicNumber;
	s_record.m_mode = m_Mode;

	cFile file(path.Name, tFileWrite, 0);
	file.Write(&s_record, 0x10);
	file.CloseFile();

	cFileCat::GetFileCat()->SetFlags(1, 0);
}

// C runtime members the game links (reccmp LIBRARY notes; formerly in stubs.cpp).
// Compiler-generated COMDAT, emitted by the first unit that needed it.
// LIBRARY: LEGORACERS2 0x401020
// `vector constructor iterator'

// LIBRARY: LEGORACERS2 0x519f5e
// _atexit

// LIBRARY: LEGORACERS2 0x51a0a0
// _strrchr

// LIBRARY: LEGORACERS2 0x51a226
// _atoi

// LIBRARY: LEGORACERS2 0x51a29a
// __CIfmod

// LIBRARY: LEGORACERS2 0x51a319
// _rand

// LIBRARY: LEGORACERS2 0x51a870
// __alldiv

// LIBRARY: LEGORACERS2 0x51aa30
// __allmul

// LIBRARY: LEGORACERS2 0x51aa70
// _strncpy

// LIBRARY: LEGORACERS2 0x51a19b
// _atol

// LIBRARY: LEGORACERS2 0x51ab6e
// _malloc

// LIBRARY: LEGORACERS2 0x51aca8
// _free

// LIBRARY: LEGORACERS2 0x51adc0
// _strstr

// LIBRARY: LEGORACERS2 0x524e20
// _itoa

// LIBRARY: LEGORACERS2 0x524eb0
// __strcmpi

// LIBRARY: LEGORACERS2 0x524f80
// _strnicmp

// LIBRARY: LEGORACERS2 0x52e00a
// _strlwr

// LIBRARY: LEGORACERS2 0x51a000
// _strncmp

// LIBRARY: LEGORACERS2 0x51a2c2
// _atof

// Callees and handlers of the library functions above, annotated so their call sites pair:
// addresses = the original call / push targets.
// LIBRARY: LEGORACERS2 0x519ee0
// __onexit

// LIBRARY: LEGORACERS2 0x51a0e4
// _acos

// LIBRARY: LEGORACERS2 0x51a443
// __amsg_exit

// LIBRARY: LEGORACERS2 0x51a774
// __global_unwind2

// LIBRARY: LEGORACERS2 0x51a7b6
// __local_unwind2

// LIBRARY: LEGORACERS2 0x51a80e
// __NLG_Return2

// LIBRARY: LEGORACERS2 0x51a84a
// __NLG_Notify

// LIBRARY: LEGORACERS2 0x51ab80
// __nh_malloc

// LIBRARY: LEGORACERS2 0x51abac
// __heap_alloc

// LIBRARY: LEGORACERS2 0x51b175
// __cinit

// GLOBAL: LEGORACERS2 0x53dee8
extern unsigned int ___xc_z;
// GLOBAL: LEGORACERS2 0x53deec
extern unsigned int ___xi_a;
// GLOBAL: LEGORACERS2 0x53df00
extern unsigned int ___xi_z;

#ifndef __clang__ // PORT: Visual C++ 6.0 CRT internals, declared only for the matching tools
// CRT data operands of __initstdio (the $CRT_C_Initializer(2) entry): our PDB names them, the
// original has no PDB, so name them at the original's addresses (read from the original's code).
// GLOBAL: LEGORACERS2 0x703a40
extern unsigned int __nstream;
// GLOBAL: LEGORACERS2 0x702a28
extern unsigned int ___piob;
// the loop bound is &_iob[_IOB_ENTRIES]; the PDB names that address __sys_errlist
// GLOBAL: LEGORACERS2 0x551158
extern unsigned int __sys_errlist;
#endif

// LIBRARY: LEGORACERS2 0x51b1b3
// __exit

// LIBRARY: LEGORACERS2 0x51b269
// __lockexit

// LIBRARY: LEGORACERS2 0x51b272
// __unlockexit

// LIBRARY: LEGORACERS2 0x51c594
// __msize

// LIBRARY: LEGORACERS2 0x51c682
// __flsbuf

// LIBRARY: LEGORACERS2 0x51c79a
// __output

// LIBRARY: LEGORACERS2 0x51d017
// __trandisp2

// LIBRARY: LEGORACERS2 0x51d0a3
// __rttospopde

// LIBRARY: LEGORACERS2 0x51d169
// __rttosnpopde

// LIBRARY: LEGORACERS2 0x51d173
// __rtchsifneg

// LIBRARY: LEGORACERS2 0x51d268
// __checkTOS_withFB

// LIBRARY: LEGORACERS2 0x51d27e
// __fast_exit

// LIBRARY: LEGORACERS2 0x51d36c
// __isctype

// LIBRARY: LEGORACERS2 0x51d3f0
// __cintrindisp2

// LIBRARY: LEGORACERS2 0x51de66
// __fprem_common

// LIBRARY: LEGORACERS2 0x51e06c
// __adj_fprem

// LIBRARY: LEGORACERS2 0x51e11e
// __fprem1_common

// LIBRARY: LEGORACERS2 0x51e324
// __adj_fprem1

// LIBRARY: LEGORACERS2 0x51e3d9
// __safe_fprem

// LIBRARY: LEGORACERS2 0x51e3df
// __safe_fprem1

// LIBRARY: LEGORACERS2 0x51e3e5
// __adj_fpatan

// LIBRARY: LEGORACERS2 0x51e3e8
// __adj_fptan

// LIBRARY: LEGORACERS2 0x51e3eb
// __fltin2

// LIBRARY: LEGORACERS2 0x51e470
// _strlen

// LIBRARY: LEGORACERS2 0x51e4eb
// __mtinit

// LIBRARY: LEGORACERS2 0x51e53f
// __initptd

// LIBRARY: LEGORACERS2 0x51e552
// __getptd

// LIBRARY: LEGORACERS2 0x51e5b9
// __XcptFilter

// LIBRARY: LEGORACERS2 0x51e731
// __wincmdln

// LIBRARY: LEGORACERS2 0x51e789
// __setenvp

// LIBRARY: LEGORACERS2 0x51e842
// __setargv

// LIBRARY: LEGORACERS2 0x51ea8f
// ___crtGetEnvironmentStringsA

// LIBRARY: LEGORACERS2 0x51ebc1
// __ioinit

// LIBRARY: LEGORACERS2 0x51edaa
// ___heap_select

// LIBRARY: LEGORACERS2 0x51eef2
// __heap_init

// LIBRARY: LEGORACERS2 0x51ef58
// __except_handler3

// LIBRARY: LEGORACERS2 0x51f030
// __FF_MSGBANNER

// LIBRARY: LEGORACERS2 0x51f069
// __NMSG_WRITE

// LIBRARY: LEGORACERS2 0x51fae3
// __callnewh

// LIBRARY: LEGORACERS2 0x51fafe
// ___sbh_heap_init

// LIBRARY: LEGORACERS2 0x51fb46
// ___sbh_find_block

// LIBRARY: LEGORACERS2 0x51fb71
// ___sbh_free_block

// LIBRARY: LEGORACERS2 0x51fe9a
// ___sbh_alloc_block

// LIBRARY: LEGORACERS2 0x5201a3
// ___sbh_alloc_new_region

// LIBRARY: LEGORACERS2 0x520254
// ___sbh_alloc_new_group

// LIBRARY: LEGORACERS2 0x52034f
// ___sbh_resize_block

// LIBRARY: LEGORACERS2 0x520645
// ___old_sbh_new_region

// LIBRARY: LEGORACERS2 0x520d12
// __mtinitlocks

// LIBRARY: LEGORACERS2 0x520d3b
// __lock

// LIBRARY: LEGORACERS2 0x520d9c
// __unlock

// LIBRARY: LEGORACERS2 0x520dd6
// ___from_strstr_to_strchr

// LIBRARY: LEGORACERS2 0x5215c5
// ___crtLCMapStringA

// LIBRARY: LEGORACERS2 0x521814
// __handle_qnan1

// LIBRARY: LEGORACERS2 0x521868
// __handle_qnan2

// LIBRARY: LEGORACERS2 0x5218c8
// __except1

// LIBRARY: LEGORACERS2 0x521960
// __except2

// LIBRARY: LEGORACERS2 0x521a05
// __raise_exc

// LIBRARY: LEGORACERS2 0x521cb8
// __handle_exc

// LIBRARY: LEGORACERS2 0x521ecf
// __umatherr

// LIBRARY: LEGORACERS2 0x521f57
// __set_errno

// LIBRARY: LEGORACERS2 0x521fa4
// __errcode

// LIBRARY: LEGORACERS2 0x521fd1
// __set_exp

// LIBRARY: LEGORACERS2 0x521ffa
// __sptype

// LIBRARY: LEGORACERS2 0x522054
// __decomp

// LIBRARY: LEGORACERS2 0x522115
// __copysign

// LIBRARY: LEGORACERS2 0x5221e5
// __ctrlfp

// LIBRARY: LEGORACERS2 0x52225e
// __frnd

// LIBRARY: LEGORACERS2 0x5227c7
// __errno

// LIBRARY: LEGORACERS2 0x5227d9
// __write

// LIBRARY: LEGORACERS2 0x522b9e
// __tolower_lk

// LIBRARY: LEGORACERS2 0x522fcf
// __ld12tod

// LIBRARY: LEGORACERS2 0x5231e0
// _strcpy

// LIBRARY: LEGORACERS2 0x5232d9
// __lseek

// LIBRARY: LEGORACERS2 0x5233b1
// __getbuf

// LIBRARY: LEGORACERS2 0x5233f5
// __isatty

// LIBRARY: LEGORACERS2 0x52341e
// _wctomb

// LIBRARY: LEGORACERS2 0x5235b0
// ___crtGetStringTypeA

// LIBRARY: LEGORACERS2 0x5236f9
// ___strgtold12

// LIBRARY: LEGORACERS2 0x523bca
// __ismbblead

// LIBRARY: LEGORACERS2 0x5250c0
// _D3DXLoadSurfaceFromMemory@40

// LIBRARY: LEGORACERS2 0x525413
// ??0CD3DXBlt@@QAE@XZ

// LIBRARY: LEGORACERS2 0x52541d
// ??1CD3DXBlt@@QAE@XZ

// LIBRARY: LEGORACERS2 0x528623
// ?Blt@CD3DXBlt@@QAEJPAUD3DX_BLT@@0K@Z

// LIBRARY: LEGORACERS2 0x51b2b9
// _pow

// LIBRARY: LEGORACERS2 0x51d197
// __startOneArgErrorHandling

// LIBRARY: LEGORACERS2 0x51d1f5
// __load_CW

// LIBRARY: LEGORACERS2 0x51d20c
// __convertTOStoQNaN

// LIBRARY: LEGORACERS2 0x51d225
// __fload_withFB

// LIBRARY: LEGORACERS2 0x51d28b
// __math_exit

// LIBRARY: LEGORACERS2 0x51ed7d
// __GetLinkerVersion

// LIBRARY: LEGORACERS2 0x5208a1
// ___old_sbh_find_block

// LIBRARY: LEGORACERS2 0x5208f8
// ___old_sbh_free_block

// LIBRARY: LEGORACERS2 0x52093d
// ___old_sbh_alloc_block

// LIBRARY: LEGORACERS2 0x520dd0
// _strchr

// LIBRARY: LEGORACERS2 0x5221c8
// __statfp

// LIBRARY: LEGORACERS2 0x5221d6
// __clrfp

// LIBRARY: LEGORACERS2 0x522208
// __set_statfp

// LIBRARY: LEGORACERS2 0x5226d3
// __lock_fhandle

// LIBRARY: LEGORACERS2 0x522732
// __unlock_fhandle

// LIBRARY: LEGORACERS2 0x5227d0
// ___doserrno

// LIBRARY: LEGORACERS2 0x52283e
// __write_lk

// LIBRARY: LEGORACERS2 0x522e63
// __ld12cvt

// LIBRARY: LEGORACERS2 0x5231f0
// _strcat

// LIBRARY: LEGORACERS2 0x52333e
// __lseek_lk

// LIBRARY: LEGORACERS2 0x523477
// __wctomb_lk

// LIBRARY: LEGORACERS2 0x523fe4
// ___initmbctable

// LIBRARY: LEGORACERS2 0x524000
// _strtol

// LIBRARY: LEGORACERS2 0x52421c
// ___crtMessageBoxA

// LIBRARY: LEGORACERS2 0x52447a
// __matherr

// LIBRARY: LEGORACERS2 0x52482a
// ___mtold12

// LIBRARY: LEGORACERS2 0x524da4
// ___multtenpow12

// LIBRARY: LEGORACERS2 0x5256fe
// ?BltTriangle2D@CD3DXBlt@@IAEJXZ

// LIBRARY: LEGORACERS2 0x525ab4
// ?BltTriangle3D@CD3DXBlt@@IAEJXZ

// LIBRARY: LEGORACERS2 0x526fa7
// ?BltSame@CD3DXBlt@@IAEJXZ

// LIBRARY: LEGORACERS2 0x5270d9
// ?BltCopy@CD3DXBlt@@IAEJXZ

// LIBRARY: LEGORACERS2 0x52717b
// ?BltNone@CD3DXBlt@@IAEJXZ

// LIBRARY: LEGORACERS2 0x5272f0
// ?BltPoint@CD3DXBlt@@IAEJXZ

// LIBRARY: LEGORACERS2 0x527486
// ?BltBox2D@CD3DXBlt@@IAEJXZ

// LIBRARY: LEGORACERS2 0x52781b
// ?BltBox3D@CD3DXBlt@@IAEJXZ

// LIBRARY: LEGORACERS2 0x527c95
// ?BltLinear2D@CD3DXBlt@@IAEJXZ

// LIBRARY: LEGORACERS2 0x527fd6
// ?BltLinear3D@CD3DXBlt@@IAEJXZ

// LIBRARY: LEGORACERS2 0x52b81d
// ?Create@CD3DXCodec@@SAPAV1@PAUD3DX_BLT@@@Z

// LIBRARY: LEGORACERS2 0x51d180
// __startTwoArgErrorHandling

// LIBRARY: LEGORACERS2 0x51d1e0
// __twoToTOS

// LIBRARY: LEGORACERS2 0x51d2c9
// __check_range_exit

// __pi_by_2_to_61: orig address derived, the 0x40 bytes at 0x53788a are identical to ours at 0x537e4a
// GLOBAL: LEGORACERS2 0x53788a
extern double __pi_by_2_to_61;

// __piby2 sits at the same address in both images after the liblink data alignment
// GLOBAL: LEGORACERS2 0x54e66a
extern long double __piby2;

// __fptrap: the pointer cell 0x54e640 holds this address in the original
// LIBRARY: LEGORACERS2 0x5232d0
// __fptrap

// LIBRARY: LEGORACERS2 0x5207df
// ___old_sbh_decommit_pages

// LIBRARY: LEGORACERS2 0x520b45
// ___old_sbh_alloc_block_from_page

// LIBRARY: LEGORACERS2 0x520c69
// ___old_sbh_resize_block

// LIBRARY: LEGORACERS2 0x521097
// __powhlp

// LIBRARY: LEGORACERS2 0x522691
// __get_osfhandle

// LIBRARY: LEGORACERS2 0x522754
// __dosmaperr

// LIBRARY: LEGORACERS2 0x522d08
// __RoundMan

// LIBRARY: LEGORACERS2 0x522d94
// __CopyMan

// LIBRARY: LEGORACERS2 0x522daf
// __FillZeroMan

// LIBRARY: LEGORACERS2 0x522dbb
// __IsZeroMan

// LIBRARY: LEGORACERS2 0x522dd6
// __ShrMan

// LIBRARY: LEGORACERS2 0x5234e0
// __87except

// LIBRARY: LEGORACERS2 0x523c0c
// __setmbcp

// LIBRARY: LEGORACERS2 0x524771
// ___add_12

// LIBRARY: LEGORACERS2 0x5247cf
// ___shl_12

// LIBRARY: LEGORACERS2 0x524b84
// ___ld12mul

// LIBRARY: LEGORACERS2 0x52543b
// ??1TF_Row@@QAE@XZ

// LIBRARY: LEGORACERS2 0x525f8b
// ?BltSame_DXTn@CD3DXBlt@@IAEJXZ

// LIBRARY: LEGORACERS2 0x52610c
// ?BltBox2D_A8R8G8B8@CD3DXBlt@@IAEJXZ

// LIBRARY: LEGORACERS2 0x52626a
// ?BltBox2D_X8R8G8B8@CD3DXBlt@@IAEJXZ

// LIBRARY: LEGORACERS2 0x526386
// ?BltBox2D_R5G6B5@CD3DXBlt@@IAEJXZ

// LIBRARY: LEGORACERS2 0x5264d6
// ?BltBox2D_X1R5G5B5@CD3DXBlt@@IAEJXZ

// LIBRARY: LEGORACERS2 0x5265fa
// ?BltBox2D_A1R5G5B5@CD3DXBlt@@IAEJXZ

// LIBRARY: LEGORACERS2 0x526749
// ?BltBox2D_A4R4G4B4@CD3DXBlt@@IAEJXZ

// LIBRARY: LEGORACERS2 0x52689c
// ?BltBox2D_R3G3B2@CD3DXBlt@@IAEJXZ

// LIBRARY: LEGORACERS2 0x5269db
// ?BltBox2D_A8@CD3DXBlt@@IAEJXZ

// LIBRARY: LEGORACERS2 0x526a76
// ?BltBox2D_A8R3G3B2@CD3DXBlt@@IAEJXZ

// LIBRARY: LEGORACERS2 0x526bc2
// ?BltBox2D_X4R4G4B4@CD3DXBlt@@IAEJXZ

// LIBRARY: LEGORACERS2 0x526ce3
// ?BltBox2D_A8P8@CD3DXBlt@@IAEJXZ
// (identical-code fold: P8 / A8P8 / one more share this address; the linker's public name flips with our .text layout - lib1, pad6)

// LIBRARY: LEGORACERS2 0x526ce9
// ?BltBox2D_A8L8@CD3DXBlt@@IAEJXZ

// LIBRARY: LEGORACERS2 0x526e35
// ?BltBox2D_A4L4@CD3DXBlt@@IAEJXZ

// Vtables of the D3DX codec classes (stored as immediates by the compared constructors and by Create).

// VTABLE: LEGORACERS2 0x5384a0
// class CD3DXCodec

// VTABLE: LEGORACERS2 0x538514
// class CD3DXCodecYUV

// VTABLE: LEGORACERS2 0x538554
// class CD3DXCodecDXT

// VTABLE: LEGORACERS2 0x538560
// class CD3DXCodec_R8G8B8

// VTABLE: LEGORACERS2 0x53856c
// class CD3DXCodec_A8R8G8B8

// VTABLE: LEGORACERS2 0x538578
// class CD3DXCodec_X8R8G8B8

// VTABLE: LEGORACERS2 0x538584
// class CD3DXCodec_R5G6B5

// VTABLE: LEGORACERS2 0x538590
// class CD3DXCodec_X1R5G5B5

// VTABLE: LEGORACERS2 0x53859c
// class CD3DXCodec_A1R5G5B5

// VTABLE: LEGORACERS2 0x5385a8
// class CD3DXCodec_A4R4G4B4

// VTABLE: LEGORACERS2 0x5385b4
// class CD3DXCodec_R3G3B2

// VTABLE: LEGORACERS2 0x5385c0
// class CD3DXCodec_A8

// VTABLE: LEGORACERS2 0x5385cc
// class CD3DXCodec_A8R3G3B2

// VTABLE: LEGORACERS2 0x5385d8
// class CD3DXCodec_X4R4G4B4

// VTABLE: LEGORACERS2 0x5385e4
// class CD3DXCodec_A8P8

// VTABLE: LEGORACERS2 0x5385f0
// class CD3DXCodec_P8

// VTABLE: LEGORACERS2 0x5385fc
// class CD3DXCodec_L8

// VTABLE: LEGORACERS2 0x538608
// class CD3DXCodec_A8L8

// VTABLE: LEGORACERS2 0x538614
// class CD3DXCodec_A4L4

// VTABLE: LEGORACERS2 0x538620
// class CD3DXCodec_V8U8

// VTABLE: LEGORACERS2 0x53862c
// class CD3DXCodec_L6V5U5

// VTABLE: LEGORACERS2 0x538638
// class CD3DXCodec_X8L8V8U8

// VTABLE: LEGORACERS2 0x538644
// class CD3DXCodec_Q8W8V8U8

// VTABLE: LEGORACERS2 0x538650
// class CD3DXCodec_V16U16

// VTABLE: LEGORACERS2 0x53865c
// class CD3DXCodec_W11V11U10

// VTABLE: LEGORACERS2 0x538668
// class CD3DXCodec_UYVY

// VTABLE: LEGORACERS2 0x538674
// class CD3DXCodec_YUY2

// VTABLE: LEGORACERS2 0x538680
// class CD3DXCodec_DXT1

// VTABLE: LEGORACERS2 0x53868c
// class CD3DXCodec_DXT2

// VTABLE: LEGORACERS2 0x538698
// class CD3DXCodec_DXT3

// VTABLE: LEGORACERS2 0x5386a4
// class CD3DXCodec_DXT4

// VTABLE: LEGORACERS2 0x5386b0
// class CD3DXCodec_DXT5

// LIBRARY: LEGORACERS2 0x52ae97
// ?Encode@CD3DXCodecYUV@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x52af0f
// ?Decode@CD3DXCodecYUV@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x52b669
// ?Encode@CD3DXCodecDXT@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x52b6ef
// ?Decode@CD3DXCodecDXT@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x528735
// ??1CD3DXCodec@@UAE@XZ

// LIBRARY: LEGORACERS2 0x528a93
// ??GD3DXCOLOR@@QBE?AU0@ABU0@@Z

// LIBRARY: LEGORACERS2 0x528cf7
// ?ColorKey@CD3DXCodec@@IAEXPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x52abc6
// ?Fetch@CD3DXCodecYUV@@QAEJIIH@Z

// LIBRARY: LEGORACERS2 0x52b3c2
// ?Fetch@CD3DXCodecDXT@@QAEJIIH@Z

// LIBRARY: LEGORACERS2 0x52b784
// ??1CD3DXCodecYUV@@UAE@XZ

// LIBRARY: LEGORACERS2 0x52b7c9
// ??1CD3DXCodecDXT@@UAE@XZ

// LIBRARY: LEGORACERS2 0x52a9d3
// ?Commit@CD3DXCodecYUV@@QAEJXZ

// LIBRARY: LEGORACERS2 0x52b095
// ?Commit@CD3DXCodecDXT@@QAEJXZ

// LIBRARY: LEGORACERS2 0x52bf10
// ?XXDecodeBlockRGB@@YAXPAUS3TCBlockRGB@@QAUS3TC_COLOR@@@Z

// LIBRARY: LEGORACERS2 0x52c857
// ?DecodeBlockAlpha4@@YAXPAUS3TCBlockAlpha4@@QAUS3TC_COLOR@@@Z

// LIBRARY: LEGORACERS2 0x52c8a5
// ?DecodeBlockAlpha3@@YAXPAUS3TCBlockAlpha3@@QAUS3TC_COLOR@@@Z

// LIBRARY: LEGORACERS2 0x52bea7
// ?XXEncodeBlockRGB@@YAXQAUS3TC_COLOR@@PAUS3TCBlockRGB@@@Z

// LIBRARY: LEGORACERS2 0x52c76e
// ?DecodeBlockRGB@@YAXPAUS3TCBlockRGB@@QAUS3TC_COLOR@@@Z

// LIBRARY: LEGORACERS2 0x52c9d7
// ?EncodeBlockAlpha4@@YAXQAUS3TC_COLOR@@PAUS3TCBlockAlpha4@@@Z

// LIBRARY: LEGORACERS2 0x52ca30
// ?EncodeBlockAlpha3@@YAXQAUS3TC_COLOR@@PAUS3TCBlockAlpha3@@@Z

// GLOBAL: LEGORACERS2 0x52cb90
extern char _c_rgodfDIMouse[112];

// LIBRARY: LEGORACERS2 0x52c2d7
// ?EncodeBlockRGBColorKey@@YAXQAUS3TC_COLOR@@PAUS3TCBlockRGB@@U1@2@Z

// LIBRARY: LEGORACERS2 0x52c9a5
// ?EncodeBlockRGB@@YAXQAUS3TC_COLOR@@PAUS3TCBlockRGB@@@Z

// LIBRARY: LEGORACERS2 0x528795
// ?Decode@CD3DXCodec_V8U8@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x5287fe
// ?Decode@CD3DXCodec_L6V5U5@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x528894
// ?Decode@CD3DXCodec_X8L8V8U8@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x52890c
// ?Decode@CD3DXCodec_Q8W8V8U8@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x52898a
// ?Decode@CD3DXCodec_V16U16@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x5289f4
// ?Decode@CD3DXCodec_W11V11U10@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x528d67
// ?Encode@CD3DXCodec_R8G8B8@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x528e28
// ?Encode@CD3DXCodec_A8R8G8B8@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x528f21
// ?Encode@CD3DXCodec_X8R8G8B8@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x528ff8
// ?Encode@CD3DXCodec_R5G6B5@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x5290cf
// ?Encode@CD3DXCodec_X1R5G5B5@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x5291a6
// ?Encode@CD3DXCodec_A1R5G5B5@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x529299
// ?Encode@CD3DXCodec_A4R4G4B4@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x529392
// ?Encode@CD3DXCodec_R3G3B2@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x529463
// ?Encode@CD3DXCodec_A8@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x5294e5
// ?Encode@CD3DXCodec_A8R3G3B2@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x5295de
// ?Encode@CD3DXCodec_X4R4G4B4@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x5296b5
// ?Encode@CD3DXCodec_A8P8@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x5297b2
// ?Encode@CD3DXCodec_P8@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x52986c
// ?Encode@CD3DXCodec_L8@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x52990a
// ?Encode@CD3DXCodec_A8L8@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x5299da
// ?Encode@CD3DXCodec_A4L4@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x529aa2
// ?Encode@CD3DXCodec_V8U8@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x529b52
// ?Encode@CD3DXCodec_L6V5U5@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x529c31
// ?Encode@CD3DXCodec_X8L8V8U8@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x529d18
// ?Encode@CD3DXCodec_Q8W8V8U8@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x529e29
// ?Encode@CD3DXCodec_V16U16@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x529eda
// ?Encode@CD3DXCodec_W11V11U10@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x529fc6
// ?Decode@CD3DXCodec_R8G8B8@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x52a052
// ?Decode@CD3DXCodec_A8R8G8B8@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x52a0f4
// ?Decode@CD3DXCodec_X8R8G8B8@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x52a18c
// ?Decode@CD3DXCodec_R5G6B5@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x52a231
// ?Decode@CD3DXCodec_X1R5G5B5@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x52a2d3
// ?Decode@CD3DXCodec_A1R5G5B5@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x52a383
// ?Decode@CD3DXCodec_A4R4G4B4@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x52a432
// ?Decode@CD3DXCodec_R3G3B2@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x52a4d4
// ?Decode@CD3DXCodec_A8@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x52a546
// ?Decode@CD3DXCodec_A8R3G3B2@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x52a5f8
// ?Decode@CD3DXCodec_X4R4G4B4@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x52a697
// ?Decode@CD3DXCodec_A8P8@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x52a71e
// ?Decode@CD3DXCodec_P8@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x52a782
// ?Decode@CD3DXCodec_L8@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x52a7f0
// ?Decode@CD3DXCodec_A8L8@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x52a879
// ?Decode@CD3DXCodec_A4L4@@UAEXIIPAUD3DXCOLOR@@@Z

// LIBRARY: LEGORACERS2 0x528af2
// ??0CD3DXCodec@@IAE@PAUD3DX_BLT@@IK@Z

// LIBRARY: LEGORACERS2 0x52a902
// ??0CD3DXCodecYUV@@QAE@PAUD3DX_BLT@@@Z

// LIBRARY: LEGORACERS2 0x52af7e
// ??0CD3DXCodecDXT@@QAE@PAUD3DX_BLT@@@Z

// LIBRARY: LEGORACERS2 0x52e238
// __EH_prolog

// LIBRARY: LEGORACERS2 0x520789
// ___old_sbh_release_region

// LIBRARY: LEGORACERS2 0x5211c7
// __d_inttype

// LIBRARY: LEGORACERS2 0x522c69
// __ZeroTail

// LIBRARY: LEGORACERS2 0x522cb2
// __IncMan

// LIBRARY: LEGORACERS2 0x524750
// ___addl

// LIBRARY: LEGORACERS2 0x5247fd
// ___shr_12

// LIBRARY: LEGORACERS2 0x52873f
// ??0D3DXCOLOR@@QAE@K@Z

// LIBRARY: LEGORACERS2 0x522136
// __fpclass

// LIBRARY: LEGORACERS2 0x51a85d
// __NLG_Dispatch

// LIBRARY: LEGORACERS2 0x51d2b5
// __check_overflow_exit

// Out of line in the original: the slot points at the extern return-0.0f body (D39).
