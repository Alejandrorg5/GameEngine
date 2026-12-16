#include "Scene.h"
#include "../Core/Asset.h"
#include "../Core/Components/CameraComponent.h"
#include "../Core/Components/MeshComponent.h"
#include "../Core/Components/TextureComponent.h"
#include "../Core/Components/TransformComponent.h"

namespace {
void WriteObject(pugi::xml_node parent, GameObject& object, GameObject* selected) {
    auto node = parent.append_child("object");
    node.append_attribute("name") = object.GetName().c_str();
    if (&object == selected) node.append_attribute("selected") = true;
    if (const auto* t = object.GetComponent<TransformComponent>()) {
        WriteVector(node, "position", t->position);
        WriteVector(node, "rotation", t->rotation);
        WriteVector(node, "scale", t->scale);
    } else
        node.append_attribute("transform") = false;
    if (const auto* m = object.GetComponent<MeshComponent>()) {
        node.append_attribute("mesh") = m->mesh ? m->mesh->id.c_str() : "";
        node.append_attribute("vertices") = m->showVertexNormals;
        node.append_attribute("faces") = m->showFaceNormals;
        node.append_attribute("length") = m->normalLength;
    }
    if (const auto* t = object.GetComponent<TextureComponent>()) {
        node.append_attribute("texture") = t->texture ? t->texture->id.c_str() : "";
        WriteVector(node, "tint", t->tint);
        node.append_attribute("paving") = t->paving;
        node.append_attribute("checker") = t->ShowsChecker();
    }
    if (const auto* c = object.GetComponent<CameraComponent>()) {
        auto lens = node.append_child("camera");
        lens.append_attribute("fov") = c->fov;
        lens.append_attribute("near") = c->nearPlane;
        lens.append_attribute("far") = c->farPlane;
        lens.append_attribute("primary") = c->primary;
        lens.append_attribute("culling") = c->culling;
    }
    for (const auto& child : object.GetChildren())
        WriteObject(node, *child, selected);
}

bool Finite(glm::vec3 v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}
}

std::unique_ptr<GameObject> Scene::ReadObject(
    pugi::xml_node node, GameObject*& selection, int depth) {
    if (!node.attribute("name") || depth > 256) return {};
    auto object = std::make_unique<GameObject>(node.attribute("name").value());
    if (node.attribute("selected").as_bool()) selection = object.get();
    if (node.attribute("transform").as_bool(true)) {
        auto* t = object->GetComponent<TransformComponent>();
        t->position = ReadVector(node, "position");
        t->rotation = ReadVector(node, "rotation");
        t->scale = ReadVector(node, "scale", glm::vec3(1));
        if (!Finite(t->position) || !Finite(t->rotation) || !Finite(t->scale)) return {};
    } else
        object->RemoveComponent<TransformComponent>();
    if (auto attr = node.attribute("mesh")) {
        auto* m = object->AddComponent<MeshComponent>();
        if (*attr.value()) {
            m->mesh = resources.GetMesh(attr.value());
            if (!m->mesh) return {};
        }
        m->showVertexNormals = node.attribute("vertices").as_bool();
        m->showFaceNormals = node.attribute("faces").as_bool();
        m->normalLength = node.attribute("length").as_float(0.25f);
    }
    if (auto attr = node.attribute("texture")) {
        auto* t = object->AddComponent<TextureComponent>();
        if (*attr.value()) {
            t->texture = resources.GetTexture(attr.value());
            if (!t->texture) return {};
        }
        t->tint = ReadVector(node, "tint", glm::vec3(1));
        t->paving = node.attribute("paving").as_bool();
        t->SetChecker(node.attribute("checker").as_bool());
    }
    if (auto lens = node.child("camera")) {
        auto* c = object->AddComponent<CameraComponent>();
        c->primary = lens.attribute("primary").as_bool();
        c->culling = lens.attribute("culling").as_bool(true);
        c->fov = std::clamp(lens.attribute("fov").as_float(50), 5.f, 160.f);
        c->nearPlane = std::max(0.001f, lens.attribute("near").as_float(0.1f));
        c->farPlane = std::max(c->nearPlane + 0.01f, lens.attribute("far").as_float(500));
        if (!Finite({c->fov, c->nearPlane, c->farPlane})) return {};
    }
    for (auto child : node.children("object")) {
        auto item = ReadObject(child, selection, depth + 1);
        if (!item) return {};
        object->AdoptChild(std::move(item));
    }
    return object;
}

