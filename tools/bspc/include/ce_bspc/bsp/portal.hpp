#pragma once

#include "ce_common/result.hpp"

#include "ce_bspc/geometry/winding.hpp"

#include <vector>
#include <cstdint>

namespace CE::BSPC {
    struct Portal {
        Winding winding;

        // Indices into BspTree::nodes. Both must refer to leaves.
        // -1 represents the outside of the world
        int32_t leaves[2] = {-1, -1};
    };

    struct PortalGraph {
        std::vector<Portal> portals;
    };

    std::vector<Winding> GenerateWorldBoundaryWindings(
        const glm::vec3& bounds
    );

    struct BspTree;
    Result<PortalGraph> BuildPortalGraph(
        const BspTree& tree,
        const glm::vec3& world_bounds,
        float epsilon
    );
}