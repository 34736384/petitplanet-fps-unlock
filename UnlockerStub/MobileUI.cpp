#include "MobileUI.h"
#include <Windows.h>
#include <atomic>
#include <cstring>
#include <format>
#include <map>
#include <set>
#include "Code.h"
#include "EntryHook.h"
#include "Error.h"
#include "Game.h"
#include "Memory.h"
#include "Pattern.h"

namespace MobileUI
{
	namespace
	{
		constexpr int32_t ControlModeTouchScreen = 0;
		constexpr int32_t ControlModeUnknown = -1;

		constexpr auto InitControlModePattern = "E8 ? ? ? ? 48 85 C0 74 ? 48 89 F1 48 89 C2 E8 ? ? ? ? 48 8B 4E";
		constexpr size_t InitControlModeApplyCall = 16;
		constexpr auto ChangeControlModePattern = "E8 ? ? ? ? 48 8B 46 ? 48 85 C0 74 ? 8B 70 ? 48 8B 0D ? ? ? ? 83 79 ? ? 0F 84";

		constexpr auto ApplyControlModeStorePattern = "8B ? ? 89 ? ? ? 00 00 48 89 ? ?";
		constexpr size_t StoreLoadModRM = 1;
		constexpr size_t StoreTypeModRM = 4;
		constexpr size_t StoreTypeDisp32 = 5;
		constexpr size_t StoreModeModRM = 11;
		constexpr size_t StoreModeDisp8 = 12;
		constexpr uint8_t ModDisp8 = 1;
		constexpr uint8_t ModDisp32 = 2;
		constexpr uint8_t RmSib = 4;

		struct FieldPattern
		{
			const char* Pattern;
			size_t FieldDisp8;
		};
		constexpr FieldPattern AutoChangeLayoutPatterns[] = {
			{ "48 8B 05 ? ? ? ? 48 85 C0 0F 84 ? ? ? ? 80 78 ? 01 75", 18 },
			{ "48 8B 05 ? ? ? ? 48 85 C0 74 ? 80 78 ? 01 75", 14 },
		};
		constexpr size_t MovRaxRipDisp = 3;
		constexpr size_t MovRaxRipLength = 7;

		constexpr size_t SearchWindow = 0x300;
		constexpr int MinLateUpdateReferences = 2;

		using GetControlModeFn = uint8_t*(__fastcall*)(uint8_t* inputManager, int32_t type, void* methodInfo);
		using ApplyControlModeFn = void(__fastcall*)(uint8_t* inputManager, uint8_t* controlMode, void* methodInfo);
		using LateUpdateControlModeFn = void(__fastcall*)(uint8_t* inputManager, void* methodInfo);

		struct
		{
			GetControlModeFn GetControlMode;
			ApplyControlModeFn ApplyControlMode;
			uint8_t* LateUpdateControlMode;
		} Methods{};

		struct
		{
			uint8_t** GameManagerInstance;
			ptrdiff_t AutoChangeLayout;
			ptrdiff_t CurrentModeType;
			ptrdiff_t CurrentMode;
		} Fields{};

		enum class HookError : int32_t
		{
			None,
			TouchModeMissing,
		};

		EntryHook Hook;

		std::atomic<bool> Armed = false;
		std::atomic<bool> WantMobile = false;
		std::atomic<int32_t> PendingError = 0;
		std::atomic<uint8_t*> InputManager = nullptr;

		bool IsMobile = false;
		int32_t PreviousModeType = ControlModeUnknown;
		bool PreviousAutoChangeLayout = true;

		bool Resolved = false;
		bool Failed = false;

		uint8_t* GetGameManager()
		{
			uint8_t* gameManager = nullptr;
			return Memory::SafeRead(Fields.GameManagerInstance, gameManager) ? gameManager : nullptr;
		}

		void SetAutoChangeLayout(uint8_t* gameManager, bool value)
		{
			if (gameManager)
				Memory::Write<bool>(gameManager + Fields.AutoChangeLayout, value);
		}

		bool SwitchTo(uint8_t* inputManager, int32_t type)
		{
			if (Memory::Read<int32_t>(inputManager + Fields.CurrentModeType) == type)
				return true;

			const auto mode = Methods.GetControlMode(inputManager, type, nullptr);
			if (!mode)
				return false;

			Methods.ApplyControlMode(inputManager, mode, nullptr);
			return true;
		}

