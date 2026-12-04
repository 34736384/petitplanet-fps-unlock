#pragma once
#include <Windows.h>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace Memory
{
	template<typename T>
	T Read(const volatile void* address)
	{
		return *static_cast<const volatile T*>(address);
	}

	template<typename T>
	void Write(volatile void* address, T value)
	{
		*static_cast<volatile T*>(address) = value;
	}

	bool SafeRead(const void* address, void* buffer, size_t size);

	template<typename T>
	bool SafeRead(const void* address, T& value)
	{
		return SafeRead(address, &value, sizeof(T));
	}

	std::wstring GetModulePath(HMODULE hModule);
	std::span<uint8_t> GetSection(HMODULE hModule, std::string_view name);
	bool IsInsideModule(HMODULE hModule, const void* address);
	bool IsWritable(const void* address);
	uint8_t* AllocateNearPage(uint8_t* desiredAddress, size_t size, DWORD protect);
}
