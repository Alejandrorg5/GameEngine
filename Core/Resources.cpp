#include "Resources.h"
#include "Mesh.h"
#include <fstream>
#include <algorithm>
#include <cstring>

namespace {
Mesh Primitive(const std::string& type) {
    Mesh mesh;
    const auto triangle = [&](glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec2 uvA,
                              glm::vec2 uvB, glm::vec2 uvC) {
        const glm::vec3 normal = glm::normalize(glm::cross(b - a, c - a));
        const auto start = static_cast<unsigned int>(mesh.vertices.size());
        mesh.vertices.push_back({a, normal, uvA});
        mesh.vertices.push_back({b, normal, uvB});
        mesh.vertices.push_back({c, normal, uvC});
        mesh.indices.insert(mesh.indices.end(), {start, start + 1, start + 2});
    };
    const auto quad = [&](glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 d) {
        triangle(a, b, c, {0, 1}, {0, 0}, {1, 0});
        triangle(a, c, d, {0, 1}, {1, 0}, {1, 1});
    };
    if (type == "Cube" || type == "Pyramid") {
        const glm::vec3 corners[] = {{-1, 0, -1}, {1, 0, -1}, {1, 0, 1}, {-1, 0, 1},
            {-1, 2, -1}, {1, 2, -1}, {1, 2, 1}, {-1, 2, 1}};
        if (type == "Cube") {
            const unsigned int faces[][4] = {{0, 1, 5, 4}, {1, 2, 6, 5}, {2, 3, 7, 6},
                {3, 0, 4, 7}, {4, 5, 6, 7}, {3, 2, 1, 0}};
            for (const auto& face : faces) {
                quad(corners[face[0]], corners[face[3]], corners[face[2]], corners[face[1]]);
            }
        } else {
            for (int i = 0; i < 4; ++i)
                triangle(
                    corners[i], {0, 2, 0}, corners[(i + 1) % 4], {0, 1}, {0.5f, 0}, {1, 1});
            quad(corners[0], corners[1], corners[2], corners[3]);
        }
    } else if (type == "Sphere") {
        constexpr unsigned int rings = 16, segments = 24;
        for (unsigned int y = 0; y <= rings; ++y)
            for (unsigned int x = 0; x <= segments; ++x) {
                const float u = static_cast<float>(x) / segments,
                            v = static_cast<float>(y) / rings;
                const float angle = u * 6.2831853f, latitude = v * 3.14159265f;
                const glm::vec3 normal(
                    sin(latitude) * cos(angle), cos(latitude), sin(latitude) * sin(angle));
                mesh.vertices.push_back({normal + glm::vec3(0, 1, 0), normal, {u, v}});
            }
        for (unsigned int y = 0; y < rings; ++y)
            for (unsigned int x = 0; x < segments; ++x) {
                const unsigned int a = y * (segments + 1) + x, b = a + segments + 1;
                if (y > 0) mesh.indices.insert(mesh.indices.end(), {a, a + 1, b});
                if (y + 1 < rings) mesh.indices.insert(mesh.indices.end(), {a + 1, b + 1, b});
            }
    } else {
        constexpr unsigned int segments = 24;
        for (unsigned int i = 0; i < segments; ++i) {
            const float a = i * 6.2831853f / segments, b = (i + 1) * 6.2831853f / segments;
            const glm::vec3 p(cos(a), 0, sin(a)), q(cos(b), 0, sin(b)), up(0, 2, 0);
            const float u0 = static_cast<float>(i) / segments,
                        u1 = static_cast<float>(i + 1) / segments;
            triangle(p, p + up, q, {u0, 1}, {u0, 0}, {u1, 1});
            triangle(q, p + up, q + up, {u1, 1}, {u0, 0}, {u1, 0});
            const glm::vec2 capP = (glm::vec2(p.x, p.z) + 1.0f) * 0.5f;
            const glm::vec2 capQ = (glm::vec2(q.x, q.z) + 1.0f) * 0.5f;
            triangle({0, 0, 0}, p, q, {0.5f, 0.5f}, capP, capQ);
            triangle(up, q + up, p + up, {0.5f, 0.5f}, capQ, capP);
        }
    }
    mesh.SetupMesh();
    return mesh;
}

bool Valid(const std::string& id) {
    return !id.empty() && id.find_first_not_of("0123456789_mt") == std::string::npos;
}

bool ReadMesh(const std::filesystem::path& file, Mesh& result) {
    std::ifstream in(file, std::ios::binary | std::ios::ate);
    const auto size = in.tellg();
    in.seekg(0);
    char magic[4];
    unsigned counts[2];
    in.read(magic, 4);
    in.read(reinterpret_cast<char*>(counts), sizeof(counts));
    if (!in || std::memcmp(magic, "MSH2", 4) || counts[0] == 0 || counts[1] == 0
        || counts[1] % 3
        || size
               != std::streamoff(
                   12 + sizeof(Render::Vertex) * counts[0] + sizeof(unsigned) * counts[1]))
        return false;
    Mesh mesh;
    mesh.vertices.resize(counts[0]);
    mesh.indices.resize(counts[1]);
    in.read(reinterpret_cast<char*>(mesh.vertices.data()), sizeof(Render::Vertex) * counts[0]);
    in.read(reinterpret_cast<char*>(mesh.indices.data()), sizeof(unsigned) * counts[1]);
    if (!in || *std::max_element(mesh.indices.begin(), mesh.indices.end()) >= counts[0])
        return false;
    mesh.SetupMesh();
    result = std::move(mesh);
    return true;
}

bool ReadTexture(const std::filesystem::path& file, Texture& texture) {
    std::ifstream in(file, std::ios::binary | std::ios::ate);
    const auto size = in.tellg();
    in.seekg(0);
    char magic[4];
    int header[4];
    in.read(magic, 4);
    in.read(reinterpret_cast<char*>(header), sizeof(header));
    if (!in || std::memcmp(magic, "TEX2", 4)) return false;
    const int w = header[0], h = header[1];
    if (w < 1 || h < 1 || w > 16384 || h > 16384 || size != std::streamoff(20 + 4 * w * h))
        return false;
    std::vector<char> pixels(4 * w * h);
    if (!in.read(pixels.data(), pixels.size())) return false;
    texture.width = w;
    texture.height = h;
    if (!texture.handle) glGenTextures(1, &texture.handle);
    glBindTexture(GL_TEXTURE_2D, texture.handle);
    glTexParameteri(
        GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, header[2] ? GL_LINEAR_MIPMAP_LINEAR : GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, header[2] ? GL_LINEAR : GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, header[3] ? GL_REPEAT : GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, header[3] ? GL_REPEAT : GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);
    return true;
}
}

