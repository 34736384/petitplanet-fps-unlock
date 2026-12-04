#include "Error.h"
#include <format>

namespace Error
{
	namespace
	{
		constexpr auto Caption = L"[FPS Unlocker] Error";
	}

	std::wstring Describe(DWORD errorCode)
	{
		LPWSTR messageBuffer = nullptr;
		const auto size = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
			nullptr, errorCode, 0, reinterpret_cast<LPWSTR>(&messageBuffer), 0, nullptr);

		std::wstring message = messageBuffer ? std::wstring(messageBuffer, size) : std::wstring{};
		LocalFree(messageBuffer);
		return message;
	}

	void Show(const std::wstring& message)
	{
		MessageBoxW(nullptr, message.c_str(), Caption, MB_ICONERROR | MB_SYSTEMMODAL);
	}

	void ShowWin32(const std::wstring& apiName)
	{
		const auto errorCode = GetLastError();
		Show(std::format(L"{} failed\nError code: {}\nError message: {}", apiName, errorCode, Describe(errorCode)));
	}
}
