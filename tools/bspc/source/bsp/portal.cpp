#include "ce_bspc/bsp/portal.hpp"

#include "ce_bspc/bsp/bsp_tree.hpp"

#include <cmath>

namespace CE::BSPC {
    namespace {
        struct LeafRegion {
            int32_t node_index = -1;
            std::vector<Plane> constraints;
        };

        // Returns a plane whose back half-space is the front side of plane.
        Plane FrontHalfSpace(const Plane& plane) {
            return Plane{-plane.normal, -plane.distance};
        }

        bool HasArea(const Winding& winding, float epsilon) {
            if (winding.points.size() < 3) {
                return false;
            }

            glm::vec3 doubled_area(0.0f);

            for (size_t i = 0; i < winding.points.size(); ++i) {
                doubled_area += glm::cross(
                    winding.points[i],
                    winding.points[(i + 1) % winding.points.size()]
                );
            }

            return glm::length(doubled_area) > epsilon * epsilon;
        }

        Winding ClipToConstraints(
            Winding winding,
            const std::vector<Plane>& constraints,
            float epsilon
        ) {
            for (const Plane& constraint : constraints) {
                winding = ChopWinding(winding, constraint, epsilon);

                if (winding.Empty()) {
                    break;
                }
            }

            return winding;
        }

        bool CollectLeafRegions(
            const BspTree& tree,
            int32_t node_index,
            std::vector<Plane> constraints,
            std::vector<uint8_t>& visit_state,
            std::vector<LeafRegion>& leaves,
            Error& error
        ) {
            if (node_index < 0 ||
                node_index >= static_cast<int32_t>(tree.nodes.size())) {
                error = Error{"BSP node child index is out of range.", "portal graph", {}};
                return false;
            }

            uint8_t& state = visit_state[node_index];

            if (state != 0) {
                error = Error{
                    "BSP nodes must form a tree rooted at node zero.",
                    "portal graph",
                    {},
                };
                return false;
            }

            state = 1;
            const BspNode& node = tree.nodes[node_index];

            if (node.plane_index == -1) {
                leaves.push_back(LeafRegion{node_index, std::move(constraints)});
                state = 2;
                return true;
            }

            if (node.plane_index < 0 ||
                node.plane_index / 2 >= static_cast<int32_t>(tree.planes.size()) ||
                node.children[0] < 0 || node.children[1] < 0) {
                error = Error{"BSP node has invalid plane or children.", "portal graph", {}};
                return false;
            }

            
            const Plane plane = GetNodePlane(tree, node);

            std::vector<Plane> front_constraints = constraints;
            front_constraints.push_back(FrontHalfSpace(plane));

            constraints.push_back(plane);

            if (!CollectLeafRegions(
                    tree, node.children[0], std::move(front_constraints),
                    visit_state, leaves, error) ||
                !CollectLeafRegions(
                    tree, node.children[1], std::move(constraints),
                    visit_state, leaves, error)) {
                return false;
            }

            for (uint8_t state : visit_state) {
                if (state == 0) {
                    error = Error{
                        "BSP contains nodes that are unreachable from the root.",
                        "portal graph",
                        {},
                    };
                    return false;
                }
            }

            state = 2;
            return true;
        }

        void CollectDescendantLeaves(
            const BspTree& tree,
            int32_t node_index,
            std::vector<int32_t>& leaves
        ) {
            const BspNode& node = tree.nodes[node_index];

            if (node.plane_index == -1) {
                leaves.push_back(node_index);
                return;
            }

            CollectDescendantLeaves(tree, node.children[0], leaves);
            CollectDescendantLeaves(tree, node.children[1], leaves);
        }
    }

    std::vector<Winding> GenerateWorldBoundaryWindings(
        const glm::vec3& bounds
    ) {
        const float x = bounds.x;
        const float y = bounds.y;
        const float z = bounds.z;

        return {
            // Positive X
            Winding{.points = {
                { x, -y, -z},
                { x,  y, -z},
                { x,  y,  z},
                { x, -y,  z},
            },},

            // Negative X
            Winding{.points = {
                {-x, -y, -z},
                {-x, -y,  z},
                {-x,  y,  z},
                {-x,  y, -z},
            },},

            // Positive Y
            Winding{.points = {
                {-x,  y, -z},
                {-x,  y,  z},
                { x,  y,  z},
                { x,  y, -z},
            },},

            // Negative Y
            Winding{.points = {
                {-x, -y, -z},
                { x, -y, -z},
                { x, -y,  z},
                {-x, -y,  z},
            },},

            // Positive Z
            Winding{.points = {
                {-x, -y, z},
                { x, -y, z},
                { x,  y, z},
                {-x,  y, z},
            },},

            // Negative Z
            Winding{.points = {
                {-x, -y, -z},
                {-x,  y, -z},
                { x,  y, -z},
                { x, -y, -z},
            },},
        };
    }

