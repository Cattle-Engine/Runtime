
#pragma once

#include <ce_bspc/geometry/plane.hpp>

#include <glm/geometric.hpp>

#include <optional>

namespace CE::BSPC {
    std::optional<glm::vec3> IntersectPlanes(
        const Plane& a,
        const Plane& b,
        const Plane& c,
        float epsilon = 0.0001f
    );
}
