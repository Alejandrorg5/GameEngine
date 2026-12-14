#pragma once

#include "Component.h"
#include "../Mesh.h"
#include <memory>

class MeshComponent : public Component {
public:
    std::shared_ptr<Mesh> mesh;
    bool showVertexNormals = false;
    bool showFaceNormals = false;
    float normalLength = 0.25f;

    void Render();
    bool Bounds(glm::vec3& low, glm::vec3& high) const;
};
