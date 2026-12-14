#pragma once
#include <filesystem>
#include <string>
#include <vector>
#include <pugixml.hpp>
#include <glm/glm.hpp>

struct ImportSettings {
    float scale = 1;
    int axis = 0;
    bool ignoreCameras = true, ignoreLights = true;
    bool linear = true, repeat = true, flipX = false, flipY = false;
};

struct ResourceInfo {
    std::string id, name;
};

struct Asset {
    std::string path, id;
    ImportSettings settings;
    std::vector<ResourceInfo> meshes, textures;
    bool model = false;
};

inline void WriteVector(pugi::xml_node parent, const char* name, glm::vec3 value) {
    auto node = parent.append_child(name);
    node.append_attribute("x") = value.x;
    node.append_attribute("y") = value.y;
    node.append_attribute("z") = value.z;
}

inline glm::vec3 ReadVector(pugi::xml_node parent, const char* name, glm::vec3 fallback = {}) {
    const auto node = parent.child(name);
    return {node.attribute("x").as_float(fallback.x), node.attribute("y").as_float(fallback.y),
            node.attribute("z").as_float(fallback.z)};
}
