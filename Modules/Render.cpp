#include "Engine.h"
#include "Window.h"
#include "Render.h"
#include "Log.h"
#include "../Core/Components/MeshComponent.h"
#include "../Core/GameObject.h"
#include <glm/gtc/type_ptr.hpp>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

constexpr int shadowSize = 2048;

Render::Render() : Module() {
    name = "render";
    background.r = 0;
    background.g = 0;
    background.b = 0;
    background.a = 0;
}

// Liberamos los recursos de OpenGL en CleanUp, mientras tenemos el contexto activo.
Render::~Render() {
}

// Compilamos los sombreadores y preparamos los recursos de OpenGL.
namespace {
GLuint CompileShader(GLenum type, const char* source) {
    const GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint success = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        GLint length = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
        std::string message(length > 0 ? length : 1, '\0');
        glGetShaderInfoLog(shader, static_cast<GLsizei>(message.size()), nullptr, &message[0]);
        LOG("Shader compilation failed: %s", message.c_str());
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}
}

GLuint Render::Program(const char* vertexSource, const char* fragmentSource) {
    const GLuint vertex = CompileShader(GL_VERTEX_SHADER, vertexSource);
    if (!vertex) return 0;
    const GLuint fragment = CompileShader(GL_FRAGMENT_SHADER, fragmentSource);
    if (!fragment) {
        glDeleteShader(vertex);
        return 0;
    }
    GLuint shaderProgram = glCreateProgram();
    glAttachShader(shaderProgram, vertex);
    glAttachShader(shaderProgram, fragment);
    glLinkProgram(shaderProgram);
    glDeleteShader(vertex);
    glDeleteShader(fragment);
    GLint success = GL_FALSE;
    glGetProgramiv(shaderProgram, GL_LINK_STATUS, &success);
    if (!success) {
        GLint length = 0;
        glGetProgramiv(shaderProgram, GL_INFO_LOG_LENGTH, &length);
        std::string message(length > 0 ? length : 1, '\0');
        glGetProgramInfoLog(
            shaderProgram, static_cast<GLsizei>(message.size()), nullptr, &message[0]);
        LOG("Shader link failed: %s", message.c_str());
        glDeleteProgram(shaderProgram);
        shaderProgram = 0;
        return 0;
    }
    return shaderProgram;
}

bool Render::Awake() {
    const char* vertexSource = R"glsl(#version 330 core
layout(location = 0) in vec3 position;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec2 uv;
layout(location = 3) in vec3 vertexColor;
uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
uniform bool useVertexColor;
out vec2 texCoord;
out vec3 color;
out vec3 world;
out vec3 surface;
void main() {
    world = (model * vec4(position, 1.0)).xyz;
    gl_Position = projection * view * vec4(world, 1.0);
    surface = useVertexColor
        ? vec3(0,1,0)
        : normalize(transpose(inverse(mat3(model))) * normal);
    texCoord = uv;
    color = useVertexColor ? vertexColor : vec3(1.0);
}
)glsl";
    const char* fragmentSource = R"glsl(#version 330 core
