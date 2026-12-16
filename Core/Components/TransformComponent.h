#pragma once

#include "Component.h"
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

class TransformComponent : public Component {

public:
    glm::vec3 position = glm::vec3(0.0f, 0.0f, 0.0f);
    glm::vec3 rotation = glm::vec3(0.0f, 0.0f, 0.0f);
    glm::vec3 scale = glm::vec3(1.0f, 1.0f, 1.0f);

    glm::mat4 GetModelMatrix() const {
        glm::mat4 transform(1.0f);

        // Componemos la matriz local con la traslación, la rotación y la escala.
        transform = glm::translate(transform, position);

        transform *= glm::mat4_cast(glm::quat(glm::radians(rotation)));

        // Aplicamos la escala en los ejes locales.
        transform = glm::scale(transform, scale);

        return transform;
    }
};
