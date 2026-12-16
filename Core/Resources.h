#pragma once
#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>

class Mesh;

struct Texture {
    ~Texture();
    unsigned handle = 0;
    int width = 0, height = 0;
    std::string id;
};

class Resources {
public:
    explicit Resources(std::filesystem::path folder) : library(std::move(folder)) {}

    std::shared_ptr<Mesh> GetMesh(const std::string& id);
    std::shared_ptr<Texture> GetTexture(const std::string& id);
    long References(const std::string& id) const;
    struct Usage {
        size_t meshes = 0, textures = 0, bytes = 0;
    };
    Usage Memory(const std::string& id = {}) const;
    void Reload(const std::string& asset);

    const auto& Folder() const { return library; }

private:
    std::filesystem::path library;
    std::unordered_map<std::string, std::weak_ptr<Mesh>> meshes;
    std::unordered_map<std::string, std::weak_ptr<Texture>> textures;
};
