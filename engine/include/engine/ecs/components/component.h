#pragma once

#include <string>

namespace falling {

/**
 * @brief Just a marker for components
 *
 */
struct Component {
    virtual std::string GetType() const = 0;
};

} // namespace falling
