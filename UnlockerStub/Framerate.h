#pragma once
#include <cstdint>
#include "Ipc.h"

namespace Framerate
{
	int32_t* Find();
	int32_t GetTarget(const volatile Ipc::Data* ipcData);
}
