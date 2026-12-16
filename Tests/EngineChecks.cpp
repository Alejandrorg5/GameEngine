#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shlobj.h>
#include "../Core/Components/MeshComponent.h"
#include "../Core/Components/TextureComponent.h"
#include "../Core/Components/TransformComponent.h"
#include "../Modules/Engine.h"
#include "../Core/Components/CameraComponent.h"
#include "../Editor/Importer.h"
#include "../Modules/Input.h"
#include "../Modules/Scene.h"
#include "../Modules/Window.h"
#include <array>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <filesystem>
#include <iostream>
#include <stdexcept>

namespace fs = std::filesystem;

static void Check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

// Simulamos el arrastre de un archivo con una ruta Unicode desde Windows hasta SDL.
static void Drop(const fs::path& file) {
    const std::wstring path = fs::absolute(file).wstring();
    const size_t bytes = (path.size() + 2) * sizeof(wchar_t);
    auto handle = GlobalAlloc(GHND, sizeof(DROPFILES) + bytes);
    Check(handle != nullptr, "allocate native drop");
    auto* drop = static_cast<DROPFILES*>(GlobalLock(handle));
    drop->pFiles = sizeof(DROPFILES);
    drop->fWide = TRUE;
    std::memcpy(drop + 1, path.c_str(), path.size() * sizeof(wchar_t));
    GlobalUnlock(handle);
    auto& engine = Engine::GetInstance();
    const auto props = SDL_GetWindowProperties(engine.GetWindow().Handle());
    auto hwnd = static_cast<HWND>(
        SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
    Check(hwnd != nullptr, "native window handle");
    SendMessageW(hwnd, WM_DROPFILES, reinterpret_cast<WPARAM>(handle), 0);
    engine.GetInput().PreUpdate();
}

static void CheckMaterials(GameObject& node, int& meshCount) {
    if (auto* mesh = node.GetComponent<MeshComponent>(); mesh && mesh->mesh) {
        ++meshCount;
        auto* texture = node.GetComponent<TextureComponent>();
        Check(texture && texture->Id() && texture->Width() > 0,
            "diffuse texture on imported mesh");
    }
    for (const auto& child : node.GetChildren())
        CheckMaterials(*child, meshCount);
}

static void CheckScene(Scene& scene, const fs::path& fixtures) {
    const auto source = fs::u8path(Scene::AssetPath("Assets/Models"));
    fs::create_directories(fixtures);
    const auto model = fixtures / L"Casa - v1.2.FBX";
    const auto texture = fixtures / L"pared - versi\u00f3n.2.PNG";
    // Mantenemos el mismo número de bytes para conservar las posiciones dentro del FBX.
    // De la ruta original solo conservamos la última carpeta para probar la búsqueda local.
    constexpr char oldRef[] = "Baker_house.png", movedRef[] = "x/y/z/house.png";
    static_assert(sizeof(oldRef) == sizeof(movedRef));
    std::ifstream input(source / "BakerHouse.fbx", std::ios::binary);
    std::string bytes{std::istreambuf_iterator<char>(input), {}};
    auto offset = bytes.find(oldRef);
    Check(offset != std::string::npos, "Baker House diffuse reference");
    while (offset != std::string::npos) {
        bytes.replace(offset, sizeof(oldRef) - 1, movedRef);
        offset = bytes.find(oldRef, offset + sizeof(movedRef) - 1);
    }
    std::ofstream(model, std::ios::binary).write(bytes.data(), bytes.size());
    fs::create_directories(fixtures / "z");
    fs::copy_file(
        source / "Baker_house.png", fixtures / "z/house.png", fs::copy_options::skip_existing);
    fs::copy_file(source / "Baker_house.png", texture, fs::copy_options::skip_existing);

    const auto before = scene.Root().GetChildren().size();
    Drop(model);
    auto* imported = scene.GetSelection();
    Check(scene.Root().GetChildren().size() == before + 1
              && imported->GetName() == model.stem().u8string(),
        "FBX dropped from a complex path");
    Check(
        !imported->GetComponent<MeshComponent>() && !imported->GetComponent<TextureComponent>(),
        "group components");
    int meshes = 0;
    CheckMaterials(*imported, meshes);
    Check(meshes > 0, "FBX contains textured meshes");
    Check(scene.DeleteObject(imported) && scene.GetSelection() == nullptr,
        "delete selected subtree");

    scene.CreatePrimitive(Scene::Primitive::Cube);
    auto& cube = *scene.GetSelection();
    const auto& mesh = *cube.GetComponent<MeshComponent>()->mesh;
    Check(mesh.indices.size() == 36, "cube triangle count");
    for (size_t face = 0; face < 36; face += 6) {
        const auto uv = [&](size_t i) {
            return mesh.vertices[mesh.indices[face + i]].TexCoords;
        };
        Check(uv(0) == uv(3) && uv(2) == uv(4), "shared cube diagonal has consistent UVs");
        Check(uv(0) != uv(1) && uv(0) != uv(2) && uv(0) != uv(5) && uv(1) != uv(2)
                  && uv(1) != uv(5) && uv(2) != uv(5),
            "four distinct UV corners");
    }
    cube.GetComponent<TransformComponent>()->position.x = 500;
    Check(scene.Raycast({500, 1, -5}, {0, 0, 1}, 10) == &cube, "exact picking");
    Check(scene.candidates == 1, "octree rejects distant objects");
    Check(scene.Raycast({502, 1, -5}, {0, 0, 1}, 10) == nullptr, "picking misses empty space");
    Check(cube.RemoveComponent<TextureComponent>(), "remove texture");
    Drop(texture);
    auto* material = cube.GetComponent<TextureComponent>();
    Check(material && material->Id() && material->Width() > 1, "drop adds a texture to a mesh");
    const auto dds = fixtures / "one pixel - v1.0.DDS";
    // Creamos un DDS de un píxel opaco con una cabecera de 124 bytes y máscaras BGRA.
    const std::array<std::uint32_t, 33> pixel = {0x20534444, 124, 0x100f, 1, 1, 4, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 32, 0x41, 0, 32, 0x00ff0000, 0x0000ff00, 0x000000ff,
        0xff000000, 0x1000, 0, 0, 0, 0, 0xff336699};
    std::ofstream(dds, std::ios::binary)
        .write(reinterpret_cast<const char*>(pixel.data()), sizeof(pixel));
    Drop(dds);
    Check(material->Width() == 1 && material->Height() == 1, "DDS drop");
    const auto previous = material->Id();
    Drop(fixtures / L"missing.png");
    Check(material->Id() == previous, "failed texture import preserves original");
    Check(cube.AddComponent<TextureComponent>() == material, "one component per type");
}

static void CheckEditor(Scene& scene, Importer& importer, const fs::path& directory) {
    auto& root = scene.Root();
    Check(root.GetChildren().front()->GetName() == "StreetEnvironment", "startup model");
    auto* camera = scene.MainCamera();
    Check(camera != nullptr, "startup camera");
    scene.RenderScene(camera->View(), camera->Projection(1.6f), 1.6f, true);
    Check(scene.Tree().Count() == 30 && scene.Tree().Cells() > 1, "street spatial partition");
    Check(scene.drawn > 0 && scene.drawn < scene.Tree().Count(), "frustum culling");
    const auto visible = scene.drawn;
    const auto triangles = scene.Stats().triangles;
    scene.colorFrustum = true;
    scene.RenderScene(camera->View(), camera->Projection(1.6f), 1.6f);
    const auto& boxes = scene.Stats().boxes;
    Check(boxes[0] + boxes[1] == visible && boxes[2] == 30 - visible, "frustum colors");
    const Frustum clip(glm::mat4(1));
    Check(clip.Classify({{-1, -1, -1}, {1, 1, 1}}) == Frustum::Inside, "box inside");
    Check(clip.Classify({{0, 0, 0}, {2, 1, 1}}) == Frustum::Crossing, "box crossing");
    Check(clip.Classify({{2, 0, 0}, {3, 1, 1}}) == Frustum::Outside, "box outside");
    scene.colorFrustum = false;
    scene.environment.fog = true;
    for (float hour : {0.f, 6.f, 12.f, 18.f}) {
        scene.environment.hour = hour;
        scene.RenderScene(camera->View(), camera->Projection(1.6f), 1.6f);
        Check((scene.Stats().shadowDraws > 0) == (hour == 12), "daytime shadows");
        const auto count = scene.drawn;
        camera->culling = false;
        scene.RenderScene(camera->View(), camera->Projection(1.6f), 1.6f, true, camera);
        Check(scene.drawn == count && glGetError() == GL_NO_ERROR, "camera preview");
        camera->culling = true;
    }
    scene.environment = {};
    camera->culling = false;
    scene.RenderScene(camera->View(), camera->Projection(1.6f), 1.6f, true);
    Check(scene.drawn == 30 && triangles && scene.Stats().triangles > triangles,
        "culling disabled");
    camera->culling = true;
    Check(glGetError() == GL_NO_ERROR, "render street");

    auto& parent = root.AddChild("Parent");
    parent.GetComponent<TransformComponent>()->position.x = 35;
    auto& child = root.AddChild("Child");
    Check(child.Reparent(parent) && child.GetGlobalMatrix()[3].x == 0, "keep world transform");
    Check(!parent.Reparent(child) && !parent.Reparent(parent) && !root.Reparent(child),
        "reject cycles");
    child.AddComponent<CameraComponent>()->fov = 77;
    scene.Select(&child);
    scene.environment.hour = 23.875f;
    scene.environment.speed = 1;
    scene.environment.fog = true;
    scene.environment.density = 0.02f;
    const auto saved = directory / "test.scene";
    Check(scene.Save(saved) && scene.Save(saved), "save and overwrite");
    scene.Play();
    scene.Update(250);
    Check(scene.environment.hour == 0.125f, "midnight rollover");
    scene.Pause();
    scene.Update(400);
    Check(scene.environment.hour == 0.125f, "pause freezes sky");
    Check(scene.Time() == 0.25f && !scene.Save(saved), "pause freezes simulation");
    scene.Play();
    scene.Update(250);
    Check(scene.Time() == 0.5f && scene.DeleteObject(&parent), "resume and modify");
    Check(scene.Stop() && scene.Time() == 0, "stop");
    Check(scene.environment.hour == 23.875f, "stop restores time");
    Check(scene.GetSelection() && scene.GetSelection()->GetParent()->GetName() == "Parent",
        "restore selection");
    Check(scene.GetSelection()->GetComponent<CameraComponent>()->fov == 77, "restore camera");
    root.ClearChildren();
    scene.Select(nullptr);
    scene.environment = {};
    Check(scene.Load(saved) && scene.MainCamera(), "reload from disk");
    Check(scene.environment.hour == 23.875f && scene.environment.fog
              && scene.environment.density == 0.02f, "restore environment");
    pugi::xml_document old;
    Check(old.load_file(saved.c_str()), "read saved scene");
    old.child("scene").child("environment").attribute("hour") = 99;
    Check(old.save_file(saved.c_str()) && !scene.Load(saved)
              && scene.environment.hour == 23.875f, "reject invalid time");
    old.child("scene").remove_child("environment");
    Check(old.save_file(saved.c_str()) && scene.Load(saved) && !scene.environment.sky
              && !scene.environment.cycle, "old scene with plain background");
    std::ofstream(saved) << "<scene version='2'><object name='bad' mesh='missing'/></scene>";
    auto* selected = scene.GetSelection();
    Check(!scene.Load(saved) && scene.GetSelection() == selected,
        "invalid scene is transactional");

    const auto* street = scene.Root().GetChildren().front().get();
    const auto& children = street->GetChildren().front()->GetChildren();
    auto* firstBlock = children.front()->GetComponent<MeshComponent>();
    Check(firstBlock && firstBlock->mesh, "mesh directly editable on building");
    auto* textureA = children.front()->GetComponent<TextureComponent>();
    Check(textureA && textureA->texture && textureA->texture.use_count() > 1,
        "shared facade texture");

    scene.Select(children.front().get());
    auto& nested = scene.GetSelection()->AddChild("Lens");
    nested.AddComponent<CameraComponent>()->fov = 72;
    const auto usage = scene.Library().Memory();
    const auto refs = textureA->texture.use_count();
    Check(scene.DuplicateSelection(), "duplicate building");
    auto* copy = scene.GetSelection();
    Check(copy != children.front().get() && copy->GetParent() == children.front()->GetParent(),
        "copy has same parent");
    Check(copy->GetChildren().back()->GetComponent<CameraComponent>()->fov == 72,
        "duplicate nested components");
    Check(copy->GetComponent<MeshComponent>()->mesh == firstBlock->mesh
              && textureA->texture.use_count() == refs + 1
              && usage.bytes > 0 && scene.Library().Memory().bytes == usage.bytes,
        "duplicate shares GPU resources");
    Check(scene.DeleteObject(copy) && textureA->texture.use_count() == refs,
        "deleting copy releases references");
    scene.Select(&root);
    Check(!scene.DuplicateSelection(), "never duplicate root");

    scene.CreatePrimitive(Scene::Primitive::Cube);
    auto* first = scene.GetSelection();
    scene.CreatePrimitive(Scene::Primitive::Cube);
    Check(scene.Library().References("Cube") == 2, "shared mesh");
    Check(
        scene.DeleteObject(first) && scene.DeleteObject(scene.GetSelection()), "delete meshes");
    Check(scene.Library().References("Cube") == 0, "release unused mesh");
    const auto file = fs::u8path(Scene::AssetPath("Assets/Models/colormap.png"));
    auto id = importer.Import(file);
    Check(!id.empty(), "import texture");
    auto options = importer.Find(id)->settings;
    options.flipX = options.flipY = true;
    options.repeat = options.linear = false;
    Check(importer.Apply(id, options), "apply import settings");
    const auto output = scene.Library().Folder() / (id + ".tex");
    fs::remove(output);
    Check(importer.Scan() && fs::exists(output) && importer.Find(id)->settings.flipY,
        "regenerate from meta");
    auto texture = scene.Library().GetTexture(id);
    Check(texture && texture == scene.Library().GetTexture(id), "reuse uploaded texture");
    glBindTexture(GL_TEXTURE_2D, texture->handle);
    GLint wrap = 0, filter = 0;
    glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, &wrap);
    glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, &filter);
    Check(wrap == GL_CLAMP_TO_EDGE && filter == GL_NEAREST, "texture settings on GPU");
    texture.reset();
    Check(importer.Delete(id) && !fs::exists(output) && fs::exists(file),
        "delete managed copy only");

    const auto house =
        importer.Import(fs::u8path(Scene::AssetPath("Assets/Models/BakerHouse.fbx")));
    Check(!house.empty(), "model import");
    ImportSettings settings;
    settings.scale = 0.02f;
    settings.axis = 2;
    settings.ignoreCameras = settings.ignoreLights = false;
    Check(importer.Apply(house, settings) && importer.Scan(true), "model rebuild");
    Check(scene.ImportModel(house), "instantiate from Library");
    auto* transform = scene.GetSelection()->GetComponent<TransformComponent>();
    Check(transform->scale.x == settings.scale && transform->rotation.x == 90,
        "scale and axis conversion");
    Check(scene.DeleteObject(scene.GetSelection()), "release model");
    const auto meshId = importer.Find(house)->meshes.front().id;
    Check(importer.Delete(house) && !fs::exists(scene.Library().Folder() / (house + ".model"))
              && !fs::exists(scene.Library().Folder() / (meshId + ".mesh")),
        "delete model and subresources");
}

