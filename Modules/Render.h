#pragma once

#include "Module.h"
#include "SDL3/SDL.h"
#include <glm/glm.hpp>
#include <glad/glad.h>
#include <climits>
#include <vector>

class Render : public Module {
public:
    struct Vertex {
        glm::vec3 Position;
        glm::vec3 Normal;
        glm::vec2 TexCoords;
    };

    Render();

    // Liberamos los recursos gráficos en CleanUp antes de destruir el módulo.
    virtual ~Render();

    // Preparamos los sombreadores y los búferes de OpenGL.
    bool Awake();

    // Completamos el arranque antes del primer fotograma.
    bool Start();

    // Participamos en las tres fases de cada fotograma.
    bool PreUpdate();
    bool Update(float dt);
    bool PostUpdate();

    // Liberamos los recursos mientras el contexto de OpenGL sigue activo.
    bool CleanUp();
    void SetEnvironment(const struct Environment& settings,
        const glm::mat4& view, const glm::mat4& projection);
    void BeginScene(const glm::mat4& view, const glm::mat4& projection);
    void SetObject(const glm::mat4& model, GLuint texture, bool vertexColor = false);
    void Shadows(const std::vector<class GameObject*>& casters, const glm::mat4& light);
    void SetMaterial(const glm::vec3& color, bool paving);
    void DrawLines(const std::vector<glm::vec3>& points, const glm::vec3& color);

    GLuint GetCheckerTexture() const { return checkerTexture; }

    void SetViewPort(const SDL_Rect& rect);
    void ResetViewPort();

    // Dibujamos texturas y figuras en dos dimensiones con SDL.
    bool DrawTexture(SDL_Texture* texture, int x, int y, const SDL_Rect* section = NULL,
        float speed = 1.0f, double angle = 0, int pivotX = INT_MAX, int pivotY = INT_MAX) const;
    bool DrawRectangle(const SDL_Rect& rect, Uint8 r, Uint8 g, Uint8 b, Uint8 a = 255,
        bool filled = true, bool useCamera = true) const;
    bool DrawLine(int x1, int y1, int x2, int y2, Uint8 r, Uint8 g, Uint8 b, Uint8 a = 255,
        bool useCamera = true) const;
    bool DrawCircle(int x1, int y1, int redius, Uint8 r, Uint8 g, Uint8 b, Uint8 a = 255,
        bool useCamera = true) const;

    // Guardamos el color de fondo.
    void SetBackgroundColor(SDL_Color color);

public:
    SDL_Renderer* renderer;
    SDL_Rect camera;
    SDL_Rect viewport;
    SDL_Color background;

private:
    static GLuint Program(const char* vertexSource, const char* fragmentSource);
    bool CreateSky();
    GLuint shaderProgram = 0, skyProgram = 0;
    GLint tintLocation = -1, pavingLocation = -1;
    GLuint shadowMap = 0, shadowBuffer = 0;
    GLint lightLocation = -1, shadowsLocation = -1;
    GLuint checkerTexture = 0;
    GLuint lineVAO = 0, lineVBO = 0;
    GLint modelLocation = -1;
    GLint viewLocation = -1;
    GLint projectionLocation = -1;
    GLint texturedLocation = -1;
    GLint vertexColorLocation = -1;
    bool vsync = false;
};
