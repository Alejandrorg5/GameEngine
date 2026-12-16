#define GLM_ENABLE_EXPERIMENTAL
#include "GameObject.h"
#include "Components/TransformComponent.h"
#include "Components/MeshComponent.h"
#include <stdexcept>
#include <glm/gtx/matrix_decompose.hpp>
#include <cmath>

glm::mat4 GameObject::GetGlobalMatrix() {
    const auto* transform = GetComponent<TransformComponent>();
    const glm::mat4 local = transform ? transform->GetModelMatrix() : glm::mat4(1.0f);
    return parent ? parent->GetGlobalMatrix() * local : local;
}

GameObject::GameObject(std::string value) : name(std::move(value)) {
    AddComponent<TransformComponent>();
}

GameObject& GameObject::AddChild(std::string value) {
    return AdoptChild(std::make_unique<GameObject>(std::move(value)));
}

GameObject& GameObject::AdoptChild(std::unique_ptr<GameObject> child) {
    if (!child) throw std::invalid_argument("Cannot adopt an empty child");
    child->parent = this;
    children.push_back(std::move(child));
    return *children.back();
}

bool GameObject::RemoveChild(GameObject& child) {
    const auto found = std::find_if(children.begin(), children.end(),
        [&](const auto& item) { return item.get() == &child; });
    if (found == children.end()) return false;
    children.erase(found);
    return true;
}

void GameObject::Update(float deltaTime) {

    for (const auto& comp : components) {
        comp->Update(deltaTime);
    }

    for (const auto& child : children) {
        child->Update(deltaTime);
    }
}

bool GameObject::GetWorldBounds(glm::vec3& low, glm::vec3& high) {
    bool found = false;
    const auto include = [&](const glm::vec3& a, const glm::vec3& b) {
        if (!found) {
            low = a;
            high = b;
            found = true;
        } else {
            low = glm::min(low, a);
            high = glm::max(high, b);
        }
    };
    if (auto* mesh = GetComponent<MeshComponent>()) {
        glm::vec3 a, b;
        if (mesh->Bounds(a, b)) include(a, b);
    }
    for (const auto& child : children) {
        glm::vec3 a, b;
        if (child->GetWorldBounds(a, b)) include(a, b);
    }
    return found;
}

bool GameObject::SetGlobalMatrix(const glm::mat4& matrix) {
    auto* transform = GetComponent<TransformComponent>();
    if (!transform) return false;
    glm::mat4 local = matrix;
    if (parent) {
        const auto parentMatrix = parent->GetGlobalMatrix();
        if (std::abs(glm::determinant(parentMatrix)) < 1e-12f) return false;
        local = glm::inverse(parentMatrix) * matrix;
    }
    glm::vec3 position, scale, skew;
    glm::quat rotation;
    glm::vec4 perspective;
    if (!glm::decompose(local, scale, rotation, position, skew, perspective)) return false;
    const glm::vec3 angles = glm::degrees(glm::eulerAngles(glm::normalize(rotation)));
    TransformComponent candidate;
    candidate.position = position;
    candidate.rotation = angles;
    candidate.scale = scale;
    const auto recomposed = candidate.GetModelMatrix();
    float magnitude = 1.0f, error = 0.0f;
    for (int column = 0; column < 4; ++column)
        for (int row = 0; row < 4; ++row) {
            if (!std::isfinite(recomposed[column][row]) || !std::isfinite(local[column][row]))
                return false;
            magnitude = std::max(magnitude, std::abs(local[column][row]));
            error = std::max(error, std::abs(local[column][row] - recomposed[column][row]));
        }
    // Rechazamos la cizalla porque no podemos representarla con posición, rotación y escala.
    if (error > 1e-4f * magnitude) return false;
    transform->position = position;
    transform->rotation = angles;
    transform->scale = scale;
    return true;
}

bool GameObject::Reparent(GameObject& newParent) {
    if (!parent || parent == &newParent) return false;
    for (auto* p = &newParent; p; p = p->parent)
        if (p == this) return false;

    const auto world = GetGlobalMatrix();
    auto* previous = parent;
    parent = &newParent;
    if (!SetGlobalMatrix(world)) {
        parent = previous;
        return false;
    }
    auto& siblings = previous->children;
    const auto it = std::find_if(
        siblings.begin(), siblings.end(), [&](const auto& p) { return p.get() == this; });
    newParent.children.push_back(std::move(*it));
    siblings.erase(it);
    return true;
}

void GameObject::Replace(GameObject& other) {
    name = std::move(other.name);
    components = std::move(other.components);
    children = std::move(other.children);
    for (auto& component : components)
        component->owner = this;
    for (auto& child : children)
        child->parent = this;
}
