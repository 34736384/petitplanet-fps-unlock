#include "Framerate.h"
#include <Windows.h>
#include <algorithm>
#include <format>
#include "Code.h"
#include "Error.h"
#include "Game.h"
#include "Memory.h"
#include "Pattern.h"

namespace Framerate
{
	namespace
	{
		constexpr int32_t MinFramerate = 10;
		constexpr int32_t MaxFramerate = 1000;
		constexpr int32_t UnlimitedFramerate = 0;
		constexpr int32_t PowerSaveFramerate = 10;

		constexpr DWORD WaitTimeoutMs = 120'000;
		constexpr DWORD PollIntervalMs = 100;

		constexpr std::string_view TextSection = ".text";
		constexpr auto UnityPlayerPattern = "8B 05 ? ? ? ? 3B 81";
		constexpr size_t MovEaxRipDisp = 2;
		constexpr size_t MovEaxRipLength = 6;

		constexpr const char* SetTargetFrameRatePatterns[] = {
			"B9 FF FF FF FF FF 15 ? ? ? ? 48 8B 0D ? ? ? ? E8",
			"B9 3C 00 00 00 FF 15 ? ? ? ? 48 89 35",
		};
		constexpr size_t IcallOffset = 5;
		constexpr size_t CallRipDisp = 2;
		constexpr size_t CallRipLength = 6;

		constexpr uint8_t MovRipEcx[] = { 0x89, 0x0D };
		constexpr size_t MovRipEcxDisp = 2;
		constexpr size_t MovRipEcxLength = 6;

		int32_t* FindInUnityPlayer(HMODULE hUnityPlayer)
		{
			const auto results = Pattern::ScanAll(Memory::GetSection(hUnityPlayer, TextSection), UnityPlayerPattern);
			if (results.empty())
				return nullptr;

			const auto pFramerate = reinterpret_cast<int32_t*>(Code::ResolveRelative(results.front(), MovEaxRipDisp, MovEaxRipLength));
			if (!Memory::IsInsideModule(hUnityPlayer, pFramerate) || !Memory::IsWritable(pFramerate))
				return nullptr;

			return pFramerate;
		}

		int32_t* FindInGameAssembly()
		{
			const auto hGameAssembly = Game::WaitForModule(L"GameAssembly.dll", WaitTimeoutMs);
			if (!hGameAssembly)
				return nullptr;

			const auto codeSection = Game::GetCodeSection(hGameAssembly);
			for (const auto pattern : SetTargetFrameRatePatterns)
			{
				for (const auto match : Pattern::ScanAll(codeSection, pattern))
				{
					const auto slot = reinterpret_cast<uint8_t* volatile*>(Code::ResolveRelative(match + IcallOffset, CallRipDisp, CallRipLength));
					if (!Memory::IsInsideModule(hGameAssembly, const_cast<uint8_t**>(slot)))
						continue;

					const auto start = GetTickCount64();
					while (!*slot && GetTickCount64() - start < WaitTimeoutMs)
						Sleep(PollIntervalMs);

					const auto setter = Code::FollowJumps(*slot);
					if (!setter || setter[0] != MovRipEcx[0] || setter[1] != MovRipEcx[1])
						continue;

					const auto pFramerate = reinterpret_cast<int32_t*>(Code::ResolveRelative(setter, MovRipEcxDisp, MovRipEcxLength));
					if (Memory::IsWritable(pFramerate))
						return pFramerate;
				}
			}

			return nullptr;
		}
	}

	int32_t* Find()
	{
		const auto unityPlayerPath = std::format(L"{}\\UnityPlayer.dll", Game::Directory());
		if (const auto hUnityPlayer = LoadLibraryW(unityPlayerPath.c_str()))
		{
			if (const auto pFramerate = FindInUnityPlayer(hUnityPlayer))
				return pFramerate;
		}
		else
		{
			Error::ShowWin32(std::format(L"LoadLibraryW({})", unityPlayerPath));
		}

		if (const auto pFramerate = FindInGameAssembly())
			return pFramerate;

		Error::Show(L"Failed to find the frame rate variable (outdated pattern).\n"
			L"Neither the UnityPlayer.dll pattern nor the GameAssembly.dll fallback matched.");
		return nullptr;
	}

	int32_t GetTarget(const volatile Ipc::Data* ipcData)
	{
		const int32_t requested = ipcData->Framerate;

		if (ipcData->PowerSave && Game::IsInBackground())
			return PowerSaveFramerate;

		if (requested <= 0)
			return UnlimitedFramerate;

		return std::clamp(requested, MinFramerate, MaxFramerate);
	}
}
