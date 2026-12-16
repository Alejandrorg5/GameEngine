#define NOMINMAX
#include <windows.h>
#include <psapi.h>
#include "Editor.h"
#include "../Modules/Scene.h"
#include "../Modules/Input.h"
#include <functional>
#include "../Core/Components/MeshComponent.h"
#include "../Core/Components/CameraComponent.h"
#include "../Core/Components/TextureComponent.h"
#include "../Core/Components/TransformComponent.h"
#include "../Modules/Engine.h"
#include "../Modules/Window.h"
#include "../Modules/Log.h"
#include <imgui.h>
#include <imgui_internal.h>
#include <ImGuizmo.h>
#include <glm/gtc/type_ptr.hpp>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_opengl3.h>
#include <IL/il.h>
#include <assimp/version.h>
#include <algorithm>

namespace {
void DockPanels() {
    const auto* viewport = ImGui::GetMainViewport();
    const ImGuiID dock = ImHashStr("Editor workspace");
    if (!ImGui::DockBuilderGetNode(dock)) {
        ImGui::DockBuilderAddNode(dock, ImGuiDockNodeFlags_DockSpace);
        ImGui::DockBuilderSetNodeSize(dock, viewport->WorkSize);
        ImGuiID center = dock;
        const auto left =
            ImGui::DockBuilderSplitNode(center, ImGuiDir_Left, 0.18f, nullptr, &center);
        const auto right =
            ImGui::DockBuilderSplitNode(center, ImGuiDir_Right, 0.29f, nullptr, &center);
        const auto bottom =
            ImGui::DockBuilderSplitNode(center, ImGuiDir_Down, 0.30f, nullptr, &center);
        ImGui::DockBuilderDockWindow("Hierarchy", left);
        ImGui::DockBuilderDockWindow("Inspector", right);
        ImGui::DockBuilderDockWindow("Scene", center);
        ImGui::DockBuilderDockWindow("Assets", bottom);
        ImGui::DockBuilderDockWindow("Console", bottom);
        ImGui::DockBuilderFinish(dock);
    }
    ImGui::DockSpaceOverViewport(dock, viewport);
}

void CollectTextures(GameObject& node, std::vector<TextureComponent*>& textures) {
    if (auto* texture = node.GetComponent<TextureComponent>()) textures.push_back(texture);
    for (const auto& child : node.GetChildren())
        CollectTextures(*child, textures);
}

void Link(const char* label, const char* url) {
    if (ImGui::Button(label) && !SDL_OpenURL(url)) LOG("Cannot open link: %s", SDL_GetError());
}
}

bool Editor::Awake() {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_DockingEnable;
    if (char* directory = SDL_GetPrefPath("GameEngine", "Editor")) {
        layoutPath = std::string(directory) + "workspace-e2.ini";
        SDL_free(directory);
        io.IniFilename = layoutPath.c_str();
    }
    ImGui::StyleColorsDark();
    auto& style = ImGui::GetStyle();
    auto& colors = style.Colors;
    colors[ImGuiCol_WindowBg] = {0.085f, 0.10f, 0.13f, 1};
    colors[ImGuiCol_ChildBg] = {0.07f, 0.085f, 0.11f, 1};
    colors[ImGuiCol_MenuBarBg] = {0.055f, 0.07f, 0.095f, 1};
    colors[ImGuiCol_Text] = {0.89f, 0.92f, 0.96f, 1};
    colors[ImGuiCol_TextDisabled] = {0.59f, 0.65f, 0.72f, 1};
    colors[ImGuiCol_Border] = {0.20f, 0.24f, 0.30f, 1};
    colors[ImGuiCol_Header] = colors[ImGuiCol_Button] = {0.14f, 0.22f, 0.29f, 1};
    colors[ImGuiCol_HeaderHovered] = colors[ImGuiCol_ButtonHovered] = {0.15f, 0.35f, 0.42f, 1};
    colors[ImGuiCol_HeaderActive] = colors[ImGuiCol_ButtonActive] = {0.09f, 0.45f, 0.49f, 1};
    colors[ImGuiCol_CheckMark] = colors[ImGuiCol_SliderGrab] = {0.28f, 0.87f, 0.77f, 1};
    colors[ImGuiCol_Tab] = colors[ImGuiCol_TabDimmed] = {0.11f, 0.135f, 0.17f, 1};
    colors[ImGuiCol_TabSelected] =
        colors[ImGuiCol_TabDimmedSelected] = {0.17f, 0.25f, 0.32f, 1};
    colors[ImGuiCol_TabSelectedOverline] = colors[ImGuiCol_CheckMark];
    colors[ImGuiCol_FrameBg] = {0.13f, 0.16f, 0.21f, 1};
    colors[ImGuiCol_TitleBg] = colors[ImGuiCol_TitleBgActive] = colors[ImGuiCol_MenuBarBg];
    style.FramePadding = {7, 5};
    style.ScrollbarSize = 11;
    style.GrabRounding = 3;
    style.TabRounding = 3;
    wchar_t fonts[MAX_PATH]{};
    GetWindowsDirectoryW(fonts, MAX_PATH);
    const auto face = std::filesystem::path(fonts) / "Fonts/segoeui.ttf";
    if (std::filesystem::is_regular_file(face))
        io.Fonts->AddFontFromFileTTF(face.u8string().c_str(), 16);
    style.FontSizeBase = 16;
    style.IndentSpacing = 13;
    style.WindowRounding = 0.0f;
    style.FrameRounding = 3.0f;
    style.WindowPadding = ImVec2(10, 10);
    style.ItemSpacing = ImVec2(8, 6);
    const float scale = SDL_GetWindowDisplayScale(Engine::GetInstance().GetWindow().Handle());
    if (scale > 0) {
        style.FontScaleDpi = scale;
        style.ScaleAllSizes(scale);
    }
    if (!ImGui_ImplSDL3_InitForOpenGL(Engine::GetInstance().GetWindow().Handle(),
            Engine::GetInstance().GetWindow().Context()))
        return false;
    if (!ImGui_ImplOpenGL3_Init("#version 330 core")) return false;
    Engine::GetInstance().GetInput().SetEventHandler(ProcessEvent);
    auto& scene = Engine::GetInstance().GetScene();
    importer = std::make_unique<Importer>(scene.Library().Folder().parent_path());
    if (!importer->Scan()) Notify(importer->error);
    scene.onDrop = [this, &scene](const char* path) {
        if (!path) return;
        if (importer->Drop(scene, std::filesystem::u8path(path))) {
            revealSelection = true;
            showAssets = true;
            Notify("Asset imported");
        } else
            Notify(importer->error.empty() ? "Import failed" : importer->error);
    };
    LOG("Editor initialized: Dear ImGui %s", IMGUI_VERSION);
    return true;
}