int main(int argc, char** argv) try {
    if (argc != 2) return 1;
    auto& engine = Engine::GetInstance();
    if (!engine.Awake()) return 1;
    auto& scene = engine.GetScene();
    const auto project =
        fs::u8path(argv[1]) / ("Sandbox-" + std::to_string(GetCurrentProcessId()));
    fs::create_directories(project / "Assets");
    fs::create_directories(project / "Assets/Street");
    for (const auto& file :
        fs::directory_iterator(fs::u8path(Scene::AssetPath("Assets/Street"))))
        fs::copy_file(file, project / "Assets/Street" / file.path().filename(),
            fs::copy_options::skip_existing);
    Importer importer(project);
    if (!importer.Scan()) {
        std::cerr << importer.error;
        return 1;
    }
    scene.Library() = Resources(project / "Library");
    scene.onDrop = [&](const char* path) { importer.Drop(scene, fs::u8path(path)); };
    if (!engine.Start()) return 1;
    int result = 0;
    try {
        CheckEditor(scene, importer, project);
        CheckScene(engine.GetScene(), project / L"Gr\u00e1ficos - v1.2");
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        result = 1;
    }
    engine.CleanUp();
    return result;
} catch (const std::exception& e) {

    std::cerr << e.what() << '\n';
    return 1;
}