		void ApplyMobile(uint8_t* inputManager)
		{
			const auto gameManager = GetGameManager();

			if (!IsMobile)
			{
				PreviousModeType = Memory::Read<int32_t>(inputManager + Fields.CurrentModeType);
				PreviousAutoChangeLayout = !gameManager || Memory::Read<bool>(gameManager + Fields.AutoChangeLayout);
			}

			SetAutoChangeLayout(gameManager, false);

			if (!SwitchTo(inputManager, ControlModeTouchScreen))
			{
				SetAutoChangeLayout(gameManager, PreviousAutoChangeLayout);
				PendingError = static_cast<int32_t>(HookError::TouchModeMissing);
				return;
			}

			IsMobile = true;
		}

		void RestorePrevious(uint8_t* inputManager)
		{
			if (!IsMobile)
				return;

			SetAutoChangeLayout(GetGameManager(), PreviousAutoChangeLayout);

			if (PreviousModeType != ControlModeUnknown && PreviousModeType != ControlModeTouchScreen)
				SwitchTo(inputManager, PreviousModeType);

			IsMobile = false;
		}

		void __fastcall LateUpdateControlModeHook(uint8_t* inputManager, void* methodInfo)
		{
			if (!inputManager || !Memory::Read<uint8_t*>(inputManager + Fields.CurrentMode))
				return;

			if (WantMobile)
				ApplyMobile(inputManager);
			else
				RestorePrevious(inputManager);

			InputManager = inputManager;
			Hook.Uninstall();
			Armed.store(false, std::memory_order_release);

			Hook.Target<LateUpdateControlModeFn>()(inputManager, methodInfo);
		}

		uint8_t* FindApplyControlModeStores(uint8_t* applyControlMode)
		{
			const auto mod = [](uint8_t modRM) { return static_cast<uint8_t>(modRM >> 6); };
			const auto reg = [](uint8_t modRM) { return static_cast<uint8_t>((modRM >> 3) & 7); };
			const auto rm = [](uint8_t modRM) { return static_cast<uint8_t>(modRM & 7); };

			const auto window = std::span(Code::FollowJumps(applyControlMode), SearchWindow);
			for (const auto match : Pattern::ScanAll(window, ApplyControlModeStorePattern))
			{
				const uint8_t load = match[StoreLoadModRM];
				const uint8_t storeType = match[StoreTypeModRM];
				const uint8_t storeMode = match[StoreModeModRM];

				if (mod(load) != ModDisp8 || mod(storeType) != ModDisp32 || mod(storeMode) != ModDisp8 ||
					rm(load) == RmSib || rm(storeType) == RmSib || rm(storeMode) == RmSib ||
					reg(load) != reg(storeType) || rm(storeType) != rm(storeMode) || reg(storeMode) != rm(load))
					continue;

				int32_t currentModeType = 0;
				std::memcpy(&currentModeType, match + StoreTypeDisp32, sizeof(currentModeType));
				Fields.CurrentModeType = currentModeType;
				Fields.CurrentMode = match[StoreModeDisp8];
				return match;
			}
			return nullptr;
		}

		uint8_t* FindLateUpdateControlMode(std::span<uint8_t> code)
		{
			const auto applyControlMode = reinterpret_cast<uint8_t*>(Methods.ApplyControlMode);
			const auto getControlMode = reinterpret_cast<uint8_t*>(Methods.GetControlMode);
			uint8_t* const targets[] = { applyControlMode, getControlMode };

			std::map<uint8_t*, int> applyReferences;
			std::set<uint8_t*> getReferences;
			for (const auto& reference : Code::FindBranchReferences(code, targets))
			{
				const auto function = Code::GetFunctionStart(reference.Address);
				if (!function)
					continue;

				if (reference.Target == applyControlMode)
					++applyReferences[function];
				else
					getReferences.insert(function);
			}

			uint8_t* result = nullptr;
			for (const auto& [function, count] : applyReferences)
			{
				if (count < MinLateUpdateReferences || getReferences.contains(function))
					continue;
				if (result)
					return nullptr;
				result = function;
			}
			return result;
		}

