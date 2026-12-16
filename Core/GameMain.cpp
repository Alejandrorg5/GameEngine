#include "Components/CameraComponent.h"
#include "../Modules/Engine.h"
#include "../Modules/RunEngine.h"
#include "../Modules/Scene.h"
#include "../Modules/Window.h"

namespace {
class GameView final : public Module {
public:
    bool Start() override {
        auto& scene = Engine::GetInstance().GetScene();
        const auto saved = scene.Library().Folder().parent_path() / "Project.scene";
        if (std::filesystem::exists(saved) && !scene.Load(saved)) return false;
        scene.Play();
        return scene.MainCamera() != nullptr;
    }

    bool Update(float dt) override {
        auto& engine = Engine::GetInstance();
        int width, height;
        SDL_GetWindowSizeInPixels(engine.GetWindow().Handle(), &width, &height);
        if (width <= 0 || height <= 0) return true;
        glViewport(0, 0, width, height);
        auto* camera = engine.GetScene().MainCamera();
        if (!camera) return false;
        const float aspect = static_cast<float>(width) / height;
        engine.GetScene().RenderScene(camera->View(), camera->Projection(aspect), aspect, true);
        SDL_GL_SwapWindow(engine.GetWindow().Handle());
        return true;
    }
};
}

int main() {
    Engine::GetInstance().AddModule(std::make_shared<GameView>());
    return RunEngine();
}
