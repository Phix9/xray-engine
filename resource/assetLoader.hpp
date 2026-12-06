#pragma once

#include <fstream>
#include <json.hpp>
#include <stb_image.h>
#include <assimp/Importer.hpp>
#include <assimp/material.h>
#include <assimp/GltfMaterial.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <glm/gtc/type_ptr.hpp>

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "render/renderData.hpp"
#include "resource/shaderModule.hpp"

namespace XrayEngine
{
    class AssetLoader
    {
    public:
        static void LoadModel(std::string filePath, std::vector<MeshData> &meshDatas);
        static void LoadMaterial(std::string filePath, MaterialData &materialData, std::unordered_map<TextureAssetInfo, TextureData> &textureDatas, std::unordered_map<std::string, ShaderModule> &shaderModules);

        private:        
        static int LoadAiMesh(const aiScene &scene, uint32_t index, std::vector<MeshData> &meshDatas, std::vector<BoundingBox> &meshBoundingBoxes);
        static TextureData LoadTextureFile(const std::string &path, ColorSpace colorSpace);
        static std::string LoadShaderFile(const std::string &path);
        
        static Pass StringToPass(const std::string &value);
        static StencilFaceState ParseStencilFace(const nlohmann::json &face);
    };
}