bool Editor::Start() {
    ResetView(Engine::GetInstance().GetScene());
    return true;
}

bool Editor::Update(float dt) {
    Draw(Engine::GetInstance().GetScene(), dt);
    return true;
}

void Editor::ProcessEvent(const SDL_Event& event) {
    if (ImGui::GetCurrentContext()) ImGui_ImplSDL3_ProcessEvent(&event);
}

namespace {
bool Matches(GameObject& object, const char* text) {
    if (SDL_strcasestr(object.GetName().c_str(), text)) return true;
    for (const auto& child : object.GetChildren())
        if (Matches(*child, text)) return true;
    return false;
}
}

void Editor::Hierarchy(GameObject& object, Scene& scene) {
    if (*objectSearch && !Matches(object, objectSearch)) return;
    ImGui::PushID(&object);
    auto flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth
                 | ImGuiTreeNodeFlags_DefaultOpen;
    if (object.GetComponent<MeshComponent>()) flags &= ~ImGuiTreeNodeFlags_DefaultOpen;
    if (scene.GetSelection() == &object) flags |= ImGuiTreeNodeFlags_Selected;
    if (object.GetChildren().empty()) flags |= ImGuiTreeNodeFlags_Leaf;
    if (*objectSearch) ImGui::SetNextItemOpen(true);
    if (revealSelection) {
        for (auto* ancestor = scene.GetSelection(); ancestor;
            ancestor = ancestor->GetParent()) {
            if (ancestor == &object) {
                ImGui::SetNextItemOpen(true);
                break;
            }
        }
    }
    const bool open = ImGui::TreeNodeEx("node", flags, "%s", object.GetName().c_str());
    if (revealSelection && scene.GetSelection() == &object) ImGui::SetScrollHereY();
    if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) {
        scene.Select(&object);
        transformRejected = false;
    }
    if (&object != &scene.Root() && ImGui::BeginDragDropSource()) {
        auto* dragged = &object;
        ImGui::SetDragDropPayload("OBJECT", &dragged, sizeof(dragged));
        ImGui::TextUnformatted(object.GetName().c_str());
        ImGui::EndDragDropSource();
    }
    if (ImGui::BeginDragDropTarget()) {
        if (const auto* payload = ImGui::AcceptDragDropPayload("OBJECT")) {
            moveObject = *static_cast<GameObject**>(payload->Data);
            moveParent = &object;
        }
        ImGui::EndDragDropTarget();
    }
    if (ImGui::BeginPopupContextItem("Object actions")) {
        if (ImGui::MenuItem("New child")) scene.Select(&object.AddChild("Empty"));
        if (&object != &scene.Root() && ImGui::MenuItem("Duplicate", "Ctrl+D")) {
            scene.Select(&object);
            duplicate = true;
        }
        if (&object != &scene.Root() && ImGui::MenuItem("Move to root")) {
            moveObject = &object;
            moveParent = &scene.Root();
        }
        if (&object != &scene.Root() && ImGui::MenuItem("Delete", "Del"))
            deleteRequest = &object;
        ImGui::EndPopup();
    }
    if (open) {
        for (auto& child : object.GetChildren())
            Hierarchy(*child, scene);
        ImGui::TreePop();
    }
    ImGui::PopID();
}

