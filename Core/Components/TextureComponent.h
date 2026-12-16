#pragma once
#include "Component.h"
#include <glm/glm.hpp>
#include "../Resources.h"

class TextureComponent final : public Component {
public:
    std::shared_ptr<Texture> texture;
    glm::vec3 tint{1};
    bool paving = false;

    unsigned Id() const { return texture ? texture->handle : 0; }
    int Width() const { return texture ? texture->width : 0; }
    int Height() const { return texture ? texture->height : 0; }

    bool ShowsChecker() const { return showChecker; }
    void SetChecker(bool enabled) { showChecker = enabled; }

private:
    bool showChecker = false;
};
