#include "Importer.h"
#include "../Modules/Scene.h"
#include "../Modules/Render.h"
#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <IL/il.h>
#include <algorithm>
#include <fstream>
#include <random>
#include <set>
#include <sstream>
#include <glm/gtc/quaternion.hpp>
#include <cstring>

namespace fs = std::filesystem;

namespace {
std::string Lower(std::string text) {
    for (auto& c : text)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

bool Supported(const fs::path& path) {
    static const std::set<std::string> extensions{
        ".fbx", ".dds", ".png", ".jpg", ".jpeg", ".tga", ".bmp"};
    return extensions.count(Lower(path.extension().u8string())) != 0;
}

std::vector<char> Read(const fs::path& path) {
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input || input.tellg() <= 0 || input.tellg() > 512 * 1024 * 1024) return {};
    std::vector<char> bytes(static_cast<size_t>(input.tellg()));
    input.seekg(0);
    if (!input.read(bytes.data(), bytes.size())) return {};
    return bytes;
}

std::string Signature(const fs::path& file) {
    uint64_t hash = 14695981039346656037ull;
    for (unsigned char c : Read(file))
        hash = (hash ^ c) * 1099511628211ull;
    return std::to_string(hash);
}

bool ValidId(const std::string& id) {
    return !id.empty() && id.find_first_not_of("0123456789") == std::string::npos;
}

fs::path Meta(fs::path file) {
    return file += ".meta";
}

ImportSettings Settings(pugi::xml_node n) {
    ImportSettings s;
    s.scale = n.attribute("scale").as_float(1);
    s.axis = n.attribute("axis").as_int();
    s.ignoreCameras = n.attribute("ignoreCameras").as_bool(true);
    s.ignoreLights = n.attribute("ignoreLights").as_bool(true);
    s.linear = n.attribute("linear").as_bool(true);
    s.repeat = n.attribute("repeat").as_bool(true);
    s.flipX = n.attribute("flipX").as_bool();
    s.flipY = n.attribute("flipY").as_bool();
    return s;
}

void Describe(pugi::xml_node n, const Asset& a) {
    n.append_attribute("uid") = a.id.c_str();
    if (a.model) {
        n.append_attribute("scale") = a.settings.scale;
        n.append_attribute("axis") = a.settings.axis;
        n.append_attribute("ignoreCameras") = a.settings.ignoreCameras;
        n.append_attribute("ignoreLights") = a.settings.ignoreLights;
    } else {
        n.append_attribute("linear") = a.settings.linear;
        n.append_attribute("repeat") = a.settings.repeat;
        n.append_attribute("flipX") = a.settings.flipX;
        n.append_attribute("flipY") = a.settings.flipY;
    }
}

bool Save(const pugi::xml_document& doc, const fs::path& file) {
    if (fs::exists(file)) {
        const auto bytes = Read(file);
        std::ostringstream stream;
        doc.save(stream);
        if (std::string(bytes.begin(), bytes.end()) == stream.str()) return true;
    }
    auto tmp = file;
    tmp += ".tmp";
    if (!doc.save_file(tmp.c_str())) return false;
    fs::rename(tmp, file);
    return true;
}

bool WritePixels(
    const fs::path& file, int w, int h, const unsigned char* pixels, const ImportSettings& s) {
    if (!pixels || w < 1 || h < 1 || w > 16384 || h > 16384) return false;
    std::ofstream out(file, std::ios::binary);
    const int header[] = {w, h, s.linear, s.repeat};
    out.write("TEX2", 4);
    out.write(reinterpret_cast<const char*>(header), sizeof(header));
    std::vector<char> row(w * 4);
    for (int y = 0; y < h; ++y) {
        const auto* src = pixels + (s.flipY ? h - 1 - y : y) * w * 4;
        for (int x = 0; x < w; ++x)
            std::memcpy(&row[x * 4], src + (s.flipX ? w - 1 - x : x) * 4, 4);
        out.write(row.data(), row.size());
    }
    out.close();
    return out.good();
}

bool DecodeTexture(
    const fs::path& file, const void* data, unsigned size, const ImportSettings& settings) {
    if (!size) return false;
    ILuint image;
    ilGenImages(1, &image);
    ilBindImage(image);
    ilEnable(IL_ORIGIN_SET);
    ilOriginFunc(IL_ORIGIN_UPPER_LEFT);
    const bool ok = (ilLoadL(IL_TYPE_UNKNOWN, data, size) || ilLoadL(IL_TGA, data, size))
                    && ilConvertImage(IL_RGBA, IL_UNSIGNED_BYTE)
                    && WritePixels(file, ilGetInteger(IL_IMAGE_WIDTH),
                        ilGetInteger(IL_IMAGE_HEIGHT), ilGetData(), settings);
    ilDeleteImages(1, &image);
    return ok;
}

bool WriteMesh(const fs::path& file, const aiMesh& mesh) {
    if (!mesh.mNumVertices || !mesh.mNumFaces) return false;
    std::ofstream out(file, std::ios::binary);
    const unsigned header[] = {mesh.mNumVertices, mesh.mNumFaces * 3};
    out.write("MSH2", 4);
    out.write(reinterpret_cast<const char*>(header), sizeof(header));
    static_assert(sizeof(Render::Vertex) == 8 * sizeof(float));
    for (unsigned i = 0; i < mesh.mNumVertices; ++i) {
        const auto& p = mesh.mVertices[i];
        const auto n = mesh.HasNormals() ? mesh.mNormals[i] : aiVector3D(0, 1, 0);
        const auto uv = mesh.HasTextureCoords(0) ? mesh.mTextureCoords[0][i] : aiVector3D();
        const Render::Vertex v{{p.x, p.y, p.z}, {n.x, n.y, n.z}, {uv.x, uv.y}};
        out.write(reinterpret_cast<const char*>(&v), sizeof(v));
    }
    for (unsigned i = 0; i < mesh.mNumFaces; ++i) {
        if (mesh.mFaces[i].mNumIndices != 3) return false;
        out.write(reinterpret_cast<const char*>(mesh.mFaces[i].mIndices), 3 * sizeof(unsigned));
    }
    out.close();
    return out.good();
}

const aiScene* Load(Assimp::Importer& reader, const fs::path& file) {
    const auto bytes = Read(file);
    reader.SetPropertyBool(AI_CONFIG_IMPORT_FBX_PRESERVE_PIVOTS, false);
    reader.SetPropertyInteger(
        AI_CONFIG_PP_SBP_REMOVE, aiPrimitiveType_LINE | aiPrimitiveType_POINT);
    return reader.ReadFileFromMemory(bytes.data(), bytes.size(),
        aiProcess_Triangulate | aiProcess_SortByPType | aiProcess_GenSmoothNormals
            | aiProcess_FlipUVs | aiProcess_ValidateDataStructure,
        "fbx");
}

std::string Diffuse(const aiMaterial& material) {
    aiString name;
    material.GetTexture(aiTextureType_DIFFUSE, 0, &name);
    std::string path = name.C_Str();
    std::replace(path.begin(), path.end(), '\\', '/');
    return path;
}

fs::path Resolve(const fs::path& folder, const std::string& ref) {
    const auto parts = fs::u8path(ref).relative_path();
    for (auto first = parts.begin(); first != parts.end(); ++first) {
        fs::path path = folder;
        for (auto it = first; it != parts.end(); ++it)
            if (*it != "." && *it != "..") path /= *it;
        if (fs::is_regular_file(path)) return path;
    }
    return {};
}
}

