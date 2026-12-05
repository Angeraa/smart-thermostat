#pragma once

#include <array>

#include "screens/Screen.h"

extern const std::array<Screen*, static_cast<size_t>(ScreenId::Count)> screenTable;
extern const std::array<ScreenId, 1> screens_that_need_global_topbar;
