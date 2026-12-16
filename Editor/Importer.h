#pragma once
#include "../Core/Asset.h"

class Scene;

class Importer {
public:
    explicit Importer(std::filesystem::path project);
    bool Scan(bool rebuild = false);
    std::string Import(const std::filesystem::path& file);
    bool Drop(Scene& scene, const std::filesystem::path& file);
    bool Apply(const std::string& id, const ImportSettings& settings);
    bool Delete(const std::string& id);
    const Asset* Find(const std::string& id) const;
    std::vector<Asset> assets;
    std::string error;

private:
    std::filesystem::path source, library;
    bool Convert(Asset& asset, const std::string& signature, bool force);
    bool Model(Asset& asset, const std::filesystem::path& file);
};
