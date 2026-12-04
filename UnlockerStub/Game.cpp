#include "Game.h"
#include <format>
#include <utility>
#include "Memory.h"

namespace Game
{
	namespace
	{
		constexpr std::string_view UnityWindowClass = "UnityWndClass";
		constexpr std::string_view Il2CppSection = "il2cpp";
		constexpr std::string_view TextSection = ".text";
		constexpr DWORD ModulePollIntervalMs = 100;

		std::wstring GameDirectory;
		HWND MainWindow = nullptr;

		HWND FindMainWindow()
		{
			HWND result = nullptr;
			EnumWindows([](HWND hwnd, LPARAM lParam) -> BOOL
			{
				DWORD pid = 0;
				GetWindowThreadProcessId(hwnd, &pid);
				if (pid != GetCurrentProcessId())
					return TRUE;

				char className[64]{};
				const auto length = GetClassNameA(hwnd, className, sizeof(className));
				if (std::string_view(className, length) != UnityWindowClass)
					return TRUE;

				*reinterpret_cast<HWND*>(lParam) = hwnd;
				return FALSE;
			}, reinterpret_cast<LPARAM>(&result));

			return result;
		}
	}

	bool IsGameProcess(std::wstring_view processPath)
	{
		const auto fileName = processPath.substr(processPath.find_last_of(L'\\') + 1);
		return CompareStringOrdinal(fileName.data(), static_cast<int>(fileName.size()),
			ExeName.data(), static_cast<int>(ExeName.size()), TRUE) == CSTR_EQUAL;
	}

	void SetDirectory(std::wstring directory)
	{
		GameDirectory = std::move(directory);
	}

	const std::wstring& Directory()
	{
		return GameDirectory;
	}

	HMODULE AcquireLoadedModule(std::wstring_view name)
	{
		if (!GetModuleHandleW(std::wstring(name).c_str()))
			return nullptr;

		return LoadLibraryW(std::format(L"{}\\{}", GameDirectory, name).c_str());
	}

	HMODULE WaitForModule(std::wstring_view name, DWORD timeoutMs)
	{
		const auto start = GetTickCount64();
		while (GetTickCount64() - start < timeoutMs)
		{
			if (const auto hModule = AcquireLoadedModule(name))
				return hModule;
			Sleep(ModulePollIntervalMs);
		}
		return nullptr;
	}

	std::span<uint8_t> GetCodeSection(HMODULE hModule)
	{
		const auto section = Memory::GetSection(hModule, Il2CppSection);
		return section.empty() ? Memory::GetSection(hModule, TextSection) : section;
	}

	bool IsInBackground()
	{
		if (!MainWindow || !IsWindow(MainWindow))
			MainWindow = FindMainWindow();

		return MainWindow && GetForegroundWindow() != MainWindow;
	}
}