    Result<PortalGraph> BuildPortalGraph(
        const BspTree& tree,
        const glm::vec3& world_bounds,
        float epsilon
    ) {
        if (tree.nodes.empty()) {
            return PortalGraph{};
        }

        if (epsilon <= 0.0f || !std::isfinite(epsilon) ||
            world_bounds.x <= 0.0f || world_bounds.y <= 0.0f ||
            world_bounds.z <= 0.0f ||
            !std::isfinite(world_bounds.x) || !std::isfinite(world_bounds.y) ||
            !std::isfinite(world_bounds.z)) {
            return Error{
                "World bounds and epsilon must be finite, positive values.",
                "portal graph",
                {},
            };
        }

        std::vector<LeafRegion> regions;
        std::vector<uint8_t> visit_state(tree.nodes.size(), 0);
        Error error;

        if (!CollectLeafRegions(
                tree, 0, {}, visit_state, regions, error)) {
            return error;
        }

        std::vector<const LeafRegion*> regions_by_node(tree.nodes.size(), nullptr);

        for (const LeafRegion& region : regions) {
            regions_by_node[region.node_index] = &region;
        }

        PortalGraph graph;
        const std::vector<Plane> world_constraints = {
            {{ 1.0f,  0.0f,  0.0f}, world_bounds.x},
            {{-1.0f,  0.0f,  0.0f}, world_bounds.x},
            {{ 0.0f,  1.0f,  0.0f}, world_bounds.y},
            {{ 0.0f, -1.0f,  0.0f}, world_bounds.y},
            {{ 0.0f,  0.0f,  1.0f}, world_bounds.z},
            {{ 0.0f,  0.0f, -1.0f}, world_bounds.z},
        };

        // A boundary portal is the part of a world face belonging to a leaf.
        const std::vector<Winding> boundaries = GenerateWorldBoundaryWindings(world_bounds);

        for (const LeafRegion& region : regions) {
            for (const Winding& boundary : boundaries) {
                Winding winding = ClipToConstraints(boundary, region.constraints, epsilon);

                if (HasArea(winding, epsilon)) {
                    graph.portals.push_back(Portal{
                        std::move(winding), {region.node_index, -1},
                    });
                }
            }
        }

        // Each internal node separates every front descendant from every back
        // descendant.  Intersect its splitting plane with both leaf regions to
        // obtain exactly the portion shared by that pair.
        const float base_extent = glm::length(world_bounds) * 2.0f;

        for (size_t node_index = 0; node_index < tree.nodes.size(); ++node_index) {
            const BspNode& node = tree.nodes[node_index];

            if (node.plane_index == -1) {
                continue;
            }

            std::vector<int32_t> front_leaves;
            std::vector<int32_t> back_leaves;
            CollectDescendantLeaves(tree, node.children[0], front_leaves);
            CollectDescendantLeaves(tree, node.children[1], back_leaves);

            const Plane plane = GetNodePlane(tree, node);

            for (const int32_t front_leaf : front_leaves) {
                for (const int32_t back_leaf : back_leaves) {
                    Winding winding = BaseWindingForPlane(plane, base_extent);
                    winding = ClipToConstraints(winding, world_constraints, epsilon);

                    const LeafRegion& front_region = *regions_by_node[front_leaf];
                    const LeafRegion& back_region = *regions_by_node[back_leaf];

                    winding = ClipToConstraints(winding, front_region.constraints, epsilon);
                    winding = ClipToConstraints(winding, back_region.constraints, epsilon);

                    if (HasArea(winding, epsilon)) {
                        graph.portals.push_back(Portal{
                            std::move(winding), {front_leaf, back_leaf},
                        });
                    }
                }
            }
        }

        return graph;
    }
}
