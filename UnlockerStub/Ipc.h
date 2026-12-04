#pragma once
#include <cstddef>
#include <cstdint>

namespace Ipc
{
	constexpr auto SharedMemoryName = L"Global\\9FAD22AF-F532-4128-86A1-F92E202980D5";

	enum class Status : int32_t
	{
		None,
		Error,
		Ready
	};

	struct Data
	{
		Status State;
		int32_t Framerate;
		bool PowerSave;
		bool UseMobileUI;
	};

	static_assert(offsetof(Data, State) == 0);
	static_assert(offsetof(Data, Framerate) == 4);
	static_assert(offsetof(Data, PowerSave) == 8);
	static_assert(offsetof(Data, UseMobileUI) == 9);
}
