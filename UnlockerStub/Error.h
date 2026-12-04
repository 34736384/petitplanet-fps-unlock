#pragma once
#include <Windows.h>
#include <string>

namespace Error
{
	std::wstring Describe(DWORD errorCode);
	void Show(const std::wstring& message);
	void ShowWin32(const std::wstring& apiName);
}
