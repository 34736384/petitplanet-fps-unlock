#pragma once
#include <Windows.h>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace Game
{
	constexpr std::wstring_view ExeName = L"PetitPlanet.exe";

	bool IsGameProcess(std::wstring_view processPath);
	void SetDirectory(std::wstring directory);
	const std::wstring& Directory();

	HMODULE AcquireLoadedModule(std::wstring_view name);
	HMODULE WaitForModule(std::wstring_view name, DWORD timeoutMs);
	std::span<uint8_t> GetCodeSection(HMODULE hModule);

	bool IsInBackground();
}
