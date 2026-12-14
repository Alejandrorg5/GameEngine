#pragma once
#include "Component.h"
#include <glm/glm.hpp>

class CameraComponent final : public Component {
public:
    float fov = 50, nearPlane = 0.1f, farPlane = 500;
    bool culling = true, primary = false;
    glm::mat4 View() const;
    glm::mat4 Projection(float aspect) const;
};