Importer::Importer(fs::path project)
    : source(project / "Assets"), library(project / "Library") {
    ilInit();
}

const Asset* Importer::Find(const std::string& id) const {
    for (const auto& a : assets)
        if (a.id == id) return &a;
    return nullptr;
}

bool Importer::Model(Asset& a, const fs::path& file) {
    Assimp::Importer reader;
    const auto* scene = Load(reader, file);
    if (!scene || !scene->HasMeshes() || !scene->mRootNode) return false;
    std::vector<std::string> materials(scene->mNumMaterials);
    for (unsigned i = 0; i < scene->mNumMaterials; ++i) {
        const auto ref = Diffuse(*scene->mMaterials[i]);
        if (ref.empty()) continue;
        auto& uid = materials[i];
        if (const auto* image = scene->GetEmbeddedTexture(ref.c_str())) {
            uid = a.id + "_t" + std::to_string(i);
            const auto path = library / (uid + ".tex");
            if (image->mHeight == 0) {
                if (!DecodeTexture(path, image->pcData, image->mWidth, {})) return false;
            } else {
                std::vector<aiTexel> pixels(
                    image->pcData, image->pcData + image->mWidth * image->mHeight);
                for (auto& pixel : pixels)
                    std::swap(pixel.r, pixel.b);
                if (!WritePixels(path, image->mWidth, image->mHeight,
                        reinterpret_cast<unsigned char*>(pixels.data()), {}))
                    return false;
            }
            a.textures.push_back({uid, ref});
        } else {
            const auto local = Resolve(file.parent_path(), ref);
            for (const auto& texture : assets) {
                if (texture.model) continue;
                if (!local.empty()
                    && fs::equivalent(source / fs::u8path(texture.path), local)) {
                    uid = texture.id;
                    break;
                }
                if (Lower(fs::u8path(texture.path).filename().u8string())
                    == Lower(fs::u8path(ref).filename().u8string()))
                    uid = texture.id;
            }
        }
    }

    for (unsigned i = 0; i < scene->mNumMeshes; ++i) {
        const auto& mesh = *scene->mMeshes[i];
        const auto id = a.id + "_m" + std::to_string(i);
        if (!WriteMesh(library / (id + ".mesh"), mesh)) return false;
        a.meshes.push_back({id, mesh.mName.length ? mesh.mName.C_Str() : "Mesh"});
    }

    pugi::xml_document doc;
    auto model = doc.append_child("object");
    model.append_attribute("name") = file.stem().u8string().c_str();
    WriteVector(model, "scale", glm::vec3(a.settings.scale));
    WriteVector(model, "rotation",
        {a.settings.axis == 1      ? -90.f
            : a.settings.axis == 2 ? 90.f
                                   : 0.f,
            0, 0});

    const auto writeNode = [&](auto& self, const aiNode& node, pugi::xml_node parent) -> void {
        const aiCamera* camera = nullptr;
        bool light = false;
        for (unsigned i = 0; i < scene->mNumCameras; ++i)
            if (scene->mCameras[i]->mName == node.mName) camera = scene->mCameras[i];
        for (unsigned i = 0; i < scene->mNumLights; ++i)
            if (scene->mLights[i]->mName == node.mName) light = true;
        if (!node.mNumMeshes && !node.mNumChildren) {
            const std::string label = node.mName.C_Str();
            if (a.settings.ignoreCameras)
                for (unsigned i = 0; i < scene->mNumCameras; ++i)
                    if (label == std::string(scene->mCameras[i]->mName.C_Str()) + ".Target")
                        return;
            if (a.settings.ignoreLights)
                for (unsigned i = 0; i < scene->mNumLights; ++i)
                    if (label == std::string(scene->mLights[i]->mName.C_Str()) + ".Target")
                        return;
        }
        if (!node.mNumMeshes && !node.mNumChildren
            && ((camera && a.settings.ignoreCameras) || (light && a.settings.ignoreLights)))
            return;

        auto object = parent.append_child("object");
        object.append_attribute("name") = node.mName.C_Str();
        aiVector3D s, p;
        aiQuaternion q;
        node.mTransformation.Decompose(s, q, p);
        WriteVector(object, "position", {p.x, p.y, p.z});
        WriteVector(object, "scale", {s.x, s.y, s.z});
        WriteVector(
            object, "rotation", glm::degrees(glm::eulerAngles(glm::quat(q.w, q.x, q.y, q.z))));

        if (camera && !a.settings.ignoreCameras) {
            auto lens = object.append_child("camera");
            lens.append_attribute("near") = camera->mClipPlaneNear;
            lens.append_attribute("far") = camera->mClipPlaneFar;
            lens.append_attribute("fov") = glm::degrees(
                2 * atan(tan(camera->mHorizontalFOV)
                    / (camera->mAspect > 0 ? camera->mAspect : 1)));
        }

        for (unsigned i = 0; i < node.mNumMeshes; ++i) {
            const unsigned index = node.mMeshes[i];
            const auto& mesh = a.meshes[index];
            auto child = object;
            if (node.mNumMeshes > 1) {
                child = object.append_child("object");
                child.append_attribute("name") = mesh.name.c_str();
            }

            if (a.path == "Street/StreetEnvironment.fbx") {
                if (mesh.name == "Line002" || mesh.name == "Object010"
                    || mesh.name == "Plane001") {
                    child.append_attribute("paving") = true;
                    const bool road = mesh.name == "Line002";
                    const bool plaza = mesh.name == "Object010";
                    child.attribute("name") = road ? "Avenue" : plaza ? "Plaza" : "Pavement";
                    WriteVector(child, "tint",
                        road    ? glm::vec3(.39f, .42f, .45f)
                        : plaza ? glm::vec3(.70f, .63f, .53f)
                                : glm::vec3(.57f, .55f, .49f));
                }
            }
            child.append_attribute("mesh") = mesh.id.c_str();
            child.append_attribute("texture") =
                materials[scene->mMeshes[index]->mMaterialIndex].c_str();
        }
        for (unsigned i = 0; i < node.mNumChildren; ++i)
            self(self, *node.mChildren[i], object);
    };

    writeNode(writeNode, *scene->mRootNode, model);

    if (a.path == "Street/StreetEnvironment.fbx") {
        auto group = model.child("object").child("object");
        group.attribute("name") = "City";
        auto root = model.child("object");
        if (group && root.attribute("name").as_string() == std::string("RootNode")
            && !group.next_sibling("object")) {
            model.append_move(group);
            model.remove_child(root);
        }
    }
    return Save(doc, library / (a.id + ".model"));
}

