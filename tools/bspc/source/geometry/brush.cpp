#include "ce_bspc/geometry/brush.hpp"
#include "ce_bspc/geometry/geometry.hpp"

#include <algorithm>
#include <cmath>

namespace CE::BSPC {
    bool IsPointInsideBrush(
        const Brush& brush,
        const glm::vec3& point,
        float epsilon
    ) {
        for (const BrushSide& side : brush.sides) {
            if (side.plane.SignedDistance(point) > epsilon) {
                return false;
            }
        }

        return true;
    }

    Winding GenerateBrushSideWinding(
        const Brush& brush,
        uint32_t side_index,
        float epsilon
    ) {
        Winding winding;

        if (side_index >= brush.sides.size() || brush.sides.size() < 4) {
            return winding;
        }

        const Plane& plane = brush.sides[side_index].plane;

        // Generate candidate vertices from plane intersections.
        for (uint32_t i = 0; i < brush.sides.size(); ++i) {
            if (i == side_index) {
                continue;
            }

            for (uint32_t j = i + 1; j < brush.sides.size(); ++j) {
                if (j == side_index) {
                    continue;
                }

                auto intersection = IntersectPlanes(
                    plane,
                    brush.sides[i].plane,
                    brush.sides[j].plane,
                    epsilon
                );

                if (!intersection.has_value()) {
                    continue;
                }

                const glm::vec3& point = intersection.value();

                if (!IsPointInsideBrush(brush, point, epsilon)) {
                    continue;
                }

                // Avoid duplicate vertices.
                bool duplicate = false;

                for (const glm::vec3& existing : winding.points) {
                    if (glm::length(existing - point) <= epsilon) {
                        duplicate = true;
                        break;
                    }
                }

                if (!duplicate) {
                    winding.points.push_back(point);
                }
            }
        }

        if (winding.points.size() < 3) {
            winding.Clear();
            return winding;
        }

        // Calculate the polygon center.
        glm::vec3 center(0.0f);

        for (const glm::vec3& point : winding.points) {
            center += point;
        }

        center /= static_cast<float>(winding.points.size());

        // Construct two perpendicular vectors on the plane.
        glm::vec3 reference = glm::abs(plane.normal.x) < 0.9f
            ? glm::vec3(1.0f, 0.0f, 0.0f)
            : glm::vec3(0.0f, 1.0f, 0.0f);

        const glm::vec3 axis_x = glm::normalize(
            glm::cross(reference, plane.normal)
        );

        const glm::vec3 axis_y = glm::cross(plane.normal, axis_x);

        // Sort vertices by their angle around the center.
        std::sort(
            winding.points.begin(),
            winding.points.end(),
            [&](const glm::vec3& a, const glm::vec3& b) {
                const glm::vec3 da = a - center;
                const glm::vec3 db = b - center;

                const float angle_a = std::atan2(
                    glm::dot(da, axis_y),
                    glm::dot(da, axis_x)
                );

                const float angle_b = std::atan2(
                    glm::dot(db, axis_y),
                    glm::dot(db, axis_x)
                );

                return angle_a < angle_b;
            }
        );

        return winding;
    }

    std::optional<Brush> ClipBrush(
        const Brush& brush,
        const Plane& clipping_plane,
        float epsilon
    ) {
        Plane plane = clipping_plane;
        plane.Normalize();

        if (!std::isfinite(plane.normal.x) ||
            !std::isfinite(plane.normal.y) ||
            !std::isfinite(plane.normal.z) ||
            !std::isfinite(plane.distance) ||
            glm::length(plane.normal) <= epsilon) {
            return std::nullopt;
        }

        bool has_inside = false;
        bool has_outside = false;

        for (uint32_t side_index = 0;
             side_index < brush.sides.size();
             ++side_index) {

            const Winding winding = GenerateBrushSideWinding(
                brush,
                side_index,
                epsilon
            );

            for (const glm::vec3& point : winding.points) {
                const float distance = plane.SignedDistance(point);

                if (distance > epsilon) {
                    has_outside = true;
                } else {
                    has_inside = true;
                }
            }
        }

        if (!has_inside) {
            return std::nullopt;
        }

        if (!has_outside) {
            return brush;
        }

        Brush clipped;
        Brush candidate = brush;
        candidate.sides.push_back(
            BrushSide{plane, kDefaultBrushCapMaterial}
        );

        for (uint32_t side_index = 0;
             side_index < candidate.sides.size();
             ++side_index) {

            const Winding winding = GenerateBrushSideWinding(
                candidate,
                side_index,
                epsilon
            );

            if (!winding.Empty()) {
                clipped.sides.push_back(candidate.sides[side_index]);
            }
        }

        if (clipped.sides.empty()) {
            return std::nullopt;
        }

        return clipped;
    }

