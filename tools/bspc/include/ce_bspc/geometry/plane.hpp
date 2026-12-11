#pragma once

#include <glm/gtc/quaternion.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/quaternion.hpp>
#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

#include <cmath>

namespace CE::BSPC {
    inline constexpr float kPlaneNormalEpsilon = 1e-5f;
    inline constexpr float kPlaneDistanceEpsilon = 0.01f;

    struct Plane {
        glm::vec3 normal{0.0f};
        float distance = 0.0f;

        float SignedDistance(const glm::vec3& point) const {
            return glm::dot(normal, point) - distance;
        }

        // Normalizes the plane equation. Near-axial normals are snapped to the
        // exact axis; the distance is recomputed from the plane's closest point
        // to the origin so snapping never moves the plane (the old code left the
        // distance untouched, which shifted tilted planes far from the origin).
        void Normalize() {
            const float length = glm::length(normal);

            if (length == 0.0f || !std::isfinite(length)) {
                return;
            }

            normal /= length;
            distance /= length;

            const glm::vec3 anchor = normal * distance;
            bool snapped = true;

            if (std::abs(normal.x) > 1.0f - kPlaneNormalEpsilon) {
                normal = glm::vec3(normal.x > 0.0f ? 1.0f : -1.0f, 0.0f, 0.0f);
            } else if (std::abs(normal.y) > 1.0f - kPlaneNormalEpsilon) {
                normal = glm::vec3(0.0f, normal.y > 0.0f ? 1.0f : -1.0f, 0.0f);
            } else if (std::abs(normal.z) > 1.0f - kPlaneNormalEpsilon) {
                normal = glm::vec3(0.0f, 0.0f, normal.z > 0.0f ? 1.0f : -1.0f);
            } else {
                snapped = false;
            }

            if (snapped) {
                distance = glm::dot(normal, anchor);
            }
        }

        static Plane FromPoints(
            const glm::vec3& a,
            const glm::vec3& b,
            const glm::vec3& c
        ) {
            Plane plane;

            const glm::vec3 u = b - a;
            const glm::vec3 v = c - a;

            plane.normal = glm::cross(u, v);
            plane.Normalize();

            plane.distance = glm::dot(plane.normal, a);

            return plane;
        }

        // Rotates the plane about the world origin (distance is unchanged).
        void Rotate(const glm::quat& rotation) {
            normal = rotation * normal;
        }

        // Moves the plane by an offset.
        void Translate(const glm::vec3& offset) {
            distance += glm::dot(normal, offset);
        }
    };

    inline bool PlanesEqual(
        const Plane& a,
        const Plane& b,
        float epsilon = kPlaneDistanceEpsilon
    ) {
        return std::abs(a.normal.x - b.normal.x) < kPlaneNormalEpsilon &&
            std::abs(a.normal.y - b.normal.y) < kPlaneNormalEpsilon &&
            std::abs(a.normal.z - b.normal.z) < kPlaneNormalEpsilon &&
            std::abs(a.distance - b.distance) < epsilon;
    }

    inline bool PlanesOpposite(
        const Plane& a,
        const Plane& b,
        float epsilon = kPlaneDistanceEpsilon
    ) {
        const Plane opposite{
            -b.normal,
            -b.distance,
        };

        return PlanesEqual(a, opposite, epsilon);
    }
}