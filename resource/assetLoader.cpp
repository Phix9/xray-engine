#define STB_IMAGE_IMPLEMENTATION

#include "assetLoader.hpp"

#include <sstream>

namespace XrayEngine
{
    void AssetLoader::LoadModel(std::string filePath,
                                std::vector<MeshData> &meshDatas)
    {
        Assimp::Importer importer;
        const unsigned int flags = aiProcess_Triangulate | aiProcess_CalcTangentSpace | aiProcess_GenSmoothNormals | aiProcess_JoinIdenticalVertices;

        const aiScene *scene = importer.ReadFile(filePath, flags);
        if (scene == nullptr || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) != 0 || scene->mRootNode == nullptr)
        {
            throw std::runtime_error("Assimp failed to load \"" + filePath + "\": " + importer.GetErrorString());
        }

        std::vector<BoundingBox> meshBoundingBoxes(scene->mNumMeshes);
        for (unsigned int i = 0; i < scene->mNumMeshes; i++)
        {
            LoadAiMesh(*scene, i, meshDatas, meshBoundingBoxes);
        }
    }

    void AssetLoader::LoadMaterial(std::string filePath, MaterialData &materialData, std::unordered_map<TextureAssetInfo, TextureData> &textureDatas, std::unordered_map<std::string, ShaderModule> &shaderModules)
    {
        std::ifstream file(filePath);
        if (!file.is_open())
        {
            throw std::runtime_error("Failed to open material file \"" + filePath + "\"");
        }

        nlohmann::json data;
        file >> data;

        materialData.pass = ePassDeferredLighting;

        if (data.contains("name") && data["name"].is_string())
        {
            materialData.name = data["name"];
        }
        if (data.contains("vertexShaderPath") && data["vertexShaderPath"].is_string())
        {
            materialData.vertexShaderPath = data["vertexShaderPath"];
        }
        if (data.contains("fragmentShaderPath") && data["fragmentShaderPath"].is_string())
        {
            materialData.fragmentShaderPath = data["fragmentShaderPath"];
        }
        if (data.contains("pass") && data["pass"].is_string())
        {
            materialData.pass = StringToPass(data["pass"]);
        }
        if (data.contains("topology") && data["topology"].is_number_integer())
        {
            materialData.topology = static_cast<Topology>(data["topology"]);
        }
        if (data.contains("cullMode") && data["cullMode"].is_number_integer())
        {
            materialData.cullMode = static_cast<CullMode>(data["cullMode"]);
        }
        if (data.contains("vertexType") && data["vertexType"].is_number_integer())
        {
            materialData.vertexType = static_cast<VertexType>(data["vertexType"]);
        }
        if (data.contains("polygonMode") && data["polygonMode"].is_number_integer())
        {
            materialData.polygonMode = static_cast<PolygonMode>(data["polygonMode"]);
        }
        if (data.contains("depthWrite") && data["depthWrite"].is_boolean())
        {
            materialData.depthWrite = data["depthWrite"];
        }
        if (data.contains("stencil") && data["stencil"].is_object())
        {
            if (data["stencil"].contains("front"))
            {
                materialData.stencil.front = ParseStencilFace(data["stencil"]["front"]);
            }
            if (data["stencil"].contains("back"))
            {
                materialData.stencil.back = ParseStencilFace(data["stencil"]["back"]);
            }
        }
        if (data.contains("scalars") && data["scalars"].is_array())
        {
            for (const nlohmann::json &scalar : data["scalars"])
            {
                const ShaderStage stage = scalar.contains("stage") ? static_cast<ShaderStage>(scalar["stage"].get<uint32_t>()) : ShaderStage::eUndefined;
                materialData.setScalar(scalar["name"].get<std::string>(), scalar["value"].get<float>(), stage);
            }
        }

        if (data.contains("vectors") && data["vectors"].is_array())
        {
            for (const nlohmann::json &vector : data["vectors"])
            {
                const ShaderStage stage = vector.contains("stage") ? static_cast<ShaderStage>(vector["stage"].get<uint32_t>()) : ShaderStage::eUndefined;

                glm::vec4 value(0.0f);
                const std::vector<float> values = vector["value"].get<std::vector<float>>();
                for (int i = 0; i < values.size() && i < 4; i++)
                {
                    value[i] = values[i];
                }

                materialData.setVector(vector["name"].get<std::string>(), value, stage);
            }
        }

        const std::string directory = filePath.substr(0, filePath.find_last_of("/\\") + 1);

        if (!materialData.vertexShaderPath.empty())
        {
            materialData.vertexShaderPath = directory + materialData.vertexShaderPath;
        }
        if (!materialData.fragmentShaderPath.empty())
        {
            materialData.fragmentShaderPath = directory + materialData.fragmentShaderPath;
        }

        const auto loadShaderModule = [&](const std::string &path, shaderc_shader_kind shaderKind)
        {
            if (path.empty() || shaderModules.find(path) != shaderModules.end())
            {
                return;
            }

            ShaderModule module;
            module.bytes = ShaderModule::CompileShader(LoadShaderFile(path), shaderKind, path);
            shaderModules[path] = std::move(module);
        };
        loadShaderModule(materialData.vertexShaderPath, shaderc_vertex_shader);
        loadShaderModule(materialData.fragmentShaderPath, shaderc_fragment_shader);

        if (data.contains("textures") && data["textures"].is_array())
        {
            for (const nlohmann::json &texture : data["textures"])
            {
                const ShaderStage stage = texture.contains("stage") ? static_cast<ShaderStage>(texture["stage"].get<uint32_t>()) : ShaderStage::eUndefined;
                const ColorSpace colorSpace = texture["value"].contains("colorSpace")
                                                  ? static_cast<ColorSpace>(texture["value"]["colorSpace"].get<uint32_t>())
                                                  : ColorSpace::eLinear;

                TextureInfoData info;
                info.path = directory + texture["value"]["path"].get<std::string>();
                info.colorSpace = colorSpace;

                const TextureAssetInfo textureAssetInfo{info.path, info.colorSpace};
                if (textureDatas.find(textureAssetInfo) == textureDatas.end())
                {
                    textureDatas[textureAssetInfo] = LoadTextureFile(info.path, colorSpace);
                }

                materialData.setTexture(texture["name"].get<std::string>(), info, stage);
            }
        }
    }

    int AssetLoader::LoadAiMesh(const aiScene &scene, uint32_t index, std::vector<MeshData> &meshDatas, std::vector<BoundingBox> &meshBoundingBoxes)
    {
        const aiMesh *aiMesh = scene.mMeshes[index];

        MeshData meshData;
        meshData.vertices.resize(aiMesh->mNumVertices);

        const bool hasNormals = aiMesh->mNormals != nullptr;
        const bool hasTangents = aiMesh->mTangents != nullptr && aiMesh->mBitangents != nullptr;
        const bool hasTexCoords = aiMesh->mTextureCoords[0] != nullptr;

        for (unsigned int v = 0; v < aiMesh->mNumVertices; v++)
        {
            MeshVertex vertex;

            const aiVector3D &position = aiMesh->mVertices[v];
            vertex.position = glm::vec3(position.x, position.y, position.z);

            vertex.normal = hasNormals ? glm::normalize(glm::vec3(aiMesh->mNormals[v].x, aiMesh->mNormals[v].y, aiMesh->mNormals[v].z)) : glm::vec3(0.0f);

            vertex.texCoord = hasTexCoords ? glm::vec2(aiMesh->mTextureCoords[0][v].x, 1.0f - aiMesh->mTextureCoords[0][v].y) : glm::vec2(0.0f);

            if (hasTangents)
            {
                const glm::vec3 tangent(aiMesh->mTangents[v].x, aiMesh->mTangents[v].y, aiMesh->mTangents[v].z);
                const glm::vec3 bitangent(aiMesh->mBitangents[v].x, aiMesh->mBitangents[v].y, aiMesh->mBitangents[v].z);
                const float handedness = glm::dot(glm::cross(vertex.normal, tangent), bitangent) < 0.0f ? -1.0f : 1.0f;
                vertex.tangent = glm::vec4(tangent, handedness);
            }
            else
            {
                vertex.tangent = glm::vec4(1.0f, 0.0f, 0.0f, 1.0f);
            }

            meshData.vertices[v] = vertex;
        }

        meshData.indices.reserve(aiMesh->mNumFaces * 3);
        for (unsigned int f = 0; f < aiMesh->mNumFaces; f++)
        {
            const aiFace &face = aiMesh->mFaces[f];
            if (face.mNumIndices < 3)
            {
                continue;
            }

            for (unsigned int i = 0; i < face.mNumIndices; i++)
            {
                meshData.indices.push_back(face.mIndices[i]);
            }
        }

        BoundingBox boundingBox;
        if (aiMesh->mNumVertices > 0)
        {
            boundingBox.min = glm::vec3(std::numeric_limits<float>::max());
            boundingBox.max = glm::vec3(-std::numeric_limits<float>::max());
            for (unsigned int v = 0; v < aiMesh->mNumVertices; v++)
            {
                boundingBox.min = glm::min(boundingBox.min, meshData.vertices[v].position);
                boundingBox.max = glm::max(boundingBox.max, meshData.vertices[v].position);
            }
            boundingBox.valid = true;
        }

        const int meshDataIndex = static_cast<int>(meshDatas.size());
        meshDatas.push_back(std::move(meshData));
        meshBoundingBoxes[index] = boundingBox;

        return meshDataIndex;
    }
    
    Pass AssetLoader::StringToPass(const std::string &value)
    {
        if (value == "Forward") return ePassForwardLighting;
        if (value == "DeferredLighting") return ePassDeferredLighting;
        if (value == "Transparency") return ePassTransparency;
        if (value == "PostProcess") return ePassPostProcess;
        return ePassUndefined;
    }

    StencilFaceState AssetLoader::ParseStencilFace(const nlohmann::json &face)
    {
        StencilFaceState state;
        if (face.contains("stencilValue")) state.stencilValue = face["stencilValue"].get<uint32_t>();
        if (face.contains("compareMask")) state.compareMask = face["compareMask"].get<uint32_t>();
        if (face.contains("writeMask")) state.writeMask = face["writeMask"].get<uint32_t>();
        if (face.contains("compareOperation")) state.compareOperation = static_cast<StencilCompareOperation>(face["compareOperation"].get<uint32_t>());
        if (face.contains("failOperation")) state.failOperation = static_cast<StencilOperation>(face["failOperation"].get<uint32_t>());
        if (face.contains("passOperation")) state.passOperation = static_cast<StencilOperation>(face["passOperation"].get<uint32_t>());
        if (face.contains("depthFailOperation")) state.depthFailOperation = static_cast<StencilOperation>(face["depthFailOperation"].get<uint32_t>());
        return state;
    }

    TextureData AssetLoader::LoadTextureFile(const std::string &path, ColorSpace colorSpace)
    {
        int width = 0;
        int height = 0;
        int channels = 0;
        unsigned char *decoded = stbi_load(path.c_str(), &width, &height, &channels, 4);
        if (decoded == nullptr)
        {
            throw std::runtime_error("Failed to load texture \"" + path + "\": " + stbi_failure_reason());
        }

        TextureData textureData;
        textureData.width = static_cast<uint32_t>(width);
        textureData.height = static_cast<uint32_t>(height);
        textureData.pixels = decoded;
        textureData.format = colorSpace == ColorSpace::eSRGB ? vk::Format::eR8G8B8A8Srgb : vk::Format::eR8G8B8A8Unorm;

        return textureData;
    }

    std::string AssetLoader::LoadShaderFile(const std::string &path)
    {
        std::ifstream file(path);
        if (!file.is_open())
        {
            throw std::runtime_error("Failed to open shader file \"" + path + "\"");
        }

        std::ostringstream buffer;
        buffer << file.rdbuf();
        return buffer.str();
    }
}