void Editor::Inspector(Scene& scene) {
    auto* selectedObject = scene.GetSelection();
    if (!selectedObject) {
        ImGui::SeparatorText("StreetEnvironment");
        ImGui::TextWrapped(
            "Click a building or choose an object in Hierarchy to edit its components.");
        ImGui::SeparatorText("Navigation");
        ImGui::TextDisabled("Right mouse + WASD");
        ImGui::TextUnformatted("Fly through the scene");
        ImGui::TextDisabled("Alt + left mouse");
        ImGui::TextUnformatted("Orbit around selection");
        ImGui::TextDisabled("F / Mouse wheel");
        ImGui::TextUnformatted("Frame selection / Zoom");
        if (ImGui::Button("Reset view")) ResetView(scene);
        ImGui::SeparatorText("Rendering");
        ImGui::Text("%zu / %zu meshes visible", scene.drawn, scene.Tree().Count());
        ImGui::Text("%zu octree cells", scene.Tree().Cells());
        ImGui::Text("%zu candidates on last pick", scene.candidates);
        ImGui::TextDisabled("Open Debug for overlays");
        return;
    }
    ImGui::PushID(selectedObject);
    if (ImGui::Button("+ Child")) scene.Select(&selectedObject->AddChild("Empty"));
    if (selectedObject != &scene.Root()) {
        ImGui::SameLine();
        if (ImGui::Button("Delete")) deleteRequest = selectedObject;
        ImGui::SetNextItemWidth(-1);
        const auto label = "Parent   " + selectedObject->GetParent()->GetName();
        if (ImGui::BeginCombo("##parent", label.c_str())) {
            const auto list = [&](auto& self, GameObject& candidate, int depth) -> void {
                if (&candidate == selectedObject) return;
                ImGui::PushID(&candidate);
                const auto text = std::string(depth * 2, ' ') + candidate.GetName();
                if (ImGui::Selectable(
                        text.c_str(), &candidate == selectedObject->GetParent())) {
                    moveObject = selectedObject;
                    moveParent = &candidate;
                }
                ImGui::PopID();
                for (const auto& child : candidate.GetChildren())
                    self(self, *child, depth + 1);
            };
            list(list, scene.Root(), 0);
            ImGui::EndCombo();
        }
    }
    if (selectedObject != nullptr) {
        // Editamos el nombre del objeto seleccionado.
        char nameBuffer[128];
        strncpy_s(nameBuffer, sizeof(nameBuffer), selectedObject->GetName().c_str(), _TRUNCATE);
        if (ImGui::InputText("Name", nameBuffer, sizeof(nameBuffer))) {
            selectedObject->SetName(nameBuffer);
        }

        ImGui::Separator();

        if (ImGui::Button("Components")) ImGui::OpenPopup("Component actions");
        if (ImGui::BeginPopup("Component actions")) {
            if (ImGui::MenuItem("Add camera", nullptr, false,
                    !selectedObject->GetComponent<CameraComponent>()))
                selectedObject->AddComponent<CameraComponent>();

            if (ImGui::MenuItem("Remove camera", nullptr, false,
                    selectedObject->GetComponent<CameraComponent>() != nullptr))
                selectedObject->RemoveComponent<CameraComponent>();

            if (ImGui::MenuItem("Add transform", nullptr, false,
                    !selectedObject->GetComponent<TransformComponent>()))
                selectedObject->AddComponent<TransformComponent>();

            if (ImGui::MenuItem("Remove transform", nullptr, false,
                    selectedObject->GetComponent<TransformComponent>() != nullptr))
                selectedObject->RemoveComponent<TransformComponent>();

            if (ImGui::MenuItem("Add mesh", nullptr, false,
                    !selectedObject->GetComponent<MeshComponent>()))
                selectedObject->AddComponent<MeshComponent>();

            if (ImGui::MenuItem("Add texture", nullptr, false,
                    !selectedObject->GetComponent<TextureComponent>()))
                selectedObject->AddComponent<TextureComponent>();

            if (ImGui::MenuItem("Remove mesh", nullptr, false,
                    selectedObject->GetComponent<MeshComponent>() != nullptr))
                selectedObject->RemoveComponent<MeshComponent>();

            if (ImGui::MenuItem("Remove texture", nullptr, false,
                    selectedObject->GetComponent<TextureComponent>() != nullptr))
                selectedObject->RemoveComponent<TextureComponent>();

            ImGui::EndPopup();
        }

        // Ajustamos la posición, la rotación y la escala respecto al padre.
        if (selectedObject->GetComponent<TransformComponent>() != nullptr) {
            if (ImGui::CollapsingHeader("Transform", ImGuiTreeNodeFlags_DefaultOpen)) {
                ImGui::DragFloat3("Position",
                    &selectedObject->GetComponent<TransformComponent>()->position.x, 0.1f);
                ImGui::DragFloat3("Rotation",
                    &selectedObject->GetComponent<TransformComponent>()->rotation.x, 0.5f);
                ImGui::DragFloat3("Scale",
                    &selectedObject->GetComponent<TransformComponent>()->scale.x, 0.05f);
            }
        }

        auto* meshComponent = selectedObject->GetComponent<MeshComponent>();
        if (meshComponent && ImGui::CollapsingHeader("Mesh", ImGuiTreeNodeFlags_DefaultOpen)) {
            auto& mesh = meshComponent->mesh;
            auto id = ResourcePicker(mesh ? mesh->id : "", true);
            if (!id.empty()) mesh = scene.Library().GetMesh(id);
            const size_t vertices = mesh ? mesh->vertices.size() : 0;
            const size_t indices = mesh ? mesh->indices.size() : 0;
            if (mesh) ImGui::TextDisabled("%ld references", mesh.use_count());
            ImGui::Text("Vertices: %zu", vertices);
            ImGui::Text("Indices: %zu", indices);
            ImGui::Text("Triangles: %zu", indices / 3);
            if (vertices == 0)
                ImGui::TextWrapped("Select a mesh child to inspect its geometry.");
            ImGui::BeginDisabled(vertices == 0);
            ImGui::Checkbox("Vertex normals", &meshComponent->showVertexNormals);
            ImGui::Checkbox("Face normals", &meshComponent->showFaceNormals);
            if (meshComponent->showVertexNormals || meshComponent->showFaceNormals)
                ImGui::DragFloat(
                    "Normal length", &meshComponent->normalLength, 0.01f, 0.01f, 10.0f);
            ImGui::EndDisabled();
        }

        TextureComponent* texComp = selectedObject->GetComponent<TextureComponent>();
        if (texComp != nullptr) {
            if (ImGui::CollapsingHeader("Texture", ImGuiTreeNodeFlags_DefaultOpen)) {
                ImGui::ColorEdit3("Tint", &texComp->tint.x, ImGuiColorEditFlags_NoInputs);
                ImGui::SameLine();
                ImGui::Checkbox("Paving", &texComp->paving);
                auto& texture = texComp->texture;
                auto id = ResourcePicker(texture ? texture->id : "", false);
                if (!id.empty()) {
                    texture = scene.Library().GetTexture(id);
                    texComp->SetChecker(false);
                    texComp->tint = glm::vec3(1);
                    texComp->paving = false;
                }
                if (texture) {
                    ImGui::TextDisabled("%d x %d   /   %ld references", texture->width,
                        texture->height, texture.use_count());
                    const float w = std::min(130.f, ImGui::GetContentRegionAvail().x);
                    ImGui::Image(static_cast<ImTextureID>(texture->handle),
                        {w, w * texture->height / texture->width});
                }
            }
        }

        auto* lens = selectedObject->GetComponent<CameraComponent>();
        if (lens && ImGui::CollapsingHeader("Camera", ImGuiTreeNodeFlags_DefaultOpen)) {
            if (scene.MainCamera() == lens)
                ImGui::TextDisabled("Active game camera");
            else if (ImGui::Button("Make active"))
                scene.SetCamera(lens);
            ImGui::SliderFloat(
                "FOV", &lens->fov, 5, 160, "%.1f deg", ImGuiSliderFlags_AlwaysClamp);
            ImGui::DragFloat("Near", &lens->nearPlane, 0.01f, 0.001f, lens->farPlane - 0.01f,
                "%.3f", ImGuiSliderFlags_AlwaysClamp);
            ImGui::DragFloat("Far", &lens->farPlane, 1, lens->nearPlane + 0.01f, 50000, "%.1f",
                ImGuiSliderFlags_AlwaysClamp);
            ImGui::Checkbox("Frustum culling", &lens->culling);
            if (ImGui::Button("Align to editor view"))
                transformRejected =
                    !selectedObject->SetGlobalMatrix(glm::inverse(camera.GetViewMatrix()));
        }

        std::vector<TextureComponent*> textures;
        CollectTextures(*selectedObject, textures);
        if (!textures.empty()) {
            bool checker = textures.front()->ShowsChecker();
            if (ImGui::Checkbox("Checker texture", &checker))
                for (auto* texture : textures)
                    texture->SetChecker(checker);
        }
    }
    ImGui::PopID();
}