bool Scene::ImportModel(const std::string& id) {
    if (id.empty() || id.find_first_not_of("0123456789") != std::string::npos) return false;
    pugi::xml_document doc;
    if (!doc.load_file((resources.Folder() / (id + ".model")).c_str())) return false;
    GameObject* ignored = nullptr;
    auto model = ReadObject(doc.child("object"), ignored);
    if (!model) return false;
    selectedObject = &root.AdoptChild(std::move(model));
    return true;
}

bool Scene::DuplicateSelection() {
    if (!selectedObject || !selectedObject->GetParent()) return false;
    auto& parent = *selectedObject->GetParent();
    pugi::xml_document doc;
    WriteObject(doc, *selectedObject, nullptr);

    // Conservamos la cámara activa aunque copiemos una rama con varias cámaras.
    for (auto item : doc.select_nodes("//camera"))
        item.node().attribute("primary") = false;

    GameObject* ignored = nullptr;
    auto copy = ReadObject(doc.child("object"), ignored);
    if (!copy) return false;
    copy->SetName(selectedObject->GetName() + " (copy)");
    selectedObject = &parent.AdoptChild(std::move(copy));
    return true;
}

void Scene::Serialize(pugi::xml_document& doc) {
    doc.reset();
    auto scene = doc.append_child("scene");
    scene.append_attribute("version") = 2;
    environment.Save(scene);
    WriteVector(scene, "background", background);
    scene.append_attribute("shadows") = shadows;
    scene.append_attribute("grid") = showGrid;
    scene.append_attribute("wireframe") = wireframe;
    scene.append_attribute("depth") = depthTest;
    scene.append_attribute("culling") = culling;
    WriteObject(scene, root, selectedObject);
}

bool Scene::Restore(const pugi::xml_document& doc) {
    auto scene = doc.child("scene");
    if (scene.attribute("version").as_int() != 2) return false;
    GameObject* selection = nullptr;
    auto next = ReadObject(scene.child("object"), selection);
    const auto color = ReadVector(scene, "background", background);
    Environment settings;
    if (!next || !Finite(color) || !settings.Load(scene)) return false;
    // Sustituimos la escena solo al tener listos todos los recursos.
    root.Replace(*next);
    selectedObject = selection == next.get() ? &root : selection;
    environment = settings;
    background = color;
    shadows = scene.attribute("shadows").as_bool(true);
    showGrid = scene.attribute("grid").as_bool();
    wireframe = scene.attribute("wireframe").as_bool();
    depthTest = scene.attribute("depth").as_bool(true);
    culling = scene.attribute("culling").as_bool(true);
    lastRay.clear();
    candidates = 0;
    return true;
}

bool Scene::Save(const std::filesystem::path& file) {
    if (state != State::Edit) return false;
    pugi::xml_document doc;
    Serialize(doc);
    auto tmp = file;
    tmp += ".tmp";
    if (!doc.save_file(tmp.c_str())) return false;
    std::error_code error;
    std::filesystem::rename(tmp, file, error);
    return !error;
}

bool Scene::Load(const std::filesystem::path& file) {
    pugi::xml_document doc;
    return state == State::Edit && doc.load_file(file.c_str()) && Restore(doc);
}

void Scene::Play() {
    if (state == State::Edit) Serialize(snapshot);
    state = State::Play;
}

void Scene::Pause() {
    if (state == State::Play) state = State::Pause;
}

bool Scene::Stop() {
    if (state == State::Edit || !Restore(snapshot)) return false;
    state = State::Edit;
    elapsed = 0;
    snapshot.reset();
    return true;
}
