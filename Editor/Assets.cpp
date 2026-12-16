#include "Editor.h"
#include "../Modules/Scene.h"
#include "../Core/Components/MeshComponent.h"
#include "../Core/Components/TextureComponent.h"
#include <imgui.h>
#include <set>
#include <algorithm>

namespace {
void Drag(const char* type, const std::string& id, const std::string& label) {
    if (ImGui::BeginDragDropSource()) {
        ImGui::SetDragDropPayload(type, id.c_str(), id.size() + 1);
        ImGui::TextUnformatted(label.c_str());
        ImGui::EndDragDropSource();
    }
}

void FileSizes(double source, double library, const char* label) {
    if (source < 0 || library < 0) {
        ImGui::TextDisabled("Size unavailable. Refresh Assets.");
        return;
    }
    ImGui::TextWrapped("Source %.1f KiB    %s %.1f KiB", source, label, library);
}

long References(const Resources& library, const Asset& asset) {
    long total = 0;
    for (const auto& m : asset.meshes)
        total += library.References(m.id);
    for (const auto& t : asset.textures)
        total += library.References(t.id);
    return total;
}
}

std::string Editor::ResourcePicker(const std::string& id, bool meshes) {
    std::string label = id.empty() ? (meshes ? "Drop mesh here" : "Drop texture here") : id;
    for (const auto& asset : importer->assets)
        for (const auto& item : meshes ? asset.meshes : asset.textures)
            if (item.id == id) label = item.name;
    std::string picked;
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo(
            meshes ? "##mesh" : "##texture", label.c_str(), ImGuiComboFlags_HeightLarge)) {
        for (const auto& asset : importer->assets) {
            const auto& items = meshes ? asset.meshes : asset.textures;
            if (items.empty()) continue;
            if (asset.model) ImGui::TextDisabled("%s", asset.path.c_str());
            for (const auto& item : items) {
                ImGui::PushID(item.id.c_str());
                if (ImGui::Selectable(item.name.c_str(), item.id == id)) picked = item.id;
                ImGui::SetItemTooltip("%s\n%s", asset.path.c_str(), item.id.c_str());
                ImGui::PopID();
            }
        }
        ImGui::EndCombo();
    }
    if (ImGui::BeginDragDropTarget()) {
        if (const auto* data = ImGui::AcceptDragDropPayload(meshes ? "MESH" : "TEXTURE"))
            picked = static_cast<const char*>(data->Data);
        ImGui::EndDragDropTarget();
    }
    return picked;
}

void Editor::UpdateSizes(const Asset& asset) {
    const auto base = std::filesystem::u8path(Scene::AssetPath("config.xml")).parent_path();
    const auto sizeKB = [](const std::filesystem::path& path) {
        std::error_code error;
        const auto size = std::filesystem::file_size(path, error);
        return error ? -1.0 : size / 1024.0;
    };
    sourceKB = sizeKB(base / "Assets" / std::filesystem::u8path(asset.path));
    const auto name = subresource.empty() ? asset.id : subresource;
    const auto ext = subresource.empty() && asset.model ? ".model" : submesh ? ".mesh" : ".tex";
    libraryKB = sizeKB(base / "Library" / (name + ext));
}

void Editor::SelectAsset(const Asset& asset, const std::string& id, bool mesh) {
    assetId = asset.id;
    options = asset.settings;
    subresource = id;
    submesh = mesh;
    resetDetails = true;
    UpdateSizes(asset);
}

void Editor::ResourceDetails(Scene& scene, const Asset& asset) {
    auto& library = scene.Library();
    const auto& id = subresource;
    const auto refs = library.References(id);
    const bool wide = ImGui::GetContentRegionAvail().x > ImGui::GetFontSize() * 23;
    const bool columns = wide && ImGui::BeginTable("Usage", 2, ImGuiTableFlags_Resizable);
    if (columns) ImGui::TableNextColumn();
    const bool back = ImGui::Button("Back to file");
    ImGui::TextWrapped("%s", asset.path.c_str());
    ImGui::TextWrapped("%ld references    %.1f KiB on GPU (est.)", refs,
        library.Memory(id).bytes / 1024.0);
    if (!submesh && refs) {
        if (auto texture = library.GetTexture(id))
            ImGui::Text("%d x %d pixels", texture->width, texture->height);
    }
    FileSizes(sourceKB, libraryKB, "Library");
    ImGui::TextWrapped("UID %s", id.c_str());
    if (columns) ImGui::TableNextColumn();
    ImGui::SeparatorText("Used by");
    int count = 0;
    const auto visit = [&](auto& self, GameObject& object) -> void {
        const auto* m = object.GetComponent<MeshComponent>();
        const auto* t = object.GetComponent<TextureComponent>();
        if (submesh ? m && m->mesh && m->mesh->id == id
                    : t && t->texture && t->texture->id == id) {
            ++count;
            ImGui::PushID(&object);
            if (ImGui::Selectable(object.GetName().c_str(), scene.GetSelection() == &object)) {
                scene.Select(&object);
                objectSearch[0] = 0;
                revealSelection = true;
                showInspector = showHierarchy = true;
            }
            ImGui::PopID();
        }
        for (const auto& child : object.GetChildren())
            self(self, *child);
    };
    visit(visit, scene.Root());
    if (!count) ImGui::TextDisabled("Unused in this scene");
    if (columns) ImGui::EndTable();
    if (back) SelectAsset(asset, "", false);
}