bool Importer::Convert(Asset& a, const std::string& signature, bool force) {
    const auto file = source / fs::u8path(a.path);
    pugi::xml_document doc;
    doc.load_file(Meta(file).c_str());
    auto meta = doc.child("asset");
    if (!force && signature == meta.attribute("signature").value()
        && a.id == meta.attribute("uid").value()) {
        bool ready = true;
        for (auto item : meta.children("output")) {
            const std::string id = item.attribute("id").value(),
                              ext = item.attribute("ext").value();
            if ((id != a.id && id.rfind(a.id + "_", 0) != 0)
                || id.find_first_not_of("0123456789_mt") != std::string::npos
                || (ext != ".mesh" && ext != ".tex" && ext != ".model")) {
                ready = false;
                break;
            }
            const auto path = library / (id + ext);
            if (!fs::is_regular_file(path)
                || fs::file_size(path) != item.attribute("bytes").as_ullong()) {
                ready = false;
                break;
            }
            if (ext != ".model")
                (ext == ".mesh" ? a.meshes : a.textures)
                    .push_back({id, item.attribute("name").value()});
        }
        if (ready && (a.model ? !a.meshes.empty() : !a.textures.empty())) return true;
    }

    a.textures.clear();
    a.meshes.clear();
    if (a.model) {
        if (!Model(a, file)) return false;
    } else {
        const auto bytes = Read(file);
        if (!DecodeTexture(library / (a.id + ".tex"), bytes.data(),
                static_cast<unsigned>(bytes.size()), a.settings))
            return false;
        a.textures.push_back({a.id, file.filename().u8string()});
    }

    doc.reset();
    meta = doc.append_child("asset");
    Describe(meta, a);
    meta.append_attribute("signature") = signature.c_str();

    const auto record = [&](const ResourceInfo& info, const char* ext) {
        auto output = meta.append_child("output");
        output.append_attribute("id") = info.id.c_str();
        output.append_attribute("name") = info.name.c_str();
        output.append_attribute("ext") = ext;
        output.append_attribute("bytes") = fs::file_size(library / (info.id + ext));
    };

    if (a.model) record({a.id, a.path}, ".model");
    for (const auto& m : a.meshes)
        record(m, ".mesh");
    for (const auto& t : a.textures)
        record(t, ".tex");
    return Save(doc, Meta(file));
}

