#pragma once

#include "scotland2/shared/loader.hpp"

// beatsaber-hook 9 (Beat Saber 1.45.x) moved its headers to shared/*.hpp and
// renamed il2cpp_utils / il2cpp_functions to i2c / i2c::functions.
#include "beatsaber-hook/shared/api.hpp"
#include "beatsaber-hook/shared/utils.hpp"

inline modloader::ModInfo modInfo{MOD_ID, VERSION, 0};
