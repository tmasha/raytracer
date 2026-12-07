#include "rt/bvh.h"

#include <algorithm>
#include <array>
#include <numeric>

namespace rt {
namespace {
constexpr int kBins = 16;
constexpr int kMaxDepth = 60;  // traversal stack holds 64 entries
}  // namespace

void Bvh::build(const std::vector<AABB>& boxes, int maxLeafSize) {
    nodes_.clear();
    order_.clear();
    stats_ = {};
    if (boxes.empty()) return;

    std::vector<vec3> centroids(boxes.size());
    for (std::size_t i = 0; i < boxes.size(); ++i) centroids[i] = boxes[i].center();

    order_.resize(boxes.size());
    std::iota(order_.begin(), order_.end(), 0u);
    nodes_.reserve(2 * boxes.size());
    buildNode(order_, boxes, centroids, 0, static_cast<std::uint32_t>(boxes.size()), 1,
              std::clamp(maxLeafSize, 1, 255));
    stats_.nodes = nodes_.size();
}

std::uint32_t Bvh::buildNode(std::vector<std::uint32_t>& refs, const std::vector<AABB>& boxes,
                             const std::vector<vec3>& centroids, std::uint32_t begin, std::uint32_t end, int depth,
                             int maxLeafSize) {
    stats_.depth = std::max(stats_.depth, depth);
    const auto index = static_cast<std::uint32_t>(nodes_.size());
    nodes_.emplace_back();

    AABB box, centroidBox;
    for (std::uint32_t i = begin; i < end; ++i) {
        box.grow(boxes[refs[i]]);
        centroidBox.grow(centroids[refs[i]]);
    }
    nodes_[index].box = box;
    const std::uint32_t count = end - begin;

    auto makeLeaf = [&] {
        nodes_[index].offset = begin;
        nodes_[index].count = static_cast<std::uint16_t>(count);
        ++stats_.leaves;
        return index;
    };
    if (count == 1 || depth >= kMaxDepth) return makeLeaf();

    // Pick the split plane with the lowest surface-area-heuristic cost over all axes.
    float bestCost = kInf;
    int bestAxis = -1, bestBin = 0;
    for (int axis = 0; axis < 3; ++axis) {
        const float lo = centroidBox.lo[axis], extent = centroidBox.hi[axis] - lo;
        if (!(extent > 0.0f)) continue;
        std::array<AABB, kBins> binBox{};
        std::array<std::uint32_t, kBins> binCount{};
        const float scale = kBins / extent;
        for (std::uint32_t i = begin; i < end; ++i) {
            const int b = std::min(kBins - 1, static_cast<int>((centroids[refs[i]][axis] - lo) * scale));
            binBox[b].grow(boxes[refs[i]]);
            ++binCount[b];
        }
        // Sweep from the right to get the cost of every "bins [0, b] | bins (b, end)" split.
        std::array<float, kBins> rightCost{};
        AABB acc;
        std::uint32_t n = 0;
        for (int b = kBins - 1; b > 0; --b) {
            acc.grow(binBox[b]);
            n += binCount[b];
            rightCost[b - 1] = n ? n * acc.surfaceArea() : 0.0f;
        }
        acc = AABB{};
        n = 0;
        for (int b = 0; b < kBins - 1; ++b) {
            acc.grow(binBox[b]);
            n += binCount[b];
            const float cost = (n ? n * acc.surfaceArea() : 0.0f) + rightCost[b];
            if (n > 0 && n < count && cost < bestCost) {
                bestCost = cost;
                bestAxis = axis;
                bestBin = b;
            }
        }
    }

    const float leafCost = static_cast<float>(count) * box.surfaceArea();
    const float splitCost = 0.5f * box.surfaceArea() + bestCost;  // 0.5: cost of a traversal step vs. a test
    const bool fitsInLeaf = count <= static_cast<std::uint32_t>(maxLeafSize);
    if (fitsInLeaf && (bestAxis < 0 || splitCost >= leafCost)) return makeLeaf();

    std::uint32_t mid;
    if (bestAxis >= 0) {
        const float lo = centroidBox.lo[bestAxis];
        const float scale = kBins / (centroidBox.hi[bestAxis] - lo);
        auto* split = std::partition(refs.data() + begin, refs.data() + end, [&](std::uint32_t p) {
            return std::min(kBins - 1, static_cast<int>((centroids[p][bestAxis] - lo) * scale)) <= bestBin;
        });
        mid = static_cast<std::uint32_t>(split - refs.data());
    } else {
        mid = begin + count / 2;  // all centroids coincide: split evenly so leaves stay small
        bestAxis = 0;
    }

    buildNode(refs, boxes, centroids, begin, mid, depth + 1, maxLeafSize);  // left child = index + 1
    const std::uint32_t right = buildNode(refs, boxes, centroids, mid, end, depth + 1, maxLeafSize);
    nodes_[index].offset = right;
    nodes_[index].count = 0;
    nodes_[index].axis = static_cast<std::uint16_t>(bestAxis);
    return index;
}

}  // namespace rt
