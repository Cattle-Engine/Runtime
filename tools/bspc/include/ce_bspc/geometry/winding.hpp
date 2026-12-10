#pragma once

#include <glm/vec3.hpp>

#include <vector>
#include <cstdint>

namespace CE::BSPC {
    struct Winding {
        std::vector<glm::vec3> points;

        uint32_t Size() const {
            return static_cast<uint32_t>(points.size());
        }

        bool Empty() const {
            return points.empty();
        }

        void Clear() {
            points.clear();
        }
    };
}
