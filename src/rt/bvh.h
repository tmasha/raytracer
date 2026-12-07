#pragma once

#include "rt/aabb.h"

#include <cstdint>
#include <vector>

namespace rt {

// Bounding volume hierarchy built with the surface area heuristic (binned), stored as a flat
// array of nodes. It only knows primitive bounding boxes; callers supply the actual intersection
// test, so one tree can hold spheres, quads and triangles together.
class Bvh {
public:
    struct Stats {
        std::size_t nodes = 0, leaves = 0;
        int depth = 0;
    };

    void build(const std::vector<AABB>& primitiveBounds, int maxLeafSize = 4);

    // Visits every primitive whose leaf the ray reaches before `tMax`, nearest subtrees first.
    // `test(index, tMax)` returns true on a hit and lowers tMax to the hit distance.
    // With AnyHit, traversal stops at the first hit (for shadow rays).
    template <bool AnyHit, typename Test>
    bool traverse(const Ray& r, float tMin, float& tMax, Test&& test) const;

    const Stats& stats() const { return stats_; }
    AABB bounds() const { return nodes_.empty() ? AABB{} : nodes_[0].box; }

private:
    struct Node {
        AABB box;
        std::uint32_t offset = 0;  // leaf: first entry in order_; interior: index of the right child
        std::uint16_t count = 0;   // number of primitives (0 for an interior node)
        std::uint16_t axis = 0;    // split axis of an interior node (its left child is at index + 1)
    };

    std::uint32_t buildNode(std::vector<std::uint32_t>& refs, const std::vector<AABB>& boxes,
                            const std::vector<vec3>& centroids, std::uint32_t begin, std::uint32_t end, int depth,
                            int maxLeafSize);

    std::vector<Node> nodes_;
    std::vector<std::uint32_t> order_;  // primitive indices in leaf order
    Stats stats_;
};

template <bool AnyHit, typename Test>
bool Bvh::traverse(const Ray& r, float tMin, float& tMax, Test&& test) const {
    if (nodes_.empty()) return false;
    const vec3 invD = 1.0f / r.d;
    const bool dirNeg[3] = {invD.x < 0.0f, invD.y < 0.0f, invD.z < 0.0f};

    bool hit = false;
    std::uint32_t stack[64];
    int top = 0;
    std::uint32_t current = 0;
    for (;;) {
        const Node& node = nodes_[current];
        if (node.box.hit(r, invD, tMin, tMax)) {
            if (node.count > 0) {
                for (std::uint32_t i = 0; i < node.count; ++i) {
                    if (test(order_[node.offset + i], tMax)) {
                        hit = true;
                        if (AnyHit) return true;
                    }
                }
            } else {
                // Descend into the near child and remember the far one.
                const std::uint32_t left = current + 1, right = node.offset;
                if (dirNeg[node.axis]) {
                    stack[top++] = left;
                    current = right;
                } else {
                    stack[top++] = right;
                    current = left;
                }
                continue;
            }
        }
        if (top == 0) break;
        current = stack[--top];
    }
    return hit;
}

}  // namespace rt
