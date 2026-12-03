#pragma once
#include "Module.h"
#include "../Core/GameObject.h"
#include "../Core/Grid.h"
#include <assimp/cimport.h>

class Scene : public Module {
public:
    Scene();
    ~Scene() override;
    bool Awake() override;
    bool Start() override;
    bool CleanUp() override;
    void RenderScene(const glm::mat4& view, const glm::mat4& projection, float dt, GameObject* highlight = nullptr);
    bool ImportModel(const std::string& path);
    void HandleDrop(const char* path);
    GameObject* Raycast(const glm::vec3& origin, const glm::vec3& direction, float maxDistance);
    GameObject* GetModelRoot(GameObject* object);
    bool DeleteObject(GameObject* object);
    enum class Primitive { Cube, Sphere, Pyramid, Cylinder };
    void CreatePrimitive(Primitive type);
    static std::string AssetPath(const std::string& relative);
    GameObject* GetSelection() const { return selectedObject; }
    void Select(GameObject* object) { selectedObject = object; }
    GameObject& Root() { return root; }

    bool* GetShowGrid() { return &showGrid; }
    bool* GetWireframe() { return &wireframe; }
    bool* GetDepthTest() { return &depthTest; }
    glm::vec3 background{ 0.12f, 0.13f, 0.15f };
private:
    bool showGrid = true;
    bool wireframe = false;
    bool depthTest = true;
    GameObject root;
    aiLogStream stream{};
    Grid sceneGrid;
    GameObject* selectedObject = nullptr;
};
