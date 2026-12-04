#pragma once
#include <Windows.h>

template<typename T, typename Func>
class MemoryGuard
{
	T pResource;
	Func pFree;
public:
	MemoryGuard(T pAddress, Func pFunc) : pResource(pAddress), pFree(pFunc) {}
	~MemoryGuard() { if (*this) pFree(pResource); }
	MemoryGuard(const MemoryGuard&) = delete;
	MemoryGuard& operator=(const MemoryGuard&) = delete;
	operator T() const { return pResource; }
	T Get() const { return pResource; }
	explicit operator bool() const { return pResource != nullptr && pResource != INVALID_HANDLE_VALUE; }
};

using HandleGuard = MemoryGuard<HANDLE, decltype(&CloseHandle)>;
using MappedMemoryGuard = MemoryGuard<LPVOID, decltype(&UnmapViewOfFile)>;