in vec2 texCoord;
in vec3 color;
in vec3 world;
in vec3 surface;
uniform vec3 tint;
uniform vec3 eye;
uniform vec3 sunDirection;
uniform vec3 sunlight;
uniform vec3 moonlight;
uniform vec3 ambient;
uniform vec3 fogColor;
uniform float fogDensity;
uniform float fogStart;
uniform bool paving;
uniform sampler2DShadow depthMap;
uniform mat4 lightMatrix;
uniform bool shadows;
uniform bool useVertexColor;
uniform sampler2D diffuseTexture;
uniform bool textured;
out vec4 fragmentColor;
void main() {
    if (useVertexColor) {
        fragmentColor = vec4(color, 1.0);
        return;
    }
    vec3 base = tint;
    if (textured) base *= texture(diffuseTexture, texCoord).rgb;
    if (paving) {
        vec2 tile = world.xz / vec2(1.4, 0.85);
        tile.x += mod(floor(tile.y), 2.0) * 0.5;
        float variation = fract(sin(dot(floor(tile), vec2(41.3, 73.7))) * 1729.0);
        vec2 edge = min(fract(tile), 1.0 - fract(tile));
        vec2 aa = max(fwidth(world.xz), vec2(0.001));
        vec2 grout = smoothstep(vec2(0), aa, edge);
        base *= (0.92 + 0.15 * variation) * (0.87 + 0.13 * min(grout.x, grout.y));
    }
    // Iluminamos de noche desde el lado opuesto al sol sin otro mapa de sombras.
    float facing = dot(normalize(surface), sunDirection);
    float light = max(facing, 0.0);
    float moon = max(-facing, 0.0);
    float sun = 1.0;
    if (shadows) {
        vec3 p = (lightMatrix * vec4(world,1)).xyz * 0.5 + 0.5;
        if (all(greaterThan(p, vec3(0))) && all(lessThan(p, vec3(1)))) {
            p.z -= max(0.0007, 0.0018 * (1.0 - light));
            sun = texture(depthMap, p);
        }
    }
    vec3 lit = base * (ambient + sunlight * light * sun + moonlight * moon);
    float haze = max(distance(eye, world) - fogStart, 0.0) * fogDensity;
    fragmentColor = vec4(mix(fogColor, lit, exp(-haze * haze)), 1.0);
}
)glsl";
    shaderProgram = Program(vertexSource, fragmentSource);
    if (!shaderProgram || !CreateSky()) return false;
    modelLocation = glGetUniformLocation(shaderProgram, "model");
    viewLocation = glGetUniformLocation(shaderProgram, "view");
    projectionLocation = glGetUniformLocation(shaderProgram, "projection");
    texturedLocation = glGetUniformLocation(shaderProgram, "textured");
    tintLocation = glGetUniformLocation(shaderProgram, "tint");
    pavingLocation = glGetUniformLocation(shaderProgram, "paving");
    vertexColorLocation = glGetUniformLocation(shaderProgram, "useVertexColor");
    glUseProgram(shaderProgram);
    glUniform1i(glGetUniformLocation(shaderProgram, "diffuseTexture"), 0);
    lightLocation = glGetUniformLocation(shaderProgram, "lightMatrix");
    shadowsLocation = glGetUniformLocation(shaderProgram, "shadows");
    glUniform1i(glGetUniformLocation(shaderProgram, "depthMap"), 1);
    glUseProgram(0);

    glGenTextures(1, &shadowMap);
    glBindTexture(GL_TEXTURE_2D, shadowMap);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, shadowSize, shadowSize, 0,
        GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);

    glGenFramebuffers(1, &shadowBuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowBuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowMap, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) return false;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    unsigned char pixels[64 * 64 * 4];
    for (int y = 0; y < 64; ++y) {
        for (int x = 0; x < 64; ++x) {
            const unsigned char value = ((x / 8 + y / 8) % 2) ? 255 : 0;
            const int offset = (y * 64 + x) * 4;
            pixels[offset] = pixels[offset + 1] = pixels[offset + 2] = value;
            pixels[offset + 3] = 255;
        }
    }

    glGenTextures(1, &checkerTexture);
    glBindTexture(GL_TEXTURE_2D, checkerTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 64, 64, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glBindTexture(GL_TEXTURE_2D, 0);

    glGenVertexArrays(1, &lineVAO);
    glGenBuffers(1, &lineVBO);
    glBindVertexArray(lineVAO);
    glBindBuffer(GL_ARRAY_BUFFER, lineVBO);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), nullptr);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    LOG("OpenGL default shader compiled and linked successfully");
    return true;
}

void Render::Shadows(const std::vector<GameObject*>& casters, const glm::mat4& light) {
    glUseProgram(shaderProgram);
    glUniform1i(shadowsLocation, false);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);
    if (casters.empty()) return;

    GLint target, viewport[4];
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &target);
    glGetIntegerv(GL_VIEWPORT, viewport);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowBuffer);
    glViewport(0, 0, shadowSize, shadowSize);
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    BeginScene(glm::mat4(1), light);
    for (auto* object : casters) {
        SetObject(object->GetGlobalMatrix(), 0, true);
        object->GetComponent<MeshComponent>()->mesh->Draw();
    }

    glBindFramebuffer(GL_FRAMEBUFFER, target);
    glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    glUniformMatrix4fv(lightLocation, 1, GL_FALSE, glm::value_ptr(light));
    glUniform1i(shadowsLocation, true);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, shadowMap);
    glActiveTexture(GL_TEXTURE0);
}