Texture::~Texture() {
    if (handle) glDeleteTextures(1, &handle);
}

std::shared_ptr<Mesh> Resources::GetMesh(const std::string& id) {
    if (auto resource = meshes[id].lock()) return resource;
    auto mesh = std::make_shared<Mesh>();
    if (id == "Cube" || id == "Cylinder" || id == "Sphere" || id == "Pyramid")
        *mesh = Primitive(id);
    else if (!Valid(id) || !ReadMesh(library / (id + ".mesh"), *mesh))
        return {};
    mesh->id = id;
    meshes[id] = mesh;
    return mesh;
}

std::shared_ptr<Texture> Resources::GetTexture(const std::string& id) {
    if (auto resource = textures[id].lock()) return resource;
    auto texture = std::make_shared<Texture>();
    if (!Valid(id) || !ReadTexture(library / (id + ".tex"), *texture)) return {};
    texture->id = id;
    textures[id] = texture;
    return texture;
}

long Resources::References(const std::string& id) const {
    if (auto it = textures.find(id); it != textures.end()) return it->second.use_count();
    if (auto it = meshes.find(id); it != meshes.end()) return it->second.use_count();
    return 0;
}

Resources::Usage Resources::Memory(const std::string& id) const {
    Usage usage;
    for (const auto& [key, weak] : meshes) {
        if (!id.empty() && id != key) continue;
        if (auto mesh = weak.lock()) {
            ++usage.meshes;
            usage.bytes += mesh->vertices.size() * sizeof(Render::Vertex);
            usage.bytes += mesh->indices.size() * sizeof(unsigned);
        }
    }
    for (const auto& [key, weak] : textures) {
        if (!id.empty() && id != key) continue;
        if (auto texture = weak.lock()) {
            ++usage.textures;
            // Contamos cada nivel de la textura RGBA, incluido el último de 1 x 1.
            int w = texture->width, h = texture->height;
            while (w > 0 && h > 0) {
                usage.bytes += size_t(w) * h * 4;
                if (w == 1 && h == 1) break;
                w = std::max(1, w / 2);
                h = std::max(1, h / 2);
            }
        }
    }
    return usage;
}

void Resources::Reload(const std::string& asset) {
    for (auto& [id, weak] : meshes)
        if (id.rfind(asset + "_m", 0) == 0)
            if (auto mesh = weak.lock()) ReadMesh(library / (id + ".mesh"), *mesh);
    for (auto& [id, weak] : textures)
        if (id == asset || id.rfind(asset + "_t", 0) == 0)
            if (auto texture = weak.lock()) ReadTexture(library / (id + ".tex"), *texture);
}