void Editor::Configuration(Scene& scene) {
    ImGui::Text("FPS: %.1f", ImGui::GetIO().Framerate);
    ImGui::PlotLines("##FPS", fps.data(), static_cast<int>(fps.size()), fpsOffset,
        "Frames per second", 0, FLT_MAX, ImVec2(-1, 80));

    if (ImGui::CollapsingHeader("Engine", ImGuiTreeNodeFlags_DefaultOpen)) {
        int limit = Engine::GetInstance().GetFrameLimit();
        if (ImGui::SliderInt("FPS limit", &limit, 0, 300))
            Engine::GetInstance().SetFrameLimit(limit);
        ImGui::TextDisabled("0 = unlimited");
    }

    if (ImGui::CollapsingHeader("Renderer", ImGuiTreeNodeFlags_DefaultOpen)) {
        int interval = 0;
        SDL_GL_GetSwapInterval(&interval);
        bool vsync = interval != 0;
        if (ImGui::Checkbox("VSync", &vsync) && !SDL_GL_SetSwapInterval(vsync ? 1 : 0))
            LOG("VSync: %s", SDL_GetError());
        ImGui::Checkbox("Depth test", scene.GetDepthTest());
        ImGui::Checkbox("Wireframe", scene.GetWireframe());
        ImGui::Checkbox("Grid", scene.GetShowGrid());
        if (scene.environment.sky) {
            if (ImGui::Button("Edit sky and lighting")) showEnvironment = true;
        } else
            ImGui::ColorEdit3("Background", &scene.background.x);
    }

    if (ImGui::CollapsingHeader("Window")) {
        auto* window = Engine::GetInstance().GetWindow().Handle();
        int size[2];
        SDL_GetWindowSize(window, &size[0], &size[1]);
        if (ImGui::InputInt2("Size", size, ImGuiInputTextFlags_EnterReturnsTrue))
            SDL_SetWindowSize(window, std::max(size[0], 800), std::max(size[1], 600));
        const auto flags = SDL_GetWindowFlags(window);
        bool fullscreen = flags & SDL_WINDOW_FULLSCREEN,
             borderless = flags & SDL_WINDOW_BORDERLESS;
        bool resizable = flags & SDL_WINDOW_RESIZABLE;
        if (ImGui::Checkbox("Fullscreen", &fullscreen))
            SDL_SetWindowFullscreen(window, fullscreen);
        if (ImGui::Checkbox("Borderless", &borderless))
            SDL_SetWindowBordered(window, !borderless);
        if (ImGui::Checkbox("Resizable", &resizable)) SDL_SetWindowResizable(window, resizable);
    }

    if (ImGui::CollapsingHeader("Input / Camera")) {
        ImGui::DragFloat("Move speed", camera.GetMoveSpeed(), 0.1f, 0.1f, 100.0f);
        ImGui::DragFloat("Look sensitivity", camera.GetSensitivity(), 0.01f, 0.01f, 2.0f);
        ImGui::DragFloat("Zoom speed", camera.GetZoomSens(), 0.1f, 0.1f, 100.0f);
        ImGui::TextWrapped("RMB + WASD: move / look. Shift: double speed. Alt + LMB: orbit "
                           "selection. Wheel: zoom. F: focus.");
    }
    if (ImGui::CollapsingHeader("Hardware / Memory / Libraries")) {
        PROCESS_MEMORY_COUNTERS memory{};
        memory.cb = sizeof(memory);
        if (GetProcessMemoryInfo(GetCurrentProcess(), &memory, sizeof(memory)))
            ImGui::Text("Process RAM: %.1f MiB", memory.WorkingSetSize / (1024.0 * 1024.0));
        ImGui::Text("System RAM: %d MiB", SDL_GetSystemRAM());
        ImGui::Text("CPU logical cores: %d", SDL_GetNumLogicalCPUCores());
        ImGui::TextWrapped("GPU: %s", reinterpret_cast<const char*>(glGetString(GL_RENDERER)));
        ImGui::TextWrapped(
            "OpenGL: %s", reinterpret_cast<const char*>(glGetString(GL_VERSION)));
        const int version = SDL_GetVersion();
        ImGui::Text("SDL %d.%d.%d", SDL_VERSIONNUM_MAJOR(version),
            SDL_VERSIONNUM_MINOR(version), SDL_VERSIONNUM_MICRO(version));
        ImGui::Text("DevIL %s", ilGetString(IL_VERSION_NUM));
        ImGui::Text(
            "Assimp %u.%u.%u", aiGetVersionMajor(), aiGetVersionMinor(), aiGetVersionPatch());
        ImGui::Text("Dear ImGui %s", IMGUI_VERSION);
    }
}