void Render::BeginScene(const glm::mat4& view, const glm::mat4& projection) {
    glUseProgram(shaderProgram);
    glUniformMatrix4fv(viewLocation, 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(projectionLocation, 1, GL_FALSE, glm::value_ptr(projection));
}

void Render::SetObject(const glm::mat4& model, GLuint texture, bool vertexColor) {
    glUniformMatrix4fv(modelLocation, 1, GL_FALSE, glm::value_ptr(model));
    glUniform1i(texturedLocation, texture != 0);
    SetMaterial(glm::vec3(1), false);
    glUniform1i(vertexColorLocation, vertexColor);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);
}

void Render::SetMaterial(const glm::vec3& tint, bool paving) {
    glUniform3fv(tintLocation, 1, glm::value_ptr(tint));
    glUniform1i(pavingLocation, paving);
}

void Render::DrawLines(const std::vector<glm::vec3>& points, const glm::vec3& color) {
    if (points.empty()) return;
    SetObject(glm::mat4(1.0f), 0, true);
    glVertexAttrib3f(3, color.x, color.y, color.z);
    glBindVertexArray(lineVAO);
    glBindBuffer(GL_ARRAY_BUFFER, lineVBO);
    glBufferData(
        GL_ARRAY_BUFFER, points.size() * sizeof(glm::vec3), points.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(points.size()));
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

// Completamos el arranque del módulo antes del primer fotograma.
bool Render::Start() {
    LOG("render start");
    return true;
}

// Limpiamos los búferes en Scene::RenderScene al activar cada vista.
bool Render::PreUpdate() {
    return true;
}

bool Render::Update(float dt) {
    return true;
}

bool Render::PostUpdate() {
    // Intercambiamos los búferes desde el editor o el juego al terminar de dibujar.
    return true;
}

// Liberamos los recursos gráficos antes de destruir el contexto de OpenGL.
bool Render::CleanUp() {
    LOG("Destroying SDL render");
    glUseProgram(0);
    if (skyProgram) glDeleteProgram(skyProgram);
    skyProgram = 0;
    if (shaderProgram) glDeleteProgram(shaderProgram);
    shaderProgram = 0;
    if (checkerTexture) glDeleteTextures(1, &checkerTexture);
    if (shadowBuffer) glDeleteFramebuffers(1, &shadowBuffer);
    if (shadowMap) glDeleteTextures(1, &shadowMap);
    if (lineVAO) glDeleteVertexArrays(1, &lineVAO);
    if (lineVBO) glDeleteBuffers(1, &lineVBO);
    checkerTexture = lineVAO = lineVBO = 0;
    return true;
}

void Render::SetBackgroundColor(SDL_Color color) {
    background = color;
}

void Render::SetViewPort(const SDL_Rect& rect) {
    SDL_SetRenderViewport(renderer, &rect);
}

void Render::ResetViewPort() {
    SDL_SetRenderViewport(renderer, &viewport);
}

// Dibujamos la textura completa o solo la región seleccionada.
bool Render::DrawTexture(SDL_Texture* texture, int x, int y, const SDL_Rect* section,
    float speed, double angle, int pivotX, int pivotY) const {
    bool ret = true;
    int scale = Engine::GetInstance().GetWindow().GetScale();

    // Calculamos el rectángulo de destino con las coordenadas decimales que usa SDL3.
    SDL_FRect rect;
    rect.x = (float)((int)(camera.x * speed) + x * scale);
    rect.y = (float)((int)(camera.y * speed) + y * scale);

    if (section != NULL) {
        rect.w = (float)(section->w * scale);
        rect.h = (float)(section->h * scale);
    } else {
        float tw = 0.0f, th = 0.0f;
        if (!SDL_GetTextureSize(texture, &tw, &th)) {
            LOG("SDL_GetTextureSize failed: %s", SDL_GetError());
            return false;
        }
        rect.w = tw * scale;
        rect.h = th * scale;
    }

    const SDL_FRect* src = NULL;
    SDL_FRect srcRect;
    if (section != NULL) {
        srcRect.x = (float)section->x;
        srcRect.y = (float)section->y;
        srcRect.w = (float)section->w;
        srcRect.h = (float)section->h;
        src = &srcRect;
    }

    SDL_FPoint* p = NULL;
    SDL_FPoint pivot;
    if (pivotX != INT_MAX && pivotY != INT_MAX) {
        pivot.x = (float)pivotX;
        pivot.y = (float)pivotY;
        p = &pivot;
    }

    // Convertimos el resultado de SDL3 en 0 si todo va bien o en -1 si falla.
    int rc = SDL_RenderTextureRotated(renderer, texture, src, &rect, angle, p, SDL_FLIP_NONE)
                 ? 0
                 : -1;
    if (rc != 0) {
        LOG("Cannot blit to screen. SDL_RenderTextureRotated error: %s", SDL_GetError());
        ret = false;
    }

    return ret;
}

bool Render::DrawRectangle(const SDL_Rect& rect, Uint8 r, Uint8 g, Uint8 b, Uint8 a,
    bool filled, bool use_camera) const {
    bool ret = true;
    int scale = Engine::GetInstance().GetWindow().GetScale();

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, r, g, b, a);

    SDL_FRect rec;
    if (use_camera) {
        rec.x = (float)((int)(camera.x + rect.x * scale));
        rec.y = (float)((int)(camera.y + rect.y * scale));
        rec.w = (float)(rect.w * scale);
        rec.h = (float)(rect.h * scale);
    } else {
        rec.x = (float)(rect.x * scale);
        rec.y = (float)(rect.y * scale);
        rec.w = (float)(rect.w * scale);
        rec.h = (float)(rect.h * scale);
    }

    int result =
        (filled ? SDL_RenderFillRect(renderer, &rec) : SDL_RenderRect(renderer, &rec)) ? 0 : -1;

    if (result != 0) {
        LOG("Cannot draw quad to screen. SDL_RenderFillRect/SDL_RenderRect error: %s",
            SDL_GetError());
        ret = false;
    }

    return ret;
}