		bool FindAutoChangeLayout(uint8_t* lateUpdateControlMode, HMODULE hGameAssembly)
		{
			const auto window = std::span(lateUpdateControlMode, SearchWindow);
			for (const auto& [pattern, fieldDisp8] : AutoChangeLayoutPatterns)
			{
				const auto matches = Pattern::ScanAll(window, pattern);
				if (matches.size() != 1)
					continue;

				const auto slot = reinterpret_cast<uint8_t**>(Code::ResolveRelative(matches.front(), MovRaxRipDisp, MovRaxRipLength));
				if (!Memory::IsInsideModule(hGameAssembly, slot))
					continue;

				Fields.GameManagerInstance = slot;
				Fields.AutoChangeLayout = matches.front()[fieldDisp8];
				return true;
			}
			return false;
		}

		bool Resolve(HMODULE hGameAssembly)
		{
			const auto code = Game::GetCodeSection(hGameAssembly);

			const auto initMatches = Pattern::ScanAll(code, InitControlModePattern);
			if (initMatches.size() != 1)
			{
				Error::Show(std::format(L"Mobile UI: outdated pattern ({} matches for InputManager.InitControlMode)", initMatches.size()));
				return false;
			}

			const auto getControlMode = Code::ResolveRel32(initMatches.front());
			const auto applyControlMode = Code::ResolveRel32(initMatches.front() + InitControlModeApplyCall);
			Methods.GetControlMode = reinterpret_cast<GetControlModeFn>(getControlMode);
			Methods.ApplyControlMode = reinterpret_cast<ApplyControlModeFn>(applyControlMode);

			const auto changeMatches = Pattern::ScanAll(code, ChangeControlModePattern);
			if (changeMatches.size() == 1 && Code::ResolveRel32(changeMatches.front()) != applyControlMode)
			{
				Error::Show(L"Mobile UI: outdated pattern (InputManager.ApplyControlMode xrefs disagree)");
				return false;
			}

			if (!FindApplyControlModeStores(applyControlMode))
			{
				Error::Show(L"Mobile UI: outdated pattern (InputManager control mode fields)");
				return false;
			}

			Methods.LateUpdateControlMode = FindLateUpdateControlMode(code);
			if (!Methods.LateUpdateControlMode)
			{
				Error::Show(L"Mobile UI: failed to find InputManager.LateUpdateControlMode");
				return false;
			}

			if (!FindAutoChangeLayout(Methods.LateUpdateControlMode, hGameAssembly))
			{
				Error::Show(L"Mobile UI: outdated pattern (GameManager.autoChangeLayout)");
				return false;
			}

			if (!Hook.Create(Methods.LateUpdateControlMode, reinterpret_cast<const void*>(&LateUpdateControlModeHook)))
			{
				Error::ShowWin32(L"Mobile UI: VirtualAlloc");
				return false;
			}

			return true;
		}

		bool HasReverted()
		{
			bool autoChangeLayout = false;
			const auto gameManager = GetGameManager();
			if (gameManager && Memory::SafeRead(gameManager + Fields.AutoChangeLayout, autoChangeLayout) && autoChangeLayout)
				return true;

			int32_t type = ControlModeUnknown;
			const auto inputManager = InputManager.load();
			return !inputManager || !Memory::SafeRead(inputManager + Fields.CurrentModeType, type) || type != ControlModeTouchScreen;
		}
	}

	void Update(bool enabled)
	{
		if (Failed)
			return;

		if (PendingError.exchange(0) == static_cast<int32_t>(HookError::TouchModeMissing))
		{
			Failed = true;
			Error::Show(L"Mobile UI: the game has no touch screen control mode");
			return;
		}

		WantMobile = enabled;
		if (Armed.load(std::memory_order_acquire))
			return;

		if (enabled ? IsMobile && !HasReverted() : !IsMobile)
			return;

		if (!Resolved)
		{
			const auto hGameAssembly = Game::AcquireLoadedModule(L"GameAssembly.dll");
			if (!hGameAssembly)
				return;

			if (!Resolve(hGameAssembly))
			{
				Failed = true;
				return;
			}
			Resolved = true;
		}

		Armed.store(true, std::memory_order_release);
		Hook.Install();
	}
}