void Editor::About() {
    ImGui::TextUnformatted("GameEngine 2.0");
    ImGui::Separator();
    ImGui::TextUnformatted("Hugo Escobar (Hugg_ESC)");
    Link("Hugo on GitHub", "https://github.com/HuggoESC");
    ImGui::TextUnformatted("Alejandro Rodriguez (Alejandrorg5)");
    Link("Alejandro on GitHub", "https://github.com/Alejandrorg5");
    ImGui::Separator();
    ImGui::TextWrapped(
        "Additional models: Kenney Car Kit and KayKit Furniture Bits (Kay Lousberg), CC0.");
    ImGui::TextWrapped(
        "Libraries: SDL3, OpenGL, GLAD, GLM, Dear ImGui, ImGuizmo, Assimp, DevIL and pugixml.");
    ImGui::TextWrapped("MIT License. Copyright (c) 2026 Hugo Escobar and Alejandro Rodriguez.");
    ImGui::TextWrapped(
        "Permission is hereby granted, free of charge, to any person obtaining a copy of this "
        "software and associated documentation files (the Software), to deal in the Software "
        "without restriction, including without limitation the rights to use, copy, modify, "
        "merge, publish, distribute, sublicense, and/or sell copies of the Software, and to "
        "permit persons to whom the Software is furnished to do so, subject to the following "
        "conditions:");
    ImGui::TextWrapped("The above copyright notice and this permission notice shall be "
                       "included in all copies or substantial portions of the Software.");
    ImGui::TextWrapped(
        "THE SOFTWARE IS PROVIDED AS IS, WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, "
        "INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A "
        "PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT "
        "HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF "
        "CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE "
        "OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.");
}