bool Importer::Scan(bool rebuild) try {
    error.clear();
    if (!fs::is_directory(source)) {
        error = "Missing Assets folder";
        return false;
    }
    fs::create_directories(library);
    assets.clear();
    static std::mt19937_64 random(std::random_device{}());
    std::set<std::string> paths;
    for (const auto& file : fs::recursive_directory_iterator(source))
        if (file.is_regular_file() && Supported(file.path()))
            paths.insert(file.path().lexically_relative(source).generic_u8string());

    std::string dependencies;
    for (const auto& path : paths) {
        Asset a;
        a.path = path;
        const auto file = source / fs::u8path(path);
        a.model = Lower(file.extension().u8string()) == ".fbx";
        pugi::xml_document doc;
        doc.load_file(Meta(file).c_str());
        a.id = doc.child("asset").attribute("uid").value();
        if (!ValidId(a.id) || Find(a.id)) a.id = std::to_string(random());
        a.settings = Settings(doc.child("asset"));
        if (!a.model) dependencies += path + a.id;
        assets.push_back(a);
    }

    pugi::xml_document catalog;
    auto list = catalog.append_child("library");
    std::set<std::string> outputs;
    for (auto& a : assets) {
        const auto file = source / fs::u8path(a.path);
        std::ostringstream key;
        pugi::xml_document settings;
        Describe(settings.append_child("options"), a);
        settings.print(key);
        key << "4:" << a.path;
        if (a.model) key << dependencies;
        const auto signature =
            Signature(file) + "-" + std::to_string(std::hash<std::string>{}(key.str()));
        if (!Convert(a, signature, rebuild)) {
            error += "Cannot import " + a.path + "\n";
            continue;
        }
        auto item = list.append_child("asset");
        item.append_attribute("path") = a.path.c_str();
        item.append_attribute("uid") = a.id.c_str();
        if (a.model) outputs.insert(a.id + ".model");
        for (const auto& m : a.meshes)
            outputs.insert(m.id + ".mesh");
        for (const auto& t : a.textures)
            outputs.insert(t.id + ".tex");
    }

    if (!Save(catalog, library / "catalog.xml")) error += "Cannot write catalog";
    if (!error.empty()) return false;

    for (const auto& file : fs::directory_iterator(library)) {
        const auto name = file.path().filename().string(),
                   ext = file.path().extension().string();
        if ((ext == ".model" || ext == ".mesh" || ext == ".tex")
            && ValidId(name.substr(0, name.find_first_of("_."))) && !outputs.count(name))
            fs::remove(file.path());
    }
    return true;
} catch (const std::exception& e) {

    error = e.what();
    return false;
}

