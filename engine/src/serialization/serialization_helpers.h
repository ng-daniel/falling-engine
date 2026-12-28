#pragma once

#include <string>

#include "falling/utils/uuid.h"

namespace falling {

std::string ToString(UUID);
UUID UUIDFromString(std::string_view);

} // namespace falling
