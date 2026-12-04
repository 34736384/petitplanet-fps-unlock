#include <Windows.h>
#include "Error.h"
#include "Framerate.h"
#include "Game.h"
#include "Guards.h"
#include "Ipc.h"
#include "Memory.h"
#include "MobileUI.h"

#pragma comment(lib, "ntdll.lib")

EXTERN_C LONG NTAPI LdrAddRefDll(ULONG Flags, PVOID BaseAddress);

namespace
{
	constexpr ULONG LdrAddRefDllPin = 1;
	constexpr DWORD UpdateIntervalMs = 62;
}

DWORD __stdcall ThreadProc(LPVOID lpParameter)
{
	const auto processPath = Memory::GetModulePath(nullptr);
	if (!Game::IsGameProcess(processPath))
		return 0;

	Game::SetDirectory(processPath.substr(0, processPath.find_last_of(L'\\')));
	SetCurrentDirectoryW(Game::Directory().c_str());

	LdrAddRefDll(LdrAddRefDllPin, lpParameter);

	const auto hMapFile = HandleGuard(OpenFileMappingW(FILE_MAP_READ | FILE_MAP_WRITE, FALSE, Ipc::SharedMemoryName), CloseHandle);
	if (!hMapFile)
	{
		Error::ShowWin32(L"OpenFileMappingW");
		return 0;
	}

	const auto lpView = MappedMemoryGuard(MapViewOfFile(hMapFile, FILE_MAP_READ | FILE_MAP_WRITE, 0, 0, sizeof(Ipc::Data)), UnmapViewOfFile);
	if (!lpView)
	{
		Error::ShowWin32(L"MapViewOfFile");
		return 0;
	}

	const auto ipcData = static_cast<volatile Ipc::Data*>(lpView.Get());

	const auto pFramerate = Framerate::Find();
	if (!pFramerate)
	{
		ipcData->State = Ipc::Status::Error;
		return 0;
	}

	ipcData->State = Ipc::Status::Ready;

	while (true)
	{
		*reinterpret_cast<volatile int32_t*>(pFramerate) = Framerate::GetTarget(ipcData);
		MobileUI::Update(ipcData->UseMobileUI);
		Sleep(UpdateIntervalMs);
	}
}

BOOL __stdcall DllMain(HINSTANCE hInstance, DWORD fdwReason, LPVOID)
{
	if (fdwReason == DLL_PROCESS_ATTACH)
	{
		DisableThreadLibraryCalls(hInstance);
		if (const auto hThread = CreateThread(nullptr, 0, ThreadProc, hInstance, 0, nullptr))
			CloseHandle(hThread);
	}

	return TRUE;
}

EXTERN_C __declspec(dllexport) LRESULT __stdcall WndProc(int code, WPARAM wParam, LPARAM lParam)
{
	return CallNextHookEx(nullptr, code, wParam, lParam);
}
