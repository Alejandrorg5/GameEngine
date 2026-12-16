#include "Render.h"
#include "../Core/Environment.h"
#include <glm/gtc/type_ptr.hpp>

bool Render::CreateSky() {
    // Cubrimos la pantalla con un triángulo y calculamos la dirección de cada píxel.
    const char* vertex = R"glsl(#version 330 core
uniform mat4 inverseClip;
out vec3 direction;
void main() {
    vec2 p = vec2(gl_VertexID == 1 ? 3 : -1, gl_VertexID == 2 ? 3 : -1);
    gl_Position = vec4(p, 1, 1);
    direction = (inverseClip * gl_Position).xyz;
}
)glsl";
    const char* fragment = R"glsl(#version 330 core
in vec3 direction;
uniform vec3 sunDirection;
uniform float daylight;
uniform float clouds;
uniform vec3 horizon;
out vec4 color;

float randomAt(vec2 p) {
    vec3 a = fract(p.xyx * vec3(0.1031, 0.1137, 0.1379));
    a += dot(a, a.yzx + 33.33);
    return fract((a.x + a.y) * a.z);
}

float noiseAt(vec2 p) {
    vec2 i = floor(p);
    vec2 t = smoothstep(vec2(0), vec2(1), fract(p));
    float a = mix(randomAt(i), randomAt(i + vec2(1,0)), t.x);
    float b = mix(randomAt(i + vec2(0,1)), randomAt(i + vec2(1)), t.x);
    return mix(a, b, t.y);
}

void main() {
    vec3 ray = normalize(direction);
    float height = max(ray.y, 0.0);
    vec3 zenith = mix(vec3(0.012,0.025,0.085), vec3(0.13,0.45,0.87), daylight);
    vec3 sky = mix(horizon, zenith, sqrt(height));
    float facing = max(dot(ray, sunDirection), 0.0);
    float dusk = 1.0 - smoothstep(0.0, 0.45, abs(sunDirection.y));
    vec3 glow = mix(vec3(1,0.93,0.69), vec3(1,0.39,0.12), dusk);
    sky += glow * (0.32 * pow(facing, 14.0) + smoothstep(0.9994, 0.9998, facing))
           * smoothstep(-0.09, 0.03, sunDirection.y);

    if (height > 0.0) {
        vec2 stars = ray.xz / (1.0 + height) * 520.0;
        float star = step(0.995, randomAt(floor(stars)));
        star *= 1.0 - smoothstep(0.03, 0.32, length(fract(stars) - 0.5));
        sky += star * (1.0 - daylight) * smoothstep(0.0, 0.15, height);
        if (clouds > 0.0) {
            vec2 p = 2.4 * ray.xz / (height + 0.12);
            float n = 0.6 * noiseAt(p) + 0.27 * noiseAt(p * 2.3) + 0.13 * noiseAt(p * 5.2);
            float cover = smoothstep(0.65, 0.93, n + clouds * 0.46);
            vec3 cloud = mix(horizon, vec3(1), 0.75 * daylight);
            sky = mix(sky, cloud, cover * smoothstep(0.0, 0.18, height));
        }
    }
    sky *= 1.0 - 0.65 * smoothstep(0.0, 0.9, -ray.y);
    color = vec4(sky, 1.0);
}
)glsl";
    skyProgram = Program(vertex, fragment);
    return skyProgram != 0;
}

void Render::SetEnvironment(const Environment& env,
    const glm::mat4& view, const glm::mat4& projection) {
    const auto sun = env.Sun();
    const float day = glm::smoothstep(-0.18f, 0.35f, sun.y);
    const float dusk = 1 - glm::smoothstep(0.f, 0.4f, std::abs(sun.y));
    const auto ambient = glm::mix(glm::vec3(.21f, .26f, .40f), glm::vec3(.68f, .73f, .8f), day);
    const auto sunset = glm::vec3(1, .52f, .28f);
    const auto light = glm::mix(glm::vec3(1), sunset, dusk) * env.sunlight
        * (0.53f * env.intensity * glm::smoothstep(0.f, .18f, sun.y));
    const auto base = env.fog ? env.fogColor : glm::vec3(.72f, .81f, .89f);
    const auto haze = base * glm::mix(glm::vec3(.12f, .17f, .32f), glm::vec3(1), day);
    const auto horizon = glm::mix(haze, sunset, dusk * (env.fog ? .24f : .76f));

    if (env.sky) {
        const auto inverse = glm::inverse(projection * glm::mat4(glm::mat3(view)));
        glUseProgram(skyProgram);
        glUniformMatrix4fv(glGetUniformLocation(skyProgram, "inverseClip"), 1,
            GL_FALSE, glm::value_ptr(inverse));
        glUniform3fv(glGetUniformLocation(skyProgram, "sunDirection"), 1, glm::value_ptr(sun));
        glUniform3fv(glGetUniformLocation(skyProgram, "horizon"), 1, glm::value_ptr(horizon));
        glUniform1f(glGetUniformLocation(skyProgram, "daylight"), day);
        glUniform1f(glGetUniformLocation(skyProgram, "clouds"), env.clouds);
        glDisable(GL_DEPTH_TEST);
        glBindVertexArray(lineVAO);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glBindVertexArray(0);
    }

    glUseProgram(shaderProgram);
    const auto set = [&](const char* name, const glm::vec3& value) {
        glUniform3fv(glGetUniformLocation(shaderProgram, name), 1, glm::value_ptr(value));
    };
    set("sunDirection", sun);
    set("sunlight", light);
    set("ambient", ambient);
    set("eye", glm::vec3(glm::inverse(view)[3]));
    set("fogColor", haze);
    glUniform1f(glGetUniformLocation(shaderProgram, "fogStart"), env.fogStart);
    glUniform1f(glGetUniformLocation(shaderProgram, "fogDensity"), env.fog ? env.density : 0);
}