bool Render::DrawLine(
    int x1, int y1, int x2, int y2, Uint8 r, Uint8 g, Uint8 b, Uint8 a, bool use_camera) const {
    bool ret = true;
    int scale = Engine::GetInstance().GetWindow().GetScale();

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, r, g, b, a);

    float X1, Y1, X2, Y2;

    if (use_camera) {
        X1 = (float)(camera.x + x1 * scale);
        Y1 = (float)(camera.y + y1 * scale);
        X2 = (float)(camera.x + x2 * scale);
        Y2 = (float)(camera.y + y2 * scale);
    } else {
        X1 = (float)(x1 * scale);
        Y1 = (float)(y1 * scale);
        X2 = (float)(x2 * scale);
        Y2 = (float)(y2 * scale);
    }

    int result = SDL_RenderLine(renderer, X1, Y1, X2, Y2) ? 0 : -1;

    if (result != 0) {
        LOG("Cannot draw quad to screen. SDL_RenderLine error: %s", SDL_GetError());
        ret = false;
    }

    return ret;
}

bool Render::DrawCircle(
    int x, int y, int radius, Uint8 r, Uint8 g, Uint8 b, Uint8 a, bool use_camera) const {
    bool ret = true;
    int scale = Engine::GetInstance().GetWindow().GetScale();

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, r, g, b, a);

    int result = -1;
    SDL_FPoint points[360];

    float factor = (float)M_PI / 180.0f;

    float cx = (float)((use_camera ? camera.x : 0) + x * scale);
    float cy = (float)((use_camera ? camera.y : 0) + y * scale);

    for (int i = 0; i < 360; ++i) {
        points[i].x = cx + (float)(radius * cos(i * factor));
        points[i].y = cy + (float)(radius * sin(i * factor));
    }

    result = SDL_RenderPoints(renderer, points, 360) ? 0 : -1;

    if (result != 0) {
        LOG("Cannot draw quad to screen. SDL_RenderPoints error: %s", SDL_GetError());
        ret = false;
    }

    return ret;
}
