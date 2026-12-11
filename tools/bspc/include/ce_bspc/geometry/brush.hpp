#pragma once

#include "ce_common/result.hpp"

#include "ce_bspc/geometry/plane.hpp"
#include "ce_bspc/geometry/winding.hpp"

#include <cstdint>
#include <optional>
#include <vector>
#include <string>

namespace CE::BSPC {
    struct BrushSide {
        Plane plane;
        std::string material_path;
        bool on_node = false;
        bool visible = true;
    };

    struct Brush {
        std::vector<BrushSide> sides;
        uint32_t contents = 0;
        bool detail = false;
    };

    struct BrushSplit {
        std::optional<Brush> front;
        std::optional<Brush> back;
    };

    // Everything derived from a brush's planes, computed once. Windings are
    // indexed by side; sides that do not produce a face have an empty winding.
    struct BrushGeometry {
        std::vector<Winding> windings;
        std::vector<glm::vec3> vertices;  // deduplicated
        glm::vec3 mins{0.0f};
        glm::vec3 maxs{0.0f};
        float volume = 0.0f;              // absolute volume

        bool Empty() const {
            return vertices.empty();
        }
    };

    // A brush bundled with its cached geometry. The BSP builder works on these
    // so windings are generated once per brush instead of once per query.
    struct GeometricBrush {
        Brush brush;
        BrushGeometry geometry;
    };

    struct GeometricBrushSplit {
        std::optional<GeometricBrush> front;
        std::optional<GeometricBrush> back;
    };

    inline constexpr const char* kDefaultBrushCapMaterial = "";
    inline constexpr float kVertexDedupeEpsilon = 1e-5f;

    bool IsPointInsideBrush(
        const Brush& brush,
        const glm::vec3& point,
        float epsilon = 0.0001f
    );

    Winding GenerateBrushSideWinding(
        const Brush& brush,
        uint32_t side_index,
        float epsilon = 0.0001f
    );

    BrushGeometry ComputeBrushGeometry(
        const Brush& brush,
        float epsilon = 0.0001f
    );

    GeometricBrush MakeGeometricBrush(Brush brush, float epsilon);

    std::optional<GeometricBrush> ClipGeometricBrush(
        const GeometricBrush& brush,
        const Plane& clipping_plane,
        float epsilon
    );

    // Splits using cached geometry. Both pieces come back with their geometry
    // already computed and validated.
    Result<GeometricBrushSplit> SplitGeometricBrush(
        const GeometricBrush& brush,
        const Plane& splitting_plane,
        float epsilon
    );

    std::optional<Brush> ClipBrush(
        const Brush& brush,
        const Plane& clipping_plane,
        float epsilon = 0.0001f
    );

    Result<BrushSplit> SplitBrush(
        const Brush& brush,
        const Plane& splitting_plane,
        float epsilon = 0.0001f
    );

    Status ValidateBrush(const Brush& brush, float epsilon);

    // Same checks, reusing geometry that was already computed for the brush.
    Status ValidateBrush(
        const Brush& brush,
        const BrushGeometry& geometry,
        float epsilon
    );
}