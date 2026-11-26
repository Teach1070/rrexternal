// this source is from NewReality a discord server with 1500+ sources: discord.gg/newreality
#pragma message("NewReality Source Archive: discord.gg/newreality")
#pragma once
#pragma once
#pragma once

#include <Windows.h>
#include <intrin.h>
#include "config.h"
// [NewReality] discord.gg/newreality
#pragma intrinsic(_ReturnAddress)

#define SLog(text) 

struct ProtectedFunction {
	void* address;
	size_t size;
	BYTE lastXor;
	bool crypted;
};
extern int funcCount;
extern ProtectedFunction functions[50];
void addFunc(ProtectedFunction func);
void unsafe_unprotect(int index);
void unsafe_protect(int index);
int GetFunctionIndex(void* FunctionAddress);
void Unprotect(void* FunctionAddress);
void Protect(void* FunctionAddress);
void XOR(BYTE* data, size_t size, BYTE XOR_KEY = STRING_XOR_KEY);
void ProtectedSleep(int ms);