    Result<BrushSplit> SplitBrush(
        const Brush& brush,
        const Plane& splitting_plane,
        float epsilon
    ) {
        const Status brush_status = ValidateBrush(brush, epsilon);

        if (brush_status.HasError()) {
            return brush_status.GetError();
        }

        Plane plane = splitting_plane;
        plane.Normalize();

        if (!std::isfinite(plane.normal.x) ||
            !std::isfinite(plane.normal.y) ||
            !std::isfinite(plane.normal.z) ||
            !std::isfinite(plane.distance) ||
            glm::length(plane.normal) <= epsilon) {
            return Error{
                "Splitting plane is invalid.",
                "Splitting plane",
                {},
            };
        }

        bool has_front = false;
        bool has_back = false;

        for (uint32_t side_index = 0;
             side_index < brush.sides.size();
             ++side_index) {

            const Winding winding = GenerateBrushSideWinding(
                brush,
                side_index,
                epsilon
            );

            for (const glm::vec3& point : winding.points) {
                const float distance = plane.SignedDistance(point);

                if (distance > epsilon) {
                    has_front = true;
                } else if (distance < -epsilon) {
                    has_back = true;
                }
            }
        }

        BrushSplit split;

        if (!has_front && !has_back) {
            return split;
        }

        if (has_front && !has_back) {
            split.front = brush;
            return split;
        }

        if (has_back && !has_front) {
            split.back = brush;
            return split;
        }

        Plane front_plane = plane;
        front_plane.normal = -front_plane.normal;
        front_plane.distance = -front_plane.distance;

        split.back = ClipBrush(brush, plane, epsilon);
        split.front = ClipBrush(brush, front_plane, epsilon);

        if (!split.back.has_value() || !split.front.has_value()) {
            return Error{
                "Splitting plane intersection did not produce two valid brushes.",
                "Brush split",
                {},
            };
        }

        const Status back_status = ValidateBrush(*split.back, epsilon);

        if (back_status.HasError()) {
            return back_status.GetError();
        }

        const Status front_status = ValidateBrush(*split.front, epsilon);

        if (front_status.HasError()) {
            return front_status.GetError();
        }

        return split;
    }

