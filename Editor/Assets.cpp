#include "Editor.h"
#include "../Modules/Scene.h"
#include <imgui.h>
#include <set>

namespace {
void Drag(const char* type, const std::string& id, const std::string& label) {
    if (ImGui::BeginDragDropSource()) {
        ImGui::SetDragDropPayload(type, id.c_str(), id.size() + 1);
        ImGui::TextUnformatted(label.c_str());
        ImGui::EndDragDropSource();
    }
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

void Editor::Assets(Scene& scene) {
    auto& library = scene.Library();
    const bool editing = scene.Mode() == Scene::State::Edit;
    ImGui::BeginDisabled(!editing);
    if (ImGui::Button("Refresh")) {
        const bool ok = importer->Scan();
        if (ok)
            for (const auto& a : importer->assets)
                library.Reload(a.id);
        Notify(ok ? "Assets refreshed" : importer->error);
    }
    ImGui::SetItemTooltip("Scan Assets and load changed meshes and textures");
    ImGui::SameLine();
    if (ImGui::Button("Rebuild Library")) {
        const bool ok = importer->Scan(true);
        if (ok)
            for (const auto& a : importer->assets)
                library.Reload(a.id);
        Notify(ok ? "Library rebuilt" : importer->error);
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::TextDisabled("%zu files   /   Drop files from Explorer", importer->assets.size());

    const float width = ImGui::GetContentRegionAvail().x;
    if (ImGui::BeginChild("Browser", {width * .49f, 0}, ImGuiChildFlags_Borders,
            ImGuiWindowFlags_HorizontalScrollbar)) {
        const auto folder = [&](auto& self, const std::string& prefix) -> void {
            std::set<std::string> seen;
            for (const auto& a : importer->assets) {
                if (a.path.rfind(prefix, 0) != 0) continue;
                const auto slash = a.path.find('/', prefix.size());
                if (slash != std::string::npos) {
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
                if (a.id == assetId) flags |= ImGuiTreeNodeFlags_Selected;
                if (!a.model) flags |= ImGuiTreeNodeFlags_Leaf;
                const bool open = ImGui::TreeNodeEx(
                    "file", flags, "%s   [%ld]", file.c_str(), References(library, a));
                if (ImGui::IsItemClicked()) {
                    assetId = a.id;
                    options = a.settings;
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
                        for (const auto& m : a.meshes) {
                            ImGui::PushID(m.id.c_str());
                            ImGui::Selectable((m.name + "   ["
                                               + std::to_string(library.References(m.id)) + "]")
                                    .c_str());
                            Drag("MESH", m.id, m.name);
                            ImGui::PopID();
                        }
                        for (const auto& t : a.textures) {
                            ImGui::PushID(t.id.c_str());
                            ImGui::Selectable(t.name.c_str());
                            Drag("TEXTURE", t.id, t.name);
                            ImGui::PopID();
                        }
                    }
                    ImGui::TreePop();
                }
                ImGui::PopID();
            }
        };
        folder(folder, "");
    }
    ImGui::EndChild();
    ImGui::SameLine();

    if (ImGui::BeginChild("Import settings", {0, 0}, ImGuiChildFlags_Borders)) {
        const auto* asset = importer->Find(assetId);
        if (!asset) {
            ImGui::TextDisabled("ASSET DETAILS");
            ImGui::TextWrapped("Choose a file to change import settings. Numbers in brackets "
                               "show live references.");
            ImGui::TextWrapped("Expand a model and drag a mesh or texture to the Inspector.");
        } else {
            ImGui::TextWrapped("%s", asset->path.c_str());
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
