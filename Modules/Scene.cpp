#include "Scene.h"
#include "Engine.h"
#include "Render.h"
#include "../Core/Components/TransformComponent.h"
#include "../Core/Components/MeshComponent.h"
#include "../Core/Components/TextureComponent.h"
#include "../Core/Components/CameraComponent.h"
#include "Log.h"

Scene::Scene() {
    name = "scene";
}

std::string Scene::AssetPath(const std::string& relative) {
    const std::filesystem::path base = std::filesystem::u8path(SDL_GetBasePath());
    for (const auto& directory :
        {base, (base / "..").lexically_normal(), std::filesystem::current_path()}) {
        const auto path = directory / std::filesystem::u8path(relative);
        if (std::filesystem::exists(path)) return path.u8string();
    }
    return (base / std::filesystem::u8path(relative)).u8string();
}

bool Scene::Awake() {
    resources =
        Resources(std::filesystem::u8path(AssetPath("config.xml")).parent_path() / "Library");
    return true;
}

bool Scene::Start() {
    root.SetName("Scene");
    pugi::xml_document catalog;
    if (!catalog.load_file((resources.Folder() / "catalog.xml").c_str())) return false;
    auto street = catalog.child("library").find_child_by_attribute(
        "path", "Street/StreetEnvironment.fbx");
    if (!street || !ImportModel(street.attribute("uid").value())) {
        LOG("Cannot load StreetEnvironment from Library");
        if (!onDrop) return false;
    }
    auto& camera = root.AddChild("Main Camera");
    camera.AddComponent<CameraComponent>()->primary = true;
    camera.SetGlobalMatrix(glm::inverse(
        glm::lookAt(glm::vec3(-7, 8, 24), glm::vec3(19, 3, -18), glm::vec3(0, 1, 0))));
    selectedObject = nullptr;
    sceneGrid.Init(50, 1.0f);
    return true;
}

bool Scene::Update(float dt) {
    if (state == State::Play) {
        elapsed += dt / 1000.f;
        environment.Advance(dt / 1000.f);
        root.Update(dt);
    }
    return true;
}

CameraComponent* Scene::MainCamera() {
    CameraComponent* active = nullptr;
    CameraComponent* first = nullptr;
    const auto visit = [&](auto& self, GameObject& obj) -> void {
        if (auto* c = obj.GetComponent<CameraComponent>()) {
            if (!first) first = c;
            if (c->primary) active = c;
        }
        for (const auto& child : obj.GetChildren())
            self(self, *child);
    };
    visit(visit, root);
    return active ? active : first;
}

void Scene::SetCamera(CameraComponent* camera) {
    const auto visit = [&](auto& self, GameObject& obj) -> void {
        if (auto* c = obj.GetComponent<CameraComponent>()) c->primary = c == camera;
        for (const auto& child : obj.GetChildren())
            self(self, *child);
    };
    visit(visit, root);
}

void Scene::DrawFrustumBoxes(const Frustum& frustum) {
    std::array<std::vector<glm::vec3>, 3> groups;
    for (const auto& entry : tree.Entries()) {
        const auto side = frustum.Classify(entry.box);
        ++stats.boxes[side];
        entry.box.Lines(groups[side]);
    }
    auto& renderer = Engine::GetInstance().GetRender();
    renderer.DrawLines(groups[Frustum::Inside], {0.25f, 1, 0.53f});
    renderer.DrawLines(groups[Frustum::Crossing], {1, 0.86f, 0.18f});
    renderer.DrawLines(groups[Frustum::Outside], {1, 0.26f, 0.25f});
}

