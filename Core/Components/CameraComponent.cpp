#include "CameraComponent.h"
#include "../GameObject.h"
#include <glm/gtc/matrix_transform.hpp>

glm::mat4 CameraComponent::View() const {
    const auto m = owner->GetGlobalMatrix();
    const glm::vec3 eye(m[3]), forward(-m[2]), up(m[1]);
    if (glm::length(glm::cross(forward, up)) < 1e-8f) return glm::mat4(1);
    return glm::lookAt(eye, eye + forward, up);
}

glm::mat4 CameraComponent::Projection(float aspect) const {
    return glm::perspective(glm::radians(fov), aspect, nearPlane, farPlane);
}
