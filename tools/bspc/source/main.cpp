#include <ce_bspc/geometry/brush.hpp>
#include <ce_bspc/geometry/winding.hpp>

#include <iostream>
#include <iomanip>

int main() {
    using namespace CE::BSPC;

    // Create a cube spanning -5 to +5 on each axis.
    Brush cube {
        .sides = {
            // Right
            {{{ 1.0f,  0.0f,  0.0f}, 5.0f}},

            // Left
            {{{-1.0f,  0.0f,  0.0f}, 5.0f}},

            // Top
            {{{ 0.0f,  1.0f,  0.0f}, 5.0f}},

            // Bottom
            {{{ 0.0f, -1.0f,  0.0f}, 5.0f}},

            // Front
            {{{ 0.0f,  0.0f,  1.0f}, 5.0f}},

            // Back
            {{{ 0.0f,  0.0f, -1.0f}, 5.0f}}
        }
    };

    std::cout << std::fixed << std::setprecision(2);

    std::cout << "=== BSPC Brush Geometry Test ===\n\n";

    std::cout << "Brush sides: " << cube.sides.size() << "\n\n";

    // Split the cube at x = 2: clip below and above the plane.
    const Plane back_plane{{1.0f, 0.0f, 0.0f}, 2.0f};
    const Plane front_plane{{-1.0f, 0.0f, 0.0f}, -2.0f};

    std::cout << "=== Plane Clipping Test (x = 2) ===\n";

    const auto back = ClipBrush(cube, back_plane);
    if (back.has_value()) {
        const Brush back_brush{back->sides};
        const auto back_status = ValidateBrush(back_brush, 0.0001f);

        std::cout << "Back brush sides: " << back->sides.size() << '\n';
        std::cout << "Back brush valid: "
                  << (back_status.HasValue() ? "yes" : "no") << '\n';
    } else {
        std::cout << "Back brush: empty\n";
    }

    const auto front = ClipBrush(cube, front_plane);
    if (front.has_value()) {
        const Brush front_brush{front->sides};
        const auto front_status = ValidateBrush(front_brush, 0.0001f);

        std::cout << "Front brush sides: " << front->sides.size() << '\n';
        std::cout << "Front brush valid: "
                  << (front_status.HasValue() ? "yes" : "no") << '\n';
    } else {
        std::cout << "Front brush: empty\n";
    }

    std::cout << '\n';

    for (uint32_t i = 0; i < cube.sides.size(); ++i) {
        Winding winding = GenerateBrushSideWinding(cube, i);

        std::cout << "Side " << i << '\n';
        std::cout << "Vertices: " << winding.Size() << '\n';

        for (uint32_t j = 0; j < winding.Size(); ++j) {
            const glm::vec3& point = winding.points[j];

            std::cout << "  Vertex " << j << ": ("
                      << point.x << ", "
                      << point.y << ", "
                      << point.z << ")\n";
        }

        std::cout << '\n';
    }

    return 0;
}
