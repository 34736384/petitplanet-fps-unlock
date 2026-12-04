#include "Memory.h"
#include <algorithm>
#include <cstring>

namespace Memory
{
	namespace
	{
		constexpr uint64_t Rel32Reach = 0x7FF00000;
		constexpr DWORD ProtectionMask = 0xFF;
	}

	bool SafeRead(const void* address, void* buffer, size_t size)
	{
		__try
		{
			std::memcpy(buffer, address, size);
			return true;
		}
		__except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
		{
			return false;
		}
	}

	std::wstring GetModulePath(HMODULE hModule)
	{
		std::wstring path(MAX_PATH, L'\0');
		while (true)
		{
			const auto nChars = GetModuleFileNameW(hModule, path.data(), static_cast<DWORD>(path.size()));
			if (nChars == 0)
				return {};

			if (nChars < path.size())
			{
				path.resize(nChars);
				return path;
			}

			path.resize(path.size() * 2);
		}
	}

	std::span<uint8_t> GetSection(HMODULE hModule, std::string_view name)
	{
		if (!hModule)
			return {};

		const auto imageBase = reinterpret_cast<uint8_t*>(hModule);
		const auto dosHeader = reinterpret_cast<PIMAGE_DOS_HEADER>(imageBase);
		const auto ntHeaders = reinterpret_cast<PIMAGE_NT_HEADERS>(imageBase + dosHeader->e_lfanew);

		for (const auto& section : std::span{ IMAGE_FIRST_SECTION(ntHeaders), ntHeaders->FileHeader.NumberOfSections })
		{
			const auto sectionName = std::string_view(reinterpret_cast<const char*>(section.Name),
				strnlen_s(reinterpret_cast<const char*>(section.Name), IMAGE_SIZEOF_SHORT_NAME));
			if (sectionName == name)
				return { imageBase + section.VirtualAddress, section.Misc.VirtualSize };
		}

		return {};
	}

	bool IsInsideModule(HMODULE hModule, const void* address)
	{
		if (!hModule)
			return false;

		const auto imageBase = reinterpret_cast<const uint8_t*>(hModule);
		const auto dosHeader = reinterpret_cast<const IMAGE_DOS_HEADER*>(imageBase);
		const auto ntHeaders = reinterpret_cast<const IMAGE_NT_HEADERS*>(imageBase + dosHeader->e_lfanew);
		const auto p = static_cast<const uint8_t*>(address);
		return p >= imageBase && p < imageBase + ntHeaders->OptionalHeader.SizeOfImage;
	}

	bool IsWritable(const void* address)
	{
		MEMORY_BASIC_INFORMATION mbi{};
		if (!VirtualQuery(address, &mbi, sizeof(mbi)) || mbi.State != MEM_COMMIT)
			return false;

		const auto protect = mbi.Protect & ProtectionMask;
		return protect == PAGE_READWRITE || protect == PAGE_WRITECOPY ||
			protect == PAGE_EXECUTE_READWRITE || protect == PAGE_EXECUTE_WRITECOPY;
	}

	uint8_t* AllocateNearPage(uint8_t* desiredAddress, size_t size, DWORD protect)
	{
		SYSTEM_INFO sysInfo{};
		GetSystemInfo(&sysInfo);

		const uint64_t granularity = sysInfo.dwAllocationGranularity;
		const uint64_t target = reinterpret_cast<uint64_t>(desiredAddress);
		const uint64_t sysMin = reinterpret_cast<uint64_t>(sysInfo.lpMinimumApplicationAddress);
		const uint64_t sysMax = reinterpret_cast<uint64_t>(sysInfo.lpMaximumApplicationAddress);

		const uint64_t minAddr = std::max(target > Rel32Reach ? target - Rel32Reach : 0, sysMin);
		const uint64_t maxAddr = std::min(target + Rel32Reach, sysMax);
		const uint64_t start = target & ~(granularity - 1);

		for (uint64_t offset = granularity; ; offset += granularity)
		{
			const bool highValid = start + offset < maxAddr;
			const bool lowValid = start > offset && start - offset >= minAddr;
			if (!highValid && !lowValid)
				break;

			if (highValid)
			{
				if (const auto p = VirtualAlloc(reinterpret_cast<void*>(start + offset), size, MEM_COMMIT | MEM_RESERVE, protect))
					return static_cast<uint8_t*>(p);
			}

			if (lowValid)
			{
				if (const auto p = VirtualAlloc(reinterpret_cast<void*>(start - offset), size, MEM_COMMIT | MEM_RESERVE, protect))
					return static_cast<uint8_t*>(p);
			}
		}

		return nullptr;
	}
}
