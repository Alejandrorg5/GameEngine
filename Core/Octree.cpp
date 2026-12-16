#include "Octree.h"
#include "GameObject.h"
#include "Components/MeshComponent.h"
#include <numeric>

void Box::Lines(std::vector<glm::vec3>& points) const {
    glm::vec3 corners[8];
    for (int i = 0; i < 8; ++i)
        corners[i] = {i & 1 ? high.x : low.x, i & 2 ? high.y : low.y, i & 4 ? high.z : low.z};
    for (int i = 0; i < 8; ++i)
        for (int bit : {1, 2, 4}) {
            if (i & bit) continue;
            points.push_back(corners[i]);
            points.push_back(corners[i | bit]);
        }
}

void Octree::Sync(GameObject& root) {
    std::vector<Entry> current;
    current.reserve(entries.size());
    const auto visit = [&](auto& self, GameObject& object) -> void {
        Box box;
        auto* mesh = object.GetComponent<MeshComponent>();
        if (mesh && mesh->Bounds(box.low, box.high)) current.push_back({&object, box});
        for (const auto& child : object.GetChildren())
            self(self, *child);
    };
    visit(visit, root);
    if (current == entries) return;
    entries = std::move(current);
    nodes.clear();
    if (entries.empty()) return;
    Box bounds = entries.front().box;
    for (const auto& e : entries) {
        bounds.low = glm::min(bounds.low, e.box.low);
        bounds.high = glm::max(bounds.high, e.box.high);
    }
    const auto size = bounds.high - bounds.low;
    const auto side = std::max({size.x, size.y, size.z, 0.01f});
    bounds.high = bounds.low + glm::vec3(side);
    std::vector<size_t> all(entries.size());
    std::iota(all.begin(), all.end(), 0);
    Split(bounds, all, 0);
}

size_t Octree::Split(const Box& box, const std::vector<size_t>& indices, int depth) {
    const auto index = nodes.size();
    nodes.push_back({box});
    if (depth == 7 || indices.size() <= 4) {
        nodes[index].objects = indices;
        return index;
    }
    std::vector<size_t> groups[8];
    const auto mid = (box.low + box.high) * 0.5f;
    for (size_t i : indices) {
        const auto& b = entries[i].box;
        int child = 0;
        bool crosses = false;
        for (int k = 0; k < 3; ++k) {
            if (b.low[k] >= mid[k])
                child |= 1 << k;
            else if (b.high[k] > mid[k])
                crosses = true;
        }
        // Dejamos en el padre las cajas que cruzan varias celdas.
        if (crosses)
            nodes[index].objects.push_back(i);
        else
            groups[child].push_back(i);
    }
    for (int i = 0; i < 8; ++i) {
        if (groups[i].empty()) continue;
        Box child = box;
        for (int k = 0; k < 3; ++k) {
            if (i & (1 << k))
                child.low[k] = mid[k];
            else
                child.high[k] = mid[k];
        }
        const auto next = Split(child, groups[i], depth + 1);
        nodes[index].children.push_back(next);
    }
    return index;
}

std::vector<GameObject*> Octree::Query(
    const std::function<bool(const Box&)>& intersects) const {
    std::vector<GameObject*> matches;
    const auto visit = [&](auto& self, const Node& node) -> void {
        if (!intersects(node.bounds)) return;
        for (auto i : node.objects)
            if (intersects(entries[i].box)) matches.push_back(entries[i].object);
        for (auto child : node.children)
            self(self, nodes[child]);
    };
    if (!nodes.empty()) visit(visit, nodes.front());
    return matches;
}

Frustum::Frustum(const glm::mat4& clip) {
    const auto row = glm::transpose(clip);
    for (int i = 0; i < 3; ++i) {
        planes[2 * i] = row[3] + row[i];
        planes[2 * i + 1] = row[3] - row[i];
    }
}

Frustum::Side Frustum::Classify(const Box& box) const {
    Side side = Inside;
    for (const auto& plane : planes) {
        const glm::vec3 normal(plane);
        const auto positive = glm::greaterThan(normal, glm::vec3(0));
        const auto farCorner = glm::mix(box.low, box.high, positive);
        if (glm::dot(normal, farCorner) + plane.w < 0) return Outside;
        const auto nearCorner = glm::mix(box.high, box.low, positive);
        if (glm::dot(normal, nearCorner) + plane.w < 0) side = Crossing;
    }
    return side;
}

std::vector<GameObject*> Octree::Visible(const glm::mat4& clip, bool cull) const {
    if (!cull) return Query([](const Box&) { return true; });
    const Frustum frustum(clip);
    return Query([&](const Box& box) { return frustum.Classify(box) != Frustum::Outside; });
}

std::vector<GameObject*> Octree::Candidates(
    glm::vec3 origin, glm::vec3 ray, float distance) const {
    return Query([&](const Box& box) {
        float start = 0, end = distance;
        for (int k = 0; k < 3; ++k) {
            if (std::abs(ray[k]) < 1e-8f) {
                if (origin[k] < box.low[k] || origin[k] > box.high[k]) return false;
                continue;
            }
            const float a = (box.low[k] - origin[k]) / ray[k],
                        b = (box.high[k] - origin[k]) / ray[k];
            start = std::max(start, std::min(a, b));
            end = std::min(end, std::max(a, b));
            if (start > end) return false;
        }
        return true;
    });
}

void Octree::Lines(std::vector<glm::vec3>& points, bool cells) const {
    if (cells)
        for (const auto& node : nodes)
            node.bounds.Lines(points);
    else
        for (const auto& entry : entries)
            entry.box.Lines(points);
}
