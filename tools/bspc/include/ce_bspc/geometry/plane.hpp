#pragma once

#include <glm/gtc/quaternion.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/quaternion.hpp>
#include <glm/vec3.hpp>

namespace CE::BSPC {
    struct Plane {
        glm::vec3 normal;
        float distance = 0.0f;

        float SignedDistance(const glm::vec3& point) const {
            return glm::dot(normal, point) - distance;
        }

        void Normalize() {
            float length = glm::length(normal);

            if (length == 0.0f) {
                return;
            }

            normal /= length;
            distance /= length;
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

        void Rotate(const glm::quat& rotation) {
            normal = rotation * normal;
        }
    };
}