#pragma once
#include "Module.h"
#include "../Core/Environment.h"
#include "../Core/GameObject.h"
#include "../Core/Grid.h"
#include "../Core/Resources.h"
#include "../Core/Octree.h"

class CameraComponent;

class Scene : public Module {
public:
    Scene();
    bool Awake() override;
    bool Start() override;
    bool Update(float dt) override;
    bool CleanUp() override;

    void RenderScene(
        const glm::mat4& view,
        const glm::mat4& projection,
        float aspect,
        bool game = false,
        const CameraComponent* preview = nullptr);

    bool ImportModel(const std::string& id);
    bool ApplyTexture(const std::string& id);
    std::function<void(const char*)> onDrop;

    GameObject* Raycast(const glm::vec3& origin, const glm::vec3& direction, float maxDistance);
    bool DuplicateSelection();
    bool DeleteObject(GameObject* object);

    enum class Primitive { Cube, Sphere, Pyramid, Cylinder };
    void CreatePrimitive(Primitive type);
    static std::string AssetPath(const std::string& relative);

    GameObject* GetSelection() const { return selectedObject; }
    void Select(GameObject* object) { selectedObject = object; }

    GameObject& Root() { return root; }
    Resources& Library() { return resources; }

    CameraComponent* MainCamera();
    void SetCamera(CameraComponent* camera);

    bool Save(const std::filesystem::path& file);
    bool Load(const std::filesystem::path& file);

    enum class State { Edit, Play, Pause };

    State Mode() const { return state; }
    float Time() const { return elapsed; }

    void Play();
    void Pause();
    bool Stop();

    bool* GetShowGrid() { return &showGrid; }
    bool* GetWireframe() { return &wireframe; }
    bool* GetDepthTest() { return &depthTest; }

    Environment environment;
    glm::vec3 background{0.20f, 0.29f, 0.40f};
    bool shadows = true;
    bool showBoxes = false, showRay = false, showTree = false, showFrustum = false;
    bool culling = true, useGameFrustum = false;
    size_t drawn = 0, candidates = 0;

    struct Statistics {
        size_t triangles = 0, shadowDraws = 0;
        std::array<size_t, 3> boxes{};
    };
    const Statistics& Stats() const { return stats; }
    bool colorFrustum = false;

    const Octree& Tree() const { return tree; }

private:
    Statistics stats;
    void DrawFrustumBoxes(const Frustum& frustum);
    void Serialize(pugi::xml_document& doc);
    bool Restore(const pugi::xml_document& doc);
    std::unique_ptr<GameObject> ReadObject(
        pugi::xml_node node, GameObject*& selection, int depth = 0);

    State state = State::Edit;
    float elapsed = 0;
    pugi::xml_document snapshot;
    Resources resources{""};
    Octree tree;
    std::vector<glm::vec3> lastRay;
    bool showGrid = false;
    bool wireframe = false;
    bool depthTest = true;
    GameObject root;
    Grid sceneGrid;
    GameObject* selectedObject = nullptr;
};
