#include "Environment.h"
#include "Asset.h"
#include <cmath>

void Environment::Advance(float seconds) {
    if (cycle) hour = std::fmod(hour + seconds * speed, 24.f);
}

glm::vec3 Environment::Sun() const {
    const float angle = glm::radians((hour - 6) * 15);
    const float yaw = glm::radians(azimuth);
    // Inclinamos la trayectoria para que al mediodía también tengamos sombras.
    const float x = std::cos(angle), y = std::sin(angle);
    const float z = 0.4f * y;
    return glm::normalize(glm::vec3(x * std::cos(yaw) - z * std::sin(yaw),
        y, x * std::sin(yaw) + z * std::cos(yaw)));
}

void Environment::Save(pugi::xml_node scene) const {
    auto node = scene.append_child("environment");
    node.append_attribute("sky") = sky;
    node.append_attribute("cycle") = cycle;
    node.append_attribute("fog") = fog;
    node.append_attribute("hour") = hour;
    node.append_attribute("speed") = speed;
    node.append_attribute("clouds") = clouds;
    node.append_attribute("intensity") = intensity;
    node.append_attribute("azimuth") = azimuth;
    node.append_attribute("fogStart") = fogStart;
    node.append_attribute("density") = density;
    WriteVector(node, "sunlight", sunlight);
    WriteVector(node, "fogColor", fogColor);
}

bool Environment::Load(pugi::xml_node scene) {
    const auto node = scene.child("environment");
    if (!node) {
        // Respetamos el fondo plano y la hora fija de las escenas anteriores.
        sky = cycle = false;
        return true;
    }
    sky = node.attribute("sky").as_bool(true);
    cycle = node.attribute("cycle").as_bool(true);
    fog = node.attribute("fog").as_bool();
    hour = node.attribute("hour").as_float(10);
    speed = node.attribute("speed").as_float(0.5f);
    clouds = node.attribute("clouds").as_float(0.35f);
    intensity = node.attribute("intensity").as_float(1);
    azimuth = node.attribute("azimuth").as_float();
    fogStart = node.attribute("fogStart").as_float(25);
    density = node.attribute("density").as_float(0.008f);
    sunlight = ReadVector(node, "sunlight", sunlight);
    fogColor = ReadVector(node, "fogColor", fogColor);
    const auto color = [](glm::vec3 c) {
        return glm::all(glm::greaterThanEqual(c, glm::vec3(0)))
            && glm::all(glm::lessThanEqual(c, glm::vec3(1)));
    };
    return hour >= 0 && hour < 24 && speed >= 0 && speed <= 4
        && clouds >= 0 && clouds <= 1 && intensity >= 0 && intensity <= 3
        && azimuth >= -180 && azimuth <= 180 && fogStart >= 0 && fogStart <= 500
        && density >= 0 && density <= 0.1f && color(sunlight) && color(fogColor);
}
