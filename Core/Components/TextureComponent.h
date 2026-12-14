#pragma once
#include "Component.h"
#include "../Resources.h"

class TextureComponent final : public Component {
public:
    std::shared_ptr<Texture> texture;
    unsigned Id() const { return texture ? texture->handle : 0; }
    int Width() const { return texture ? texture->width : 0; }
    int Height() const { return texture ? texture->height : 0; }
    bool ShowsChecker() const { return showChecker; }
    void SetChecker(bool enabled) { showChecker = enabled; }

private:
    bool showChecker = false;
};
