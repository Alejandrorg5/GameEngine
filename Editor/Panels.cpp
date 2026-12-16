#include "Editor.h"
#include "../Modules/Scene.h"
#include <imgui.h>

void Editor::Statistics(Scene& scene, float dt) {
    ImGui::SetNextWindowSize({340, 460}, ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Rendering statistics", &showStatistics)) {
        const auto& stats = scene.Stats();
        const auto total = scene.Tree().Count();
        const auto hidden = total - scene.drawn;
        const float fraction = total ? float(hidden) / total : 0;
        ImGui::Text("%.0f FPS    %.2f ms", ImGui::GetIO().Framerate, dt);
        ImGui::SeparatorText("Main view");
        ImGui::Text("Meshes drawn      %zu / %zu", scene.drawn, total);
        ImGui::Text("Meshes culled     %zu  (%.1f%%)", hidden, fraction * 100);
        ImGui::ProgressBar(fraction, {-1, 0}, "Culled");
        ImGui::Text("Triangles         %zu", stats.triangles);
        ImGui::Text("Mesh draws        %zu", scene.drawn);
        ImGui::Text("Shadow draws      %zu", stats.shadowDraws);
        ImGui::SeparatorText("Spatial queries");
        ImGui::Text("Octree cells      %zu", scene.Tree().Cells());
        ImGui::Text("Last pick         %zu candidates", scene.candidates);
        if (scene.colorFrustum && !gameView && scene.MainCamera()) {
            ImGui::SeparatorText("Game camera bounds");
            ImGui::TextColored({.25f, 1, .53f, 1}, "Inside       %zu", stats.boxes[0]);
            ImGui::TextColored({1, .86f, .18f, 1}, "Intersecting %zu", stats.boxes[1]);
            ImGui::TextColored({1, .36f, .35f, 1}, "Outside      %zu", stats.boxes[2]);
        }
        const auto usage = scene.Library().Memory();
        ImGui::SeparatorText("Shared resources");
        ImGui::Text("%zu meshes    %zu textures", usage.meshes, usage.textures);
        ImGui::Text("GPU estimate      %.2f MiB", usage.bytes / 1048576.0);
        ImGui::SetItemTooltip("Vertex and index buffers, RGBA textures and mipmaps");
    }
    ImGui::End();
}