bool Importer::Apply(const std::string& id, const ImportSettings& settings) try {
    const auto* asset = Find(id);
    if (!asset) return false;
    Asset a = *asset;
    a.settings = settings;
    pugi::xml_document doc;
    Describe(doc.append_child("asset"), a);
    if (!Save(doc, Meta(source / fs::u8path(a.path)))) return false;
    return Scan();
} catch (const std::exception& e) {

    error = e.what();
    return false;
}

bool Importer::Delete(const std::string& id) try {
    const auto* a = Find(id);
    if (!a) return false;
    const auto path = source / fs::u8path(a->path);
    fs::remove(path);
    fs::remove(Meta(path));
    return Scan();
} catch (const std::exception& e) {

    error = e.what();
    return false;
}

std::string Importer::Import(const fs::path& file) try {
    if (!Supported(file) || !fs::is_regular_file(file)) {
        error = "Unsupported or missing file";
        return {};
    }
    for (const auto& a : assets) {
        if (fs::equivalent(source / fs::u8path(a.path), file)) {
            const auto id = a.id;
            return Scan() ? id : "";
        }
    }

    auto folder = source / "Imports" / file.stem();
    for (int i = 2; fs::exists(folder); ++i)
        folder =
            source / "Imports" / fs::u8path(file.stem().u8string() + "_" + std::to_string(i));
    if (Lower(file.extension().u8string()) == ".fbx") {
        Assimp::Importer reader;
        const auto* scene = Load(reader, file);
        if (!scene || !scene->HasMeshes()) {
            error = "Invalid FBX";
            return {};
        }
        for (unsigned i = 0; i < scene->mNumMaterials; ++i) {
            const auto ref = Diffuse(*scene->mMaterials[i]);
            if (ref.empty() || scene->GetEmbeddedTexture(ref.c_str())) continue;
            const auto texture = Resolve(file.parent_path(), ref);
            if (texture.empty() || !Supported(texture)) continue;
            const auto copy = folder / texture.lexically_relative(file.parent_path());
            fs::create_directories(copy.parent_path());
            fs::copy_file(texture, copy, fs::copy_options::skip_existing);
        }
    }

    fs::create_directories(folder);
    const auto copy = folder / file.filename();
    fs::copy_file(file, copy);
    const auto relative = copy.lexically_relative(source).generic_u8string();
    Scan();
    for (const auto& a : assets)
        if (a.path == relative && (!a.meshes.empty() || !a.textures.empty())) return a.id;
    return {};
} catch (const std::exception& e) {

    error = e.what();
    return {};
}

bool Importer::Drop(Scene& scene, const fs::path& file) {
    if (scene.Mode() != Scene::State::Edit) {
        error = "Stop the simulation before importing";
        return false;
    }
    const auto id = Import(file);
    const auto* asset = Find(id);
    if (!asset) return false;
    if (asset->model) return scene.ImportModel(id);
    return !scene.GetSelection() || scene.ApplyTexture(id);
}
