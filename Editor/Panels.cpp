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

void Editor::EnvironmentPanel(Scene& scene) {
    auto& env = scene.environment;
    ImGui::SetNextWindowSize({370, 535}, ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Environment", &showEnvironment)) {
        ImGui::SeparatorText("Sky");
        ImGui::Checkbox("Skybox", &env.sky);
        if (env.sky) {
            if (ImGui::Button("Clear")) {
                env.hour = 10;
                env.clouds = 0;
            }
            ImGui::SameLine();
            if (ImGui::Button("Cloudy")) {
                env.hour = 13;
                env.clouds = .95f;
            }
            ImGui::SameLine();
            if (ImGui::Button("Sunset")) env.hour = 17.8f;
            ImGui::SameLine();
            if (ImGui::Button("Night")) env.hour = 22;
            ImGui::SliderFloat("Clouds", &env.clouds, 0, 1, "%.2f",
                ImGuiSliderFlags_AlwaysClamp);
        } else
            ImGui::ColorEdit3("Background", &scene.background.x);

        ImGui::SeparatorText("Day and night");
        const int minutes = int(env.hour * 60);
        char clock[16];
        SDL_snprintf(clock, sizeof(clock), "%02d:%02d", minutes / 60, minutes % 60);
        ImGui::SliderFloat("Time", &env.hour, 0, 23.999f, clock,
            ImGuiSliderFlags_NoInput | ImGuiSliderFlags_NoRoundToFormat);
        ImGui::Checkbox("Advance during Play", &env.cycle);
        ImGui::BeginDisabled(!env.cycle);
        ImGui::SliderFloat("Speed", &env.speed, 0, 4, "%.2f h/s", ImGuiSliderFlags_AlwaysClamp);
        ImGui::EndDisabled();
        ImGui::SeparatorText("Sun");
        ImGui::SliderFloat("Direction", &env.azimuth, -180, 180, "%.0f deg",
            ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderFloat("Intensity", &env.intensity, 0, 3, "%.2f",
            ImGuiSliderFlags_AlwaysClamp);
        ImGui::ColorEdit3("Light", &env.sunlight.x, ImGuiColorEditFlags_NoInputs);
        ImGui::Checkbox("Sun shadows", &scene.shadows);
        ImGui::SeparatorText("Atmosphere");
        ImGui::Checkbox("Fog", &env.fog);
        ImGui::BeginDisabled(!env.fog);
        ImGui::SliderFloat("Start", &env.fogStart, 0, 500, "%.1f",
            ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderFloat("Density", &env.density, 0, .1f, "%.4f",
            ImGuiSliderFlags_AlwaysClamp);
        ImGui::ColorEdit3("Fog color", &env.fogColor.x, ImGuiColorEditFlags_NoInputs);
        ImGui::EndDisabled();
    }
    ImGui::End();
}