void Scene::RenderScene(
    const glm::mat4& view, const glm::mat4& projection, float aspect, bool game,
    const CameraComponent* preview) {
    glClearColor(background.r, background.g, background.b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    auto& renderer = Engine::GetInstance().GetRender();
    const auto sun = environment.Sun();
    // En la miniatura reutilizamos el octree y las sombras de la vista principal.
    if (!preview) {
        tree.Sync(root);
        const auto lightView = glm::lookAt(110.f * sun, glm::vec3(0), glm::vec3(0, 1, 0));
        const auto light = glm::ortho(-75.f, 75.f, -75.f, 75.f, 1.f, 220.f) * lightView;
        stats = {};
        std::vector<GameObject*> casters;
        if (shadows && !wireframe && sun.y > .0001f && environment.intensity > 0)
            casters = tree.Visible(light, true);
        stats.shadowDraws = casters.size();
        renderer.Shadows(casters, light);
    }
    renderer.SetEnvironment(environment, view, projection);
    if (depthTest)
        glEnable(GL_DEPTH_TEST);
    else
        glDisable(GL_DEPTH_TEST);
    glPolygonMode(GL_FRONT_AND_BACK, wireframe ? GL_LINE : GL_FILL);
    renderer.BeginScene(view, projection);
    if (!game && showGrid) {
        renderer.SetObject(glm::mat4(1.0f), 0, true);
        sceneGrid.Draw();
    }

    const auto* camera = preview ? preview : MainCamera();
    const bool fromCamera = camera && (game || useGameFrustum);
    const auto clip =
        fromCamera ? camera->Projection(aspect) * camera->View() : projection * view;
    const auto visible = tree.Visible(clip, fromCamera ? camera->culling : culling);
    if (!preview) drawn = visible.size();
    for (auto* object : visible) {
        auto* component = object->GetComponent<MeshComponent>();
        if (!preview) stats.triangles += component->mesh->indices.size() / 3;
        component->Render();
    }

    if (!game) {
        std::vector<glm::vec3> lines;

        if (showBoxes && !(camera && colorFrustum)) {
            tree.Lines(lines, false);
            renderer.DrawLines(lines, {0.19f, 0.93f, 0.78f});
            lines.clear();
        }

        if (showTree) {
            tree.Lines(lines, true);
            renderer.DrawLines(lines, {0.44f, 0.58f, 1});
            lines.clear();
        }

        if (camera && (showFrustum || colorFrustum)) {
            Box{{-1, -1, -1}, {1, 1, 1}}.Lines(lines);
            const auto inverse = glm::inverse(camera->Projection(aspect) * camera->View());
            for (auto& p : lines) {
                const auto point = inverse * glm::vec4(p, 1);
                p = glm::vec3(point) / point.w;
            }
            renderer.DrawLines(lines, {1, 0.46f, 0.74f});
            lines.clear();
        }

        glDisable(GL_DEPTH_TEST);
        if (camera && colorFrustum)
            DrawFrustumBoxes(Frustum(camera->Projection(aspect) * camera->View()));
        if (showRay) renderer.DrawLines(lastRay, {1, 0.18f, 0.24f});

        Box bounds;
        if (selectedObject && selectedObject != &root
            && selectedObject->GetWorldBounds(bounds.low, bounds.high)) {
            bounds.Lines(lines);
            renderer.DrawLines(lines, {1, 0.68f, 0.12f});
        }
        if (depthTest) glEnable(GL_DEPTH_TEST);
    }
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    glBindTexture(GL_TEXTURE_2D, 0);
    glUseProgram(0);
}

bool Scene::CleanUp() {
    onDrop = {};
    selectedObject = nullptr;
    root.ClearChildren();
    root.RemoveComponent<MeshComponent>();
    root.RemoveComponent<TextureComponent>();
    sceneGrid.CleanUp();
    return true;
}

bool Scene::ApplyTexture(const std::string& id) {
    if (!selectedObject) return false;
    auto texture = resources.GetTexture(id);
    if (!texture) return false;
    bool applied = false;
    const auto visit = [&](auto& self, GameObject& object) -> void {
        if (object.GetComponent<MeshComponent>() || object.GetComponent<TextureComponent>()) {
            auto* material = object.AddComponent<TextureComponent>();
            material->texture = texture;
            material->tint = glm::vec3(1);
            material->paving = false;
            material->SetChecker(false);
            applied = true;
        }
        for (const auto& child : object.GetChildren())
            self(self, *child);
    };
    visit(visit, *selectedObject);
    if (!applied) selectedObject->AddComponent<TextureComponent>()->texture = texture;
    return true;
}

void Scene::CreatePrimitive(Primitive type) {
    const char* labels[] = {"Cube", "Sphere", "Pyramid", "Cylinder"};
    const char* label = labels[static_cast<int>(type)];
    auto& object = root.AddChild(label);
    object.AddComponent<TextureComponent>();
    object.AddComponent<MeshComponent>()->mesh = resources.GetMesh(label);
    Select(&object);
}

bool Scene::DeleteObject(GameObject* object) {
    if (!object || object == &root || !object->GetParent()) return false;
    for (auto* selected = selectedObject; selected; selected = selected->GetParent()) {
        if (selected == object) {
            selectedObject = nullptr;
            break;
        }
    }
    LOG("Deleted scene object: %s", object->GetName().c_str());
    return object->GetParent()->RemoveChild(*object);
}

GameObject* Scene::Raycast(
    const glm::vec3& origin, const glm::vec3& direction, float maxDistance) {
    if (maxDistance <= 0 || glm::length(direction) < 1e-8f) return nullptr;
    const glm::vec3 ray = glm::normalize(direction);
    GameObject* nearest = nullptr;
    float closest = maxDistance;
    tree.Sync(root);
    const auto objects = tree.Candidates(origin, ray, maxDistance);
    candidates = objects.size();
    for (auto* object : objects) {
        const auto model = object->GetGlobalMatrix();
        const auto& mesh = *object->GetComponent<MeshComponent>()->mesh;
        for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
            const glm::vec3 a(model * glm::vec4(mesh.vertices[mesh.indices[i]].Position, 1));
            const glm::vec3 b(
                model * glm::vec4(mesh.vertices[mesh.indices[i + 1]].Position, 1));
            const glm::vec3 c(
                model * glm::vec4(mesh.vertices[mesh.indices[i + 2]].Position, 1));
            const glm::vec3 edge1 = b - a, edge2 = c - a;
            const glm::vec3 p = glm::cross(ray, edge2);
            const float determinant = glm::dot(edge1, p);
            if (std::abs(determinant) < 1e-8f) continue;
            const glm::vec3 offset = origin - a;
            const float u = glm::dot(offset, p) / determinant;
            if (u < 0 || u > 1) continue;
            const glm::vec3 q = glm::cross(offset, edge1);
            const float v = glm::dot(ray, q) / determinant;
            if (v < 0 || u + v > 1) continue;
            const float distance = glm::dot(edge2, q) / determinant;
            if (distance >= 0 && distance < closest) {
                closest = distance;
                nearest = object;
            }
        }
    }
    lastRay = {origin, origin + closest * ray};
    return nearest;
}
