#include "ce_bspc/geometry/geometry.hpp"

namespace CE::BSPC {
    namespace {
        constexpr float kIntersectionEpsilon = 1e-6f;
    }

    std::optional<glm::vec3> IntersectPlanes(
        const Plane& a,
        const Plane& b,
        const Plane& c,
        float epsilon
    ) {
        (void)epsilon;

        const glm::vec3 bc = glm::cross(b.normal, c.normal);
        const float denominator = glm::dot(a.normal, bc);

        if (glm::abs(denominator) < kIntersectionEpsilon) {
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