void Editor::Assets(Scene& scene) {
    auto& library = scene.Library();
    const bool editing = scene.Mode() == Scene::State::Edit;
    ImGui::BeginDisabled(!editing);
    if (ImGui::Button("Refresh")) {
        const bool ok = importer->Scan();
        if (ok)
            for (const auto& a : importer->assets)
                library.Reload(a.id);
        if (const auto* active = importer->Find(assetId)) UpdateSizes(*active);
        Notify(ok ? "Assets refreshed" : importer->error);
    }
    ImGui::SetItemTooltip("Scan Assets and load changed meshes and textures");
    ImGui::SameLine();
    if (ImGui::Button("Rebuild Library")) {
        const bool ok = importer->Scan(true);
        if (ok)
            for (const auto& a : importer->assets)
                library.Reload(a.id);
        if (const auto* active = importer->Find(assetId)) UpdateSizes(*active);
        Notify(ok ? "Library rebuilt" : importer->error);
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::TextDisabled("%zu files   /   Drop files from Explorer", importer->assets.size());

    const float width = ImGui::GetContentRegionAvail().x;
    ImGui::SetNextItemWidth(width * .32f);
    ImGui::InputTextWithHint("##assets", "Find file or mesh", assetSearch, sizeof(assetSearch));
    ImGui::SameLine();
    ImGui::SetNextItemWidth(width * .16f);
    ImGui::Combo("##type", &assetType, "All types\0Models\0Textures\0Meshes\0");
    const bool filtering = *assetSearch || assetType;
    const auto matches = [&](const std::string& name) {
        return !*assetSearch || SDL_strcasestr(name.c_str(), assetSearch);
    };
    bool found = false;
    if (ImGui::BeginChild("Browser", {width * .49f, 0}, ImGuiChildFlags_Borders,
            ImGuiWindowFlags_HorizontalScrollbar)) {
        const auto folder = [&](auto& self, const std::string& prefix) -> void {
            std::set<std::string> seen;
            for (const auto& a : importer->assets) {
                if (a.path.rfind(prefix, 0) != 0) continue;
                if (filtering) {
                    const bool fileMatch = matches(a.path);
                    const auto match = [&](const ResourceInfo& item) {
                        return fileMatch || matches(item.name);
                    };
                    const bool model = (!assetType || assetType == 1) && a.model && fileMatch;
                    const bool mesh = (!assetType || assetType == 3)
                        && std::any_of(a.meshes.begin(), a.meshes.end(), match);
                    const bool texture = (!assetType || assetType == 2)
                        && std::any_of(a.textures.begin(), a.textures.end(), match);
                    if (!model && !mesh && !texture) continue;
                }
                found = true;
                const auto slash = a.path.find('/', prefix.size());
                if (!filtering && slash != std::string::npos) {
                    const auto path = a.path.substr(0, slash + 1);
                    if (!seen.insert(path).second) continue;
                    const auto name = path.substr(prefix.size());
                    const auto flags = path == "Street/" || path == "Imports/"
                                           ? ImGuiTreeNodeFlags_DefaultOpen
                                           : 0;
                    if (ImGui::TreeNodeEx(path.c_str(), flags, "%s", name.c_str())) {
                        self(self, path);
                        ImGui::TreePop();
                    }
                    continue;
                }
                ImGui::PushID(a.id.c_str());
                const auto file = a.path.substr(prefix.size());
                auto flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
                if (a.id == assetId && subresource.empty())
                    flags |= ImGuiTreeNodeFlags_Selected;
                if (filtering && a.model) ImGui::SetNextItemOpen(assetType != 1);
                if (!a.model) flags |= ImGuiTreeNodeFlags_Leaf;
                const bool open = ImGui::TreeNodeEx(
                    "file", flags, "%s   [%ld]", file.c_str(), References(library, a));
                if (ImGui::IsItemClicked()) {
                    SelectAsset(a, "", false);
                    if (a.model && ImGui::IsMouseDoubleClicked(0)) {
                        if (scene.ImportModel(a.id))
                            revealSelection = true;
                        else
                            Notify("Model unavailable");
                    }
                }
                if (!a.model) Drag("TEXTURE", a.id, file);
                if (open) {
                    if (a.model) {
                        const auto list = [&](const auto& items, bool mesh) {
                            if (assetType && assetType != (mesh ? 3 : 2)) return;
                            for (const auto& item : items) {
                                if (!matches(a.path) && !matches(item.name)) continue;
                                ImGui::PushID(item.id.c_str());
                                const auto refs = std::to_string(library.References(item.id));
                                const auto label = item.name + "   [" + refs + "]";
                                if (ImGui::Selectable(label.c_str(), item.id == subresource))
                                    SelectAsset(a, item.id, mesh);
                                Drag(mesh ? "MESH" : "TEXTURE", item.id, item.name);
                                ImGui::PopID();
                            }
                        };
                        list(a.meshes, true);
                        list(a.textures, false);
                    }
                    ImGui::TreePop();
                }
                ImGui::PopID();
            }
        };
        ImGui::PushID(filtering ? "results" : "folders");
        folder(folder, "");
        ImGui::PopID();
        if (!found) ImGui::TextDisabled("No matching resources");
    }
    ImGui::EndChild();
    ImGui::SameLine();

    if (ImGui::BeginChild("Import settings", {0, 0}, ImGuiChildFlags_Borders)) {
        if (resetDetails) {
            ImGui::SetScrollY(0);
            resetDetails = false;
        }
        const auto* asset = importer->Find(assetId);
        if (!asset) {
            ImGui::TextDisabled("ASSET DETAILS");
            ImGui::TextWrapped("Choose a file to change import settings. Numbers in brackets "
                               "show live references.");
            ImGui::TextWrapped("Expand a model and drag a mesh or texture to the Inspector.");
        } else if (!subresource.empty()) {
            ResourceDetails(scene, *asset);
        } else {
            ImGui::TextWrapped("%s", asset->path.c_str());
            FileSizes(sourceKB, libraryKB, asset->model ? "Model XML" : "Library");
            if (!asset->model && ImGui::Button("Show usage"))
                SelectAsset(*asset, asset->id, false);
            if (asset->model)
                ImGui::TextDisabled("Select a mesh or texture to see its usage.");
            ImGui::TextDisabled("UID %s", asset->id.c_str());
            const bool inUse = References(library, *asset) != 0;
            if (asset->model) {
                if (ImGui::Button("Add to scene")) {
                    if (scene.ImportModel(assetId))
                        revealSelection = true;
                    else
                        Notify("Model unavailable");
                }
            } else {
                ImGui::BeginDisabled(!scene.GetSelection());
                if (ImGui::Button("Apply to selection") && !scene.ApplyTexture(assetId))
                    Notify("Texture unavailable");
                ImGui::EndDisabled();
            }
            ImGui::SameLine();
            ImGui::BeginDisabled(!editing || inUse);
            if (ImGui::Button("Delete file")) ImGui::OpenPopup("Delete asset?");
            ImGui::EndDisabled();
            if (inUse && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                ImGui::SetTooltip("Remove all live references first");
            ImGui::BeginDisabled(!editing);
            if (asset->model) {
                ImGui::DragFloat("Scale", &options.scale, .01f, .0001f, 1000.f, "%.4f",
                    ImGuiSliderFlags_AlwaysClamp);
                ImGui::Combo("Axes", &options.axis, "Original\0Z up to Y up\0Y up to Z up\0");
                ImGui::Checkbox("Ignore cameras", &options.ignoreCameras);
                ImGui::Checkbox("Ignore lights", &options.ignoreLights);
                ImGui::TextWrapped("Hierarchy options apply to new instances.");
            } else {
                ImGui::Checkbox("Linear filtering", &options.linear);
                ImGui::Checkbox("Repeat", &options.repeat);
                ImGui::Checkbox("Flip X", &options.flipX);
                ImGui::SameLine();
                ImGui::Checkbox("Flip Y", &options.flipY);
            }

            if (ImGui::Button("Apply and reimport")) {
                if (importer->Apply(assetId, options)) {
                    library.Reload(assetId);
                    if (auto* updated = importer->Find(assetId)) UpdateSizes(*updated);
                    Notify("Import settings saved");
                } else
                    Notify(importer->error);
            }
            ImGui::EndDisabled();
            if (ImGui::BeginPopupModal(
                    "Delete asset?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
                ImGui::Text("Delete %s, its .meta and Library files?", asset->path.c_str());
                ImGui::TextUnformatted("Saved scenes that use this file may stop loading.");
                if (ImGui::Button("Delete")) {
                    Notify(importer->Delete(assetId) ? "Asset deleted" : importer->error);
                    assetId.clear();
                    ImGui::CloseCurrentPopup();
                }
                ImGui::SameLine();
                if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
                ImGui::EndPopup();
            }
        }
    }
    ImGui::EndChild();
}