void Editor::Draw(Scene& scene, float dt) {
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    ImGuizmo::BeginFrame();
    fps[fpsOffset] = dt > 0 ? 1000.0f / dt : 0;
    fpsOffset = (fpsOffset + 1) % static_cast<int>(fps.size());
    if (ImGui::BeginMainMenuBar()) {
        const bool editing = scene.Mode() == Scene::State::Edit;
        const auto file = scene.Library().Folder().parent_path() / "Project.scene";
        const bool shortcut = ImGui::GetIO().KeyCtrl && !ImGui::GetIO().WantTextInput
                              && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId);
        if (shortcut && !ImGuizmo::IsUsing() && !ImGui::IsAnyItemActive()
            && !ImGui::IsMouseDown(ImGuiMouseButton_Right)
            && ImGui::IsKeyPressed(ImGuiKey_D, false))
            duplicate = true;
        bool save = shortcut && ImGui::IsKeyPressed(ImGuiKey_S, false);
        bool load = shortcut && ImGui::IsKeyPressed(ImGuiKey_O, false);

        if (ImGui::BeginMenu("File")) {
            if (ImGui::MenuItem("Save scene", "Ctrl+S", false, editing)) save = true;
            if (ImGui::MenuItem("Load scene", "Ctrl+O", false, editing)) load = true;
            ImGui::Separator();
            if (ImGui::MenuItem("Exit")) {
                SDL_Event quit{};
                quit.type = SDL_EVENT_QUIT;
                SDL_PushEvent(&quit);
            }
            ImGui::EndMenu();
        }
        if (editing && save)
            Notify(scene.Save(file) ? "Saved Project.scene" : "Cannot save Project.scene");
        if (editing && load) ImGui::OpenPopup("Load Project.scene?");

        if (ImGui::BeginPopupModal(
                "Load Project.scene?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextUnformatted("Replace the current scene? Unsaved edits will be lost.");
            if (ImGui::Button("Load")) {
                if (scene.Load(file)) {
                    revealSelection = true;
                    Notify("Scene loaded");
                } else
                    Notify("Cannot load scene. Check Project.scene and its resources.");
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }

        if (ImGui::BeginMenu("View")) {
            ImGui::MenuItem("Assets", nullptr, &showAssets);
            ImGui::MenuItem("Scene", nullptr, &showScene);
            ImGui::MenuItem("Hierarchy", nullptr, &showHierarchy);
            ImGui::MenuItem("Inspector", nullptr, &showInspector);
            ImGui::MenuItem("Console", nullptr, &showConsole);
            ImGui::MenuItem("Environment", nullptr, &showEnvironment);
            ImGui::MenuItem("Camera preview", nullptr, &showPreview);
            ImGui::MenuItem("Rendering statistics", nullptr, &showStatistics);
            ImGui::MenuItem("Configuration", nullptr, &showConfiguration);
            ImGui::MenuItem("About", nullptr, &showAbout);
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Create")) {
            if (ImGui::MenuItem("Empty")) scene.Select(&scene.Root().AddChild("Empty"));
            if (ImGui::MenuItem("Camera")) {
                auto& object = scene.Root().AddChild("Camera");
                object.AddComponent<CameraComponent>();
                object.SetGlobalMatrix(glm::inverse(camera.GetViewMatrix()));
                scene.Select(&object);
            }
            if (ImGui::MenuItem("Cube")) scene.CreatePrimitive(Scene::Primitive::Cube);
            if (ImGui::MenuItem("Sphere")) scene.CreatePrimitive(Scene::Primitive::Sphere);
            if (ImGui::MenuItem("Pyramid")) scene.CreatePrimitive(Scene::Primitive::Pyramid);
            if (ImGui::MenuItem("Cylinder")) scene.CreatePrimitive(Scene::Primitive::Cylinder);
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Help")) {
            if (ImGui::MenuItem("Documentation"))
                SDL_OpenURL("https://github.com/Alejandrorg5/GameEngine/tree/main/docs");
            if (ImGui::MenuItem("Report a bug"))
                SDL_OpenURL("https://github.com/Alejandrorg5/GameEngine/issues");
            if (ImGui::MenuItem("Latest release"))
                SDL_OpenURL("https://github.com/Alejandrorg5/GameEngine/releases");
            ImGui::MenuItem("About", nullptr, &showAbout);
            ImGui::EndMenu();
        }
        Toolbar(scene);
        ImGui::EndMainMenuBar();
    }

    DockPanels();

    if (showHierarchy) {
        if (ImGui::Begin("Hierarchy", &showHierarchy)) {
            const bool canDelete =
                scene.GetSelection() && scene.GetSelection() != &scene.Root();
            if (ImGui::Button("+ Empty")) scene.Select(&scene.Root().AddChild("Empty"));
            ImGui::SameLine();
            ImGui::BeginDisabled(!canDelete || ImGuizmo::IsUsing());
            if (ImGui::Button("Delete selected")) deleteRequest = scene.GetSelection();
            ImGui::EndDisabled();
            if (ImGui::IsWindowFocused() && !ImGui::GetIO().WantTextInput
                && !ImGuizmo::IsUsing() && ImGui::IsKeyPressed(ImGuiKey_Delete, false)
                && canDelete)
                deleteRequest = scene.GetSelection();
            ImGui::Separator();
            ImGui::SetNextItemWidth(-1);
            ImGui::InputTextWithHint("##objects", "Find object", objectSearch,
                sizeof(objectSearch));
            if (*objectSearch && !Matches(scene.Root(), objectSearch))
                ImGui::TextDisabled("No matching objects");
            ImGui::PushID(*objectSearch ? "results" : "tree");
            Hierarchy(scene.Root(), scene);
            ImGui::PopID();
            revealSelection = false;
        }
        ImGui::End();
    }

    if (duplicate) {
        duplicate = false;
        if (scene.DuplicateSelection()) {
            revealSelection = true;
            transformRejected = false;
            Notify("Copy selected. Move it to separate the two objects.");
        } else
            Notify("Select an object below the scene root to duplicate it.");
    }

    if (showInspector) {
        if (ImGui::Begin("Inspector", &showInspector)) Inspector(scene);
        ImGui::End();
    }

    if (moveObject) {
        if (moveObject->GetParent() != moveParent && !moveObject->Reparent(*moveParent))
            Notify("Cannot move here. Check the hierarchy and parent scale.");
        else {
            scene.Select(moveObject);
            revealSelection = true;
        }
        moveObject = moveParent = nullptr;
    }

    if (showAssets) {
        if (ImGui::Begin("Assets", &showAssets)) Assets(scene);
        ImGui::End();
    }

    if (showConsole) {
        if (ImGui::Begin("Console", &showConsole)) {
            if (ImGui::Button("Clear")) ClearLogMessages();
            ImGui::SameLine();
            ImGui::TextUnformatted("Import, initialization and errors");
            if (ImGui::BeginChild("Messages", ImVec2(0, 0), ImGuiChildFlags_None,
                    ImGuiWindowFlags_HorizontalScrollbar)) {
                const bool atBottom = ImGui::GetScrollY() >= ImGui::GetScrollMaxY();
                const auto messages = GetLogMessages();
                ImGuiListClipper clipper;
                clipper.Begin(static_cast<int>(messages.size()));
                while (clipper.Step())
                    for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i)
                        ImGui::TextUnformatted(messages[i].c_str());
                if (atBottom) ImGui::SetScrollHereY(1.0f);
            }
            ImGui::EndChild();
        }
        ImGui::End();
    }

    if (showScene) {
        if (ImGui::Begin("Scene", &showScene,
                ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
            auto* lens = scene.MainCamera();
            if (!lens) gameView = false;
            ImGui::BeginDisabled(!lens);
            if (ImGui::Button(gameView ? "Game view" : "Editor view")) gameView = !gameView;
            ImGui::SetItemTooltip("Switch between editor and active game camera");
            ImGui::EndDisabled();
            ImGui::SameLine();
            const char* operations[] = {"Move (W)", "Rotate (E)", "Scale (R)"};
            ImGui::BeginDisabled(gameView || ImGuizmo::IsUsing());
            for (int i = 0; i < 3; ++i) {
                if (i) ImGui::SameLine();
                if (ImGui::RadioButton(operations[i], gizmoOperation == i)) gizmoOperation = i;
            }
            ImGui::SameLine();
            ImGui::BeginDisabled(gizmoOperation == 2);
            if (ImGui::RadioButton("Local", gizmoLocal || gizmoOperation == 2))
                gizmoLocal = true;
            ImGui::SameLine();
            if (ImGui::RadioButton("World", !gizmoLocal && gizmoOperation != 2))
                gizmoLocal = false;
            ImGui::EndDisabled();
            ImGui::EndDisabled();
            SnapOptions();
            if (transformRejected)
                ImGui::TextWrapped("This parent transform cannot represent the edit. Select "
                                   "the model's parent instead.");
            const ImVec2 size = ImGui::GetContentRegionAvail();
            if (size.x >= 1 && size.y >= 1
                && mainView.Resize(static_cast<int>(size.x), static_cast<int>(size.y))) {
                const ImVec2 imageStart = ImGui::GetCursorScreenPos();
                ImGui::Image(
                    static_cast<ImTextureID>(mainView.colorTexture), size, {0, 1}, {1, 0});
                auto* selection = scene.GetSelection();
                auto* selectedCamera = selection
                    ? selection->GetComponent<CameraComponent>() : nullptr;
                const bool showLens = !gameView && showPreview && selectedCamera
                    && size.x >= 360 && size.y >= 240;
                const ImVec2 corner(imageStart.x + size.x - 12, imageStart.y + size.y - 12);
                const float scale = std::min(0.34f, 340.f / size.x);
                const ImVec2 top(corner.x - size.x * scale, corner.y - size.y * scale);
                const bool overPreview = showLens && ImGui::IsMouseHoveringRect(top, corner);
                const bool hovered = ImGui::IsItemHovered() && !overPreview;

                const auto& io = ImGui::GetIO();
                const bool keyboard =
                    (hovered || ImGui::IsWindowFocused()) && !io.WantTextInput
                    && !ImGui::IsAnyItemActive()
                    && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId);
                const bool navigating = io.KeyAlt || ImGui::IsMouseDown(ImGuiMouseButton_Right);
                if (keyboard && !navigating && !ImGuizmo::IsUsing()) {
                    if (ImGui::IsKeyPressed(ImGuiKey_W, false)) gizmoOperation = 0;
                    if (ImGui::IsKeyPressed(ImGuiKey_E, false)) gizmoOperation = 1;
                    if (ImGui::IsKeyPressed(ImGuiKey_R, false)) gizmoOperation = 2;
                    if (ImGui::IsKeyPressed(ImGuiKey_Delete, false))
                        deleteRequest = scene.GetSelection();
                }

                // Bloqueamos los controles de la cámara mientras arrastramos el manipulador.
                const bool usingGizmo = ImGuizmo::IsUsing();
                if (!gameView)
                    camera.Update(
                        std::clamp(dt / 1000.0f, 0.0f, 0.1f),
                        scene.GetSelection(),
                        hovered && !usingGizmo,
                        keyboard && !usingGizmo);

                const float aspect = float(mainView.targetWidth) / mainView.targetHeight;
                const glm::mat4 projection =
                    gameView ? lens->Projection(aspect) : camera.Projection(aspect);
                const glm::mat4 view = gameView ? lens->View() : camera.GetViewMatrix();

                bool overGizmo = false;
                if (auto* selected = scene.GetSelection();
                    !gameView && selected && selected != &scene.Root()
                    && selected->GetComponent<TransformComponent>()) {
                    ImGuizmo::SetOrthographic(false);
                    ImGuizmo::SetDrawlist(ImGui::GetWindowDrawList());
                    ImGuizmo::SetRect(imageStart.x, imageStart.y, size.x, size.y);
                    ImGuizmo::Enable(
                        !navigating && (!overPreview || usingGizmo)
                        && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId));
                    glm::mat4 model = selected->GetGlobalMatrix();
                    const ImGuizmo::OPERATION operation =
                        gizmoOperation == 0   ? ImGuizmo::TRANSLATE
                        : gizmoOperation == 1 ? ImGuizmo::ROTATE
                                              : ImGuizmo::SCALE;

                    ImGuizmo::PushID(selected);
                    ImGui::GetWindowDrawList()->PushClipRect(
                        imageStart, ImVec2(imageStart.x + size.x, imageStart.y + size.y), true);

                    const glm::vec3 step(steps[gizmoOperation]);
                    if (ImGuizmo::Manipulate(
                            glm::value_ptr(view),
                            glm::value_ptr(projection),
                            operation,
                            (gizmoLocal || gizmoOperation == 2)
                                ? ImGuizmo::LOCAL
                                : ImGuizmo::WORLD,
                            glm::value_ptr(model), nullptr,
                            snap || io.KeyCtrl ? glm::value_ptr(step) : nullptr)) {
                        transformRejected = !selected->SetGlobalMatrix(model);
                    }
                    ImGui::GetWindowDrawList()->PopClipRect();
                    overGizmo = ImGuizmo::IsOver() || ImGuizmo::IsUsing();
                    ImGuizmo::PopID();
                }

                if (!gameView && hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)
                    && !navigating && !overGizmo && !usingGizmo) {
                    const float nx = 2.0f * (io.MousePos.x - imageStart.x) / size.x - 1.0f;
                    const float ny = 1.0f - 2.0f * (io.MousePos.y - imageStart.y) / size.y;

                    const auto inverse = glm::inverse(projection * view);
                    const glm::vec4 nearPoint = inverse * glm::vec4(nx, ny, -1, 1);
                    const glm::vec4 farPoint = inverse * glm::vec4(nx, ny, 1, 1);
                    const glm::vec3 origin = glm::vec3(nearPoint) / nearPoint.w;
                    const glm::vec3 end = glm::vec3(farPoint) / farPoint.w;
                    scene.Select(
                        scene.Raycast(origin, end - origin, glm::length(end - origin)));
                    revealSelection = true;
                    transformRejected = false;
                }

                glBindFramebuffer(GL_FRAMEBUFFER, mainView.framebuffer);
                glViewport(0, 0, mainView.targetWidth, mainView.targetHeight);
                scene.RenderScene(view, projection, aspect, gameView);
                if (showLens && scene.GetSelection() == selection
                    && preview.Resize(int(corner.x - top.x), int(corner.y - top.y))) {
                    CameraPreview(scene, *selectedCamera, aspect, top.x, top.y);
                }
                glBindFramebuffer(GL_FRAMEBUFFER, 0);
            }
        }
        ImGui::End();
    }

    if (showEnvironment) EnvironmentPanel(scene);
    if (showStatistics) Statistics(scene, dt);

    if (showConfiguration) {
        ImGui::SetNextWindowSize(ImVec2(470, 600), ImGuiCond_FirstUseEver);
        if (ImGui::Begin("Configuration", &showConfiguration)) Configuration(scene);
        ImGui::End();
    }

    if (showAbout) {
        ImGui::SetNextWindowSize(ImVec2(580, 520), ImGuiCond_FirstUseEver);
        if (ImGui::Begin("About", &showAbout)) About();
        ImGui::End();
    }

    DeleteDialog(scene);
    if (messageUntil > ImGui::GetTime()) {
        const auto* vp = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos({vp->WorkPos.x + vp->WorkSize.x * .5f, vp->WorkPos.y + 14},
            ImGuiCond_Always, {.5f, 0});
        if (ImGui::Begin("##status", nullptr,
                ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize
                    | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings
                    | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoFocusOnAppearing))
            ImGui::TextUnformatted(message.c_str());
        ImGui::End();
    }

    ImGui::Render();
    int w = 0, h = 0;
    SDL_GetWindowSizeInPixels(Engine::GetInstance().GetWindow().Handle(), &w, &h);
    glViewport(0, 0, w, h);
    glClearColor(0.08f, 0.09f, 0.10f, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    SDL_GL_SwapWindow(Engine::GetInstance().GetWindow().Handle());
}

