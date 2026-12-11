#include "ce_bspc/geometry/brush.hpp"

#include <glm/gtc/constants.hpp>

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <vector>

namespace {
    using namespace CE::BSPC;

    void Require(bool condition, const char* message) {
        if (!condition) {
            std::cerr << "FAIL: " << message << '\n';
            std::exit(1);
        }
    }

    Brush CreateCube() {
        return Brush{.sides = {
            {{{ 1.0f, 0.0f, 0.0f}, 5.0f}, "right"},
            {{{-1.0f, 0.0f, 0.0f}, 5.0f}, "left"},
            {{{ 0.0f, 1.0f, 0.0f}, 5.0f}, "top"},
            {{{ 0.0f,-1.0f, 0.0f}, 5.0f}, "bottom"},
            {{{ 0.0f, 0.0f, 1.0f}, 5.0f}, "front"},
            {{{ 0.0f, 0.0f,-1.0f}, 5.0f}, "back"},
        }};
    }

    float BrushVolume(const Brush& brush) {
        float signed_volume = 0.0f;

        for (uint32_t i = 0; i < brush.sides.size(); ++i) {
            const Winding winding = GenerateBrushSideWinding(brush, i, 0.0001f);
            if (winding.points.size() < 3) {
                continue;
            }

            const glm::vec3& origin = winding.points[0];

            for (uint32_t j = 1; j + 1 < winding.points.size(); ++j) {
                signed_volume += glm::dot(
                    origin,
                    glm::cross(winding.points[j], winding.points[j + 1])
                ) / 6.0f;
            }
        }

        return std::abs(signed_volume);
    }

    bool BrushExtents(
        const Brush& brush,
        glm::vec3& minimum,
        glm::vec3& maximum
    ) {
        bool found = false;
        minimum = glm::vec3(std::numeric_limits<float>::max());
        maximum = glm::vec3(std::numeric_limits<float>::lowest());

        for (uint32_t i = 0; i < brush.sides.size(); ++i) {
            const Winding winding = GenerateBrushSideWinding(brush, i, 0.0001f);

            for (const glm::vec3& point : winding.points) {
                minimum = glm::min(minimum, point);
                maximum = glm::max(maximum, point);
                found = true;
            }
        }

        return found;
    }

    glm::vec3 FindCapNormal(const Brush& brush, float plane_distance) {
        for (const BrushSide& side : brush.sides) {
            if (std::abs(side.plane.distance - plane_distance) <= 0.0001f &&
                std::abs(side.plane.normal.x) > 0.9f) {
                return side.plane.normal;
            }
        }

        return glm::vec3(0.0f);
    }
}

int main() {
    const Brush cube = CreateCube();

    {
        const auto result = SplitBrush(
            cube,
            Plane{{1.0f, 0.0f, 0.0f}, 0.0f}
        );

        Require(result.HasValue(), "center split should succeed");
        const BrushSplit& split = result.Value();
        Require(split.front.has_value() && split.back.has_value(), "center split needs both halves");
        Require(split.front->sides.size() == 6 && split.back->sides.size() == 6, "center split halves need six sides");

        const float front_volume = BrushVolume(*split.front);
        const float back_volume = BrushVolume(*split.back);
        Require(std::abs(front_volume - 500.0f) <= 0.01f, "front volume should be 500");
        Require(std::abs(back_volume - 500.0f) <= 0.01f, "back volume should be 500");

        const glm::vec3 front_normal = FindCapNormal(*split.front, 0.0f);
        const glm::vec3 back_normal = FindCapNormal(*split.back, 0.0f);
        Require(glm::dot(front_normal, back_normal) < -0.999f, "cap normals should oppose");

        glm::vec3 minimum;
        glm::vec3 maximum;
        Require(BrushExtents(*split.front, minimum, maximum), "front brush needs vertices");
        Require(BrushExtents(*split.back, minimum, maximum), "back brush needs vertices");
    }

    {
        const auto result = SplitBrush(
            cube,
            Plane{{1.0f, 0.0f, 0.0f}, 2.0f}
        );

        Require(result.HasValue(), "off-center split should succeed");
        const BrushSplit& split = result.Value();
        Require(split.front.has_value() && split.back.has_value(), "off-center split needs both halves");

        glm::vec3 front_minimum;
        glm::vec3 front_maximum;
        glm::vec3 back_minimum;
        glm::vec3 back_maximum;
        Require(BrushExtents(*split.front, front_minimum, front_maximum), "front extents missing");
        Require(BrushExtents(*split.back, back_minimum, back_maximum), "back extents missing");

        Require(std::abs(back_minimum.x + 5.0f) <= 0.01f && std::abs(back_maximum.x - 2.0f) <= 0.01f, "back should span -5 to 2");
        Require(std::abs(front_minimum.x - 2.0f) <= 0.01f && std::abs(front_maximum.x - 5.0f) <= 0.01f, "front should span 2 to 5");

        const float original_volume = BrushVolume(cube);
        Require(std::abs(BrushVolume(*split.back) + BrushVolume(*split.front) - original_volume) <= 0.01f, "split volumes should add up");
    }

    {
        const auto result = SplitBrush(
            cube,
            Plane{{1.0f, 0.0f, 0.0f}, -6.0f}
        );

        Require(result.HasValue(), "front-only split should succeed");
        Require(result.Value().front.has_value(), "front-only split needs front");
        Require(!result.Value().back.has_value(), "front-only split must omit back");
    }

    {
        const auto result = SplitBrush(
            cube,
            Plane{{1.0f, 0.0f, 0.0f}, 6.0f}
        );

        Require(result.HasValue(), "back-only split should succeed");
        Require(!result.Value().front.has_value(), "back-only split must omit front");
        Require(result.Value().back.has_value(), "back-only split needs back");
    }

    {
        const auto result = SplitBrush(
            cube,
            Plane{{1.0f, 0.0f, 0.0f}, -5.0f}
        );

        Require(result.HasValue(), "face-touching split should succeed");
        Require(result.Value().front.has_value(), "face touch should retain positive side");
        Require(!result.Value().back.has_value(), "face touch should omit negative side");
    }

    {
        const auto result = SplitBrush(
            cube,
            Plane{{1.0f, 1.0f, 0.0f}, 10.0f}
        );

        Require(result.HasValue(), "edge-touching split should succeed");
        Require(!result.Value().front.has_value(), "edge touch must not create positive volume");
        Require(result.Value().back.has_value(), "edge touch should retain negative side");
    }

    std::cout << "All brush split tests passed.\n";
    return 0;
}
