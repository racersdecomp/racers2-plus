#ifndef NVR_SYSTEM_H
#define NVR_SYSTEM_H

// Unit 0x4c1cb0 - 0x4c1d80: the save-device (NVR, memory card) interface (PS2 cNVRInterface: the same thirteen
// slots, the base vtable all pure after the destructor) and the PC implementation, which does nothing (PS2 name
// cPS2NVRInterface kept). Its only instance is the function-local static of GetNVRSystem.
// The slot parameter types are what the implementations' ret sizes show; PS2 passes an sResource*.

// VTABLE: LEGORACERS2 0x5364c0
// SIZE 0x04
class cNVRInterface {
public:
	virtual ~cNVRInterface() {}                                       // 0x00
	virtual void OnBootCheck(int) = 0;                                 // 0x04
	virtual int CreateResource(const char*, const char*, const char*, int, int, const char*) = 0; // 0x08 (PS2: three names, two ints, a title)
	virtual void DestroyResource(int) = 0;                                 // 0x0c
	virtual int GetNVRStatusInfo(int, int, int, int) = 0;                   // 0x10
	virtual void InterrorgateNVRDevice(int, int) = 0;                            // 0x14
	virtual void OpenNVRFile(int) = 0;                                 // 0x18
	virtual void SeekNVRFile(int, int, int) = 0;                       // 0x1c
	virtual void ReadNVRFile(int, int, int) = 0;                       // 0x20
	virtual void WriteNVRFile(int, int, int) = 0;                       // 0x24
	virtual void FormatNVRDevice(int) = 0;                                 // 0x28
	virtual void CloseNVRFile(int) = 0;                                 // 0x2c
	virtual void ResourceSync() = 0;                                    // 0x30

	static cNVRInterface* GetNVRSystem(); // the single PC implementation (a function-local static)
};

// The do-nothing implementation. The trivial slots share their bodies with other classes. DestroyResource (0x0c) is
// inline (0x403930); the other empty ones are defined in the .cpp (0x4ef550 ret 4, 0x489970 ret 8, 0x479030 ret).
// 0x1c, 0x20 and 0x24 all point at 0x4c1d20.
// VTABLE: LEGORACERS2 0x53648c
// SIZE 0x04
class cPS2NVRInterface : public cNVRInterface {
public:
	// PS2 class statics (12 and 66 bytes there); the PC never uses them, only the declarations are left: with them the
	// guard of GetNVRSystem takes its original .bss place. UNSURE-TYPE
	static const char ascii_table[];
	static const char ascii_k_table[];

	cPS2NVRInterface();

	void OnBootCheck(int);
	int CreateResource(const char*, const char*, const char*, int, int, const char*); // inline, NVR system.cpp
	// FUNCTION: LEGORACERS2 0x403930 FOLDED
	void DestroyResource(int) {}
	int GetNVRStatusInfo(int, int, int, int);
	void InterrorgateNVRDevice(int, int);
	void OpenNVRFile(int);
	void SeekNVRFile(int, int, int);
	void ReadNVRFile(int, int, int);
	void WriteNVRFile(int, int, int);
	void FormatNVRDevice(int);
	void CloseNVRFile(int);
	void ResourceSync();
};

#endif // NVR_SYSTEM_H