bool Editor::CleanUp() {
    Engine::GetInstance().GetInput().SetEventHandler(nullptr);
    mainView.Release();
    preview.Release();
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    return true;
}

void Editor::DeleteDialog(Scene& scene) {
    if (deleteRequest) {
        if (deleteRequest != &scene.Root()) {
            if (deleteRequest->GetChildren().empty())
                scene.DeleteObject(deleteRequest);
            else {
                deleteTarget = deleteRequest;
                ImGui::OpenPopup("Delete object?");
            }
        }
        deleteRequest = nullptr;
    }

    if (ImGui::BeginPopupModal("Delete object?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        if (deleteTarget) {
            ImGui::Text("Delete '%s' and all its children?", deleteTarget->GetName().c_str());
            ImGui::TextUnformatted(
                "Only the scene instance is removed. Source files are kept.");
            if (ImGui::Button("Delete")) {
                scene.DeleteObject(deleteTarget);
                deleteTarget = nullptr;
                transformRejected = false;
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
                deleteTarget = nullptr;
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::EndPopup();
    }
}

void Editor::SnapOptions() {
    if (ImGui::GetContentRegionAvail().x > ImGui::GetFontSize() * 10) ImGui::SameLine();
    ImGui::BeginDisabled(gameView || ImGuizmo::IsUsing());
    ImGui::Checkbox("Snap", &snap);
    ImGui::SetItemTooltip("Hold Ctrl while dragging for temporary snapping");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 5);
    char label[32];
    const char* format = gizmoOperation == 1 ? "%g deg" : "%g";
    SDL_snprintf(label, sizeof(label), format, steps[gizmoOperation]);
    if (ImGui::BeginCombo("##step", label)) {
        constexpr float options[][4] = {{0.1f, 0.5f, 1, 5}, {5, 15, 45, 90},
            {0.1f, 0.5f, 1, 2}};
        for (float value : options[gizmoOperation]) {
            SDL_snprintf(label, sizeof(label), format, value);
            if (ImGui::Selectable(label, value == steps[gizmoOperation]))
                steps[gizmoOperation] = value;
        }
        ImGui::EndCombo();
    }
    ImGui::EndDisabled();
}

void Editor::ResetView(Scene& scene) {
    camera.SetYaw(56);
    camera.SetPitch(29);
    camera.Focus(&scene.Root(), true);
    camera.SetDistance(99);
    gameView = false;
}

void Editor::Notify(const std::string& text) {
    LOG("%s", text.c_str());
    message = text;
    messageUntil = ImGui::GetTime() + 3.5;
}

void Editor::Toolbar(Scene& scene) {
    if (ImGui::BeginMenu("Debug")) {
        ImGui::MenuItem("Sun shadows", nullptr, &scene.shadows);
        ImGui::MenuItem("Editor frustum culling", nullptr, &scene.culling);
        ImGui::MenuItem("Cull from game camera", nullptr, &scene.useGameFrustum);
        ImGui::Separator();
        ImGui::MenuItem("Game camera frustum", nullptr, &scene.showFrustum);
        if (ImGui::MenuItem("Frustum colors", nullptr, &scene.colorFrustum)
            && scene.colorFrustum)
            showStatistics = true;
        ImGui::MenuItem("Bounding boxes", nullptr, &scene.showBoxes);
        ImGui::MenuItem("Octree", nullptr, &scene.showTree);
        ImGui::MenuItem("Last pick ray", nullptr, &scene.showRay);
        ImGui::Separator();
        ImGui::Text("%zu / %zu visible", scene.drawn, scene.Tree().Count());
        ImGui::Text("%zu ray candidates", scene.candidates);
        if (ImGui::MenuItem("Reset editor view")) ResetView(scene);
        ImGui::EndMenu();
    }

    const auto state = scene.Mode();
    const bool edit = state == Scene::State::Edit;
    const auto width = ImGui::GetWindowWidth();
    ImGui::SetCursorPosX(std::max(ImGui::GetCursorPosX(), width * 0.5f - 115));
    ImGui::BeginDisabled(state == Scene::State::Play || (edit && !scene.MainCamera()));
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.055f, 0.40f, 0.36f, 1));
    if (ImGui::Button(edit ? ">  Play" : "Resume")) {
        if (edit) {
            previousCamera = camera;
            previousView = gameView;
            gameView = true;
        }
        scene.Play();
    }
    ImGui::PopStyleColor();
    ImGui::EndDisabled();
    ImGui::SameLine();

    ImGui::BeginDisabled(state != Scene::State::Play);
    if (ImGui::Button("Pause")) scene.Pause();
    ImGui::EndDisabled();
    ImGui::SameLine();

    ImGui::BeginDisabled(edit);
    if (ImGui::Button("Stop")) {
        if (scene.Stop()) {
            camera = previousCamera;
            gameView = previousView;
            revealSelection = true;
        } else
            Notify("Cannot restore the initial scene. Check Library.");
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::TextDisabled("%.2f s", scene.Time());
    if (width > 940) {
        ImGui::SetCursorPosX(width - 230);
        ImGui::TextDisabled("%zu / %zu meshes    %.0f FPS", scene.drawn, scene.Tree().Count(),
            ImGui::GetIO().Framerate);
    }
}