    Status ValidateBrush(const Brush& brush, float epsilon) {
        Errors errors;

        constexpr float kNormalEpsilon = 0.0001f;

        const float area_epsilon = epsilon * epsilon;
        const float volume_epsilon = epsilon * epsilon * epsilon;

        auto add_error = [&](const std::string& message, const std::string& context) {
            errors.emplace_back(Error{message, context, {}});
        };

        // A convex polyhedron requires at least four planes.
        if (brush.sides.size() < 4) {
            add_error(
                "Brush must have at least four sides.",
                "Brush"
            );

            return errors;
        }

        // Validate plane data before performing geometric operations.
        bool planes_valid = true;

        for (uint32_t i = 0; i < brush.sides.size(); ++i) {
            const Plane& plane = brush.sides[i].plane;
            const glm::vec3& normal = plane.normal;

            const std::string context = "Side " + std::to_string(i);

            if (!std::isfinite(normal.x) ||
                !std::isfinite(normal.y) ||
                !std::isfinite(normal.z) ||
                !std::isfinite(plane.distance)) {

                add_error(
                    "Plane contains non-finite values.",
                    context
                );

                planes_valid = false;
                continue;
            }

            const float normal_length = glm::length(normal);

            if (normal_length <= kNormalEpsilon) {
                add_error(
                    "Plane has a zero-length normal.",
                    context
                );

                planes_valid = false;
                continue;
            }

            if (glm::abs(normal_length - 1.0f) > kNormalEpsilon) {
                add_error(
                    "Plane normal is not normalized.",
                    context
                );

                planes_valid = false;
            }
        }

        // Check for coincident planes.
        for (uint32_t i = 0; i < brush.sides.size(); ++i) {
            const Plane& a = brush.sides[i].plane;

            const float length_a = glm::length(a.normal);

            if (!std::isfinite(length_a) ||
                glm::abs(length_a - 1.0f) > kNormalEpsilon) {
                continue;
            }

            for (uint32_t j = i + 1; j < brush.sides.size(); ++j) {
                const Plane& b = brush.sides[j].plane;

                const float length_b = glm::length(b.normal);

                if (!std::isfinite(length_b) ||
                    glm::abs(length_b - 1.0f) > kNormalEpsilon) {
                    continue;
                }

                const float normal_dot = glm::dot(a.normal, b.normal);

                const bool same_orientation =
                    normal_dot > 1.0f - kNormalEpsilon &&
                    glm::abs(a.distance - b.distance) <= epsilon;

                const bool opposite_orientation =
                    normal_dot < -1.0f + kNormalEpsilon &&
                    glm::abs(a.distance + b.distance) <= epsilon;

                if (same_orientation || opposite_orientation) {
                    add_error(
                        "Brush contains coincident planes.",
                        "Sides " + std::to_string(i) +
                        " and " + std::to_string(j)
                    );
                }
            }
        }

        // Winding generation assumes normalized, valid planes.
        if (!planes_valid) {
            return errors;
        }

        float signed_volume = 0.0f;
        bool volume_valid = true;

        // Generate and validate every brush face.
        for (uint32_t i = 0; i < brush.sides.size(); ++i) {
            const Winding winding = GenerateBrushSideWinding(
                brush,
                i,
                epsilon
            );

            const std::string context = "Side " + std::to_string(i);

            if (winding.points.size() < 3) {
                add_error(
                    "Brush side does not produce a valid face.",
                    context
                );

                volume_valid = false;
                continue;
            }

            // Calculate the polygon's area vector.
            glm::vec3 area_vector(0.0f);

            for (uint32_t j = 0; j < winding.points.size(); ++j) {
                const glm::vec3& a = winding.points[j];
                const glm::vec3& b = winding.points[
                    (j + 1) % winding.points.size()
                ];

                area_vector += glm::cross(a, b);
            }

            area_vector *= 0.5f;

            const float area = glm::length(area_vector);

            if (!std::isfinite(area) || area <= area_epsilon) {
                add_error(
                    "Brush side produces a degenerate face.",
                    context
                );

                volume_valid = false;
                continue;
            }

            // Ensure the winding faces outward.
            const Plane& plane = brush.sides[i].plane;

            if (glm::dot(area_vector, plane.normal) <= 0.0f) {
                add_error(
                    "Brush face winding has an invalid orientation.",
                    context
                );

                volume_valid = false;
                continue;
            }

            // Triangulate the polygon into a fan and accumulate
            // its contribution to the signed polyhedron volume.
            const glm::vec3& origin = winding.points[0];

            for (uint32_t j = 1; j + 1 < winding.points.size(); ++j) {
                const glm::vec3& a = winding.points[j];
                const glm::vec3& b = winding.points[j + 1];

                signed_volume += glm::dot(
                    origin,
                    glm::cross(a, b)
                ) / 6.0f;
            }
        }

        // A closed convex brush must enclose a non-zero volume.
        if (volume_valid) {
            const float volume = glm::abs(signed_volume);

            if (!std::isfinite(volume) || volume <= volume_epsilon) {
                add_error(
                    "Brush does not enclose a valid volume.",
                    "Brush"
                );
            }
        }

        if (!errors.empty()) {
            return errors;
        }

        return {};
    }
}