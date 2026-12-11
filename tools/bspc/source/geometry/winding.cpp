
#include "ce_bspc/geometry/winding.hpp"

#include <cmath>

namespace CE::BSPC {
    namespace {
        enum class PointSide {
            Front,
            Back,
            On,
        };

        PointSide ClassifyPoint(
            float distance,
            float epsilon
        ) {
            if (distance > epsilon) {
                return PointSide::Front;
            }

            if (distance < -epsilon) {
                return PointSide::Back;
            }

            return PointSide::On;
        }

        void AddPoint(Winding& winding, const glm::vec3& point, float epsilon) {
            if (!winding.points.empty()) {
                const glm::vec3 difference = winding.points.back() - point;

                if (glm::dot(difference, difference) <= epsilon * epsilon) {
                    return;
                }
            }

            winding.points.push_back(point);
        }

        void FinalizeWinding(Winding& winding, float epsilon) {
            if (winding.points.size() > 1) {
                const glm::vec3 difference =
                    winding.points.front() - winding.points.back();

                if (glm::dot(difference, difference) <= epsilon * epsilon) {
                    winding.points.pop_back();
                }
            }

            if (winding.points.size() < 3) {
                winding.Clear();
            }
        }
    }

    WindingSplit SplitWinding(
        const Winding& winding,
        const Plane& plane,
        float epsilon
    ) {
        WindingSplit result;

        const size_t count = winding.points.size();

        if (count < 3) {
            return result;
        }

        std::vector<float> distances(count);
        std::vector<PointSide> sides(count);

        bool has_front = false;
        bool has_back = false;

        // Classify every vertex once.
        for (size_t i = 0; i < count; ++i) {
            distances[i] = plane.SignedDistance(winding.points[i]);
            sides[i] = ClassifyPoint(distances[i], epsilon);

            has_front |= sides[i] == PointSide::Front;
            has_back |= sides[i] == PointSide::Back;
        }

        // Entire polygon lies on the splitting plane.
        if (!has_front && !has_back) {
            result.front = winding;
            result.back = winding;
            return result;
        }

        // Entire polygon lies on one side.
        if (!has_back) {
            result.front = winding;
            return result;
        }

        if (!has_front) {
            result.back = winding;
            return result;
        }

        // Split the polygon edge by edge.
        for (size_t i = 0; i < count; ++i) {
            const size_t next = (i + 1) % count;

            const glm::vec3& a = winding.points[i];
            const glm::vec3& b = winding.points[next];

            const PointSide side_a = sides[i];
            const PointSide side_b = sides[next];

            // A belongs to the front unless it is behind.
            if (side_a != PointSide::Back) {
                AddPoint(result.front, a, epsilon);
            }

            // A belongs to the back unless it is in front.
            if (side_a != PointSide::Front) {
                AddPoint(result.back, a, epsilon);
            }

            // The edge crosses the splitting plane.
            if ((side_a == PointSide::Front && side_b == PointSide::Back) ||
                (side_a == PointSide::Back && side_b == PointSide::Front)) {
                const float denominator = distances[i] - distances[next];

                if (std::abs(denominator) <= 1e-8f) {
                    continue;
                }

                const float t = distances[i] / denominator;

                const glm::vec3 intersection = a + t * (b - a);

                AddPoint(result.front, intersection, epsilon);
                AddPoint(result.back, intersection, epsilon);
            }
        }

        FinalizeWinding(result.front, epsilon);
        FinalizeWinding(result.back, epsilon);

        return result;
    }

    Winding ChopWinding(
        const Winding& winding,
        const Plane& plane,
        float epsilon
    ) {
        WindingSplit split = SplitWinding(winding, plane, epsilon);

        return std::move(split.back);
    }

        Winding BaseWindingForPlane(const Plane& plane, float extent) {
            Winding winding;

            const glm::vec3 normal = glm::normalize(plane.normal);

            if (glm::length2(normal) < 1e-8f) {
                return winding;
            }

            const glm::vec3 origin = normal * plane.distance;

            glm::vec3 up;

            if (std::abs(normal.z) > 0.9f) {
                up = glm::vec3(0.0f, 1.0f, 0.0f);
            } else {
                up = glm::vec3(0.0f, 0.0f, 1.0f);
            }

            up = glm::normalize(up - normal * glm::dot(up, normal));

            const glm::vec3 right = glm::cross(up, normal);

            winding.points = {
                origin - right * extent - up * extent,
                origin + right * extent - up * extent,
                origin + right * extent + up * extent,
                origin - right * extent + up * extent,
            };

            return winding;
        }
}