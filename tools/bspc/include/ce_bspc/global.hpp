#pragma once

#include <glm/vec3.hpp>

namespace CE::BSPC::Global {
    inline glm::vec3 gWorldBounds{16384}; // Units per axis. This default gives us a total world size of 32,768
}