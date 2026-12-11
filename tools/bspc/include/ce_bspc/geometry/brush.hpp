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
    };

    struct Brush {
        std::vector<BrushSide> sides;
    };

    struct BrushSplit {
        std::optional<Brush> front;
        std::optional<Brush> back;
    };

    inline constexpr const char* kDefaultBrushCapMaterial = "";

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
}