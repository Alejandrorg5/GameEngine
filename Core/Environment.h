#pragma once
#include <glm/glm.hpp>

namespace pugi { class xml_node; }

struct Environment {
    bool sky = true, cycle = true, fog = false;
    float hour = 10, speed = 0.5f, clouds = 0.35f;
    float intensity = 1, azimuth = 0;
    glm::vec3 sunlight{1, 0.96f, 0.9f};
    glm::vec3 fogColor{0.72f, 0.81f, 0.89f};
    float fogStart = 25, density = 0.008f;

    void Advance(float seconds);
    glm::vec3 Sun() const;
    void Save(pugi::xml_node scene) const;
    bool Load(pugi::xml_node scene);
};
