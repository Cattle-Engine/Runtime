
#pragma once

#include <ce_bspc/geometry/plane.hpp>

#include <glm/geometric.hpp>

#include <optional>

namespace CE::BSPC {
    inline std::optional<glm::vec3> IntersectPlanes(
        const Plane& a,
        const Plane& b,
        const Plane& c,
        float epsilon = 0.0001f
    ) {
        const glm::vec3 bc = glm::cross(b.normal, c.normal);
        const float denominator = glm::dot(a.normal, bc);

        if (glm::abs(denominator) < epsilon) {
            return std::nullopt;
        }

        const glm::vec3 position =
            (a.distance * bc +
             b.distance * glm::cross(c.normal, a.normal) +
             c.distance * glm::cross(a.normal, b.normal))
            / denominator;

        return position;
    }
}
