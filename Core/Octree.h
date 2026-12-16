#pragma once
#include <glm/glm.hpp>
#include <functional>
#include <array>
#include <vector>

class GameObject;

struct Box {
    glm::vec3 low{}, high{};

    bool operator==(const Box& b) const { return low == b.low && high == b.high; }

    void Lines(std::vector<glm::vec3>& points) const;
};

class Frustum {
public:
    enum Side { Inside, Crossing, Outside };
    explicit Frustum(const glm::mat4& clip);
    Side Classify(const Box& box) const;

private:
    std::array<glm::vec4, 6> planes;
};

class Octree {
public:
    struct Entry {
        GameObject* object;
        Box box;

        bool operator==(const Entry& e) const { return object == e.object && box == e.box; }
    };

    void Sync(GameObject& root);
    std::vector<GameObject*> Visible(const glm::mat4& clip, bool cull) const;
    std::vector<GameObject*> Candidates(glm::vec3 origin, glm::vec3 ray, float distance) const;
    void Lines(std::vector<glm::vec3>& points, bool cells) const;

    const auto& Entries() const { return entries; }
    size_t Count() const { return entries.size(); }
    size_t Cells() const { return nodes.size(); }

private:
    struct Node {
        Box bounds;
        std::vector<size_t> objects, children;
    };

    std::vector<Node> nodes;
    std::vector<Entry> entries;
    size_t Split(const Box& box, const std::vector<size_t>& indices, int depth);
    std::vector<GameObject*> Query(const std::function<bool(const Box&)>& intersects) const;
};
