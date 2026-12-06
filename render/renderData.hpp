#pragma once

#define GLM_ENABLE_EXPERIMENTAL 

#include <functional>
#include <string>
#include <unordered_map>
#include <vector>
#include <vulkan/vulkan.hpp>
#include <glm/glm.hpp>
#include <glm/gtx/hash.hpp>

namespace XrayEngine
{
    struct BoundingBox
    {
        glm::vec3 min{0.0f};
        glm::vec3 max{0.0f};
        bool valid{false};
    };

    struct MeshVertex
    {
        glm::vec3 position;
        glm::vec3 normal;
        glm::vec4 tangent;
        glm::vec2 texCoord;

        static std::vector<vk::VertexInputAttributeDescription> GetAttributeDescriptions()
        {
            std::vector<vk::VertexInputAttributeDescription> attributeDescriptions;
            attributeDescriptions.resize(4);

            attributeDescriptions[0].setBinding(0)
                .setLocation(0)
                .setFormat(vk::Format::eR32G32B32Sfloat)
                .setOffset(0);
            attributeDescriptions[1].setBinding(0)
                .setLocation(1)
                .setFormat(vk::Format::eR32G32B32Sfloat)
                .setOffset(sizeof(glm::vec3));
            attributeDescriptions[2].setBinding(0)
                .setLocation(2)
                .setFormat(vk::Format::eR32G32B32A32Sfloat)
                .setOffset(offsetof(MeshVertex, tangent));
            attributeDescriptions[3].setBinding(0)
                .setLocation(3)
                .setFormat(vk::Format::eR32G32Sfloat)
                .setOffset(offsetof(MeshVertex, texCoord));

            return attributeDescriptions;
        }

        static std::vector<vk::VertexInputBindingDescription> GetBindingDescriptions()
        {
            std::vector<vk::VertexInputBindingDescription> bindingDescriptions;
            bindingDescriptions.resize(1);

            bindingDescriptions[0].setBinding(0)
                .setInputRate(vk::VertexInputRate::eVertex)
                .setStride(sizeof(MeshVertex));

            return bindingDescriptions;
        }

        bool operator==(const MeshVertex& other) const
        {
            return position == other.position
                && normal == other.normal
                && tangent == other.tangent
                && texCoord == other.texCoord;
        }
    };

    struct MeshData
    {
        std::vector<MeshVertex> vertices;
        std::vector<uint32_t> indices;
    };

    struct TextureData
    {
        uint32_t width{0};
        uint32_t height{0};
        void* pixels{nullptr};
        vk::Format format{vk::Format::eUndefined};
    };

    enum Pass : uint8_t
    {
        ePassUndefined,
		ePassDeferredLighting,
		ePassForwardLighting,
		ePassTransparency,
		ePassPostProcess,
		ePassCount,
    };

    enum class MaterialAlphaMode : uint32_t
    {
        eOpaque,
        eMask,
        eBlend,
    };

    enum class Topology : uint32_t
    {
        eUndefined = 0,
        ePointList = 1,
        eLineList = 2,
        eLineStrip = 3,
        eTriangleList = 4,
        eTriangleStrip = 5,
        ePatchList = 6,
    };

    enum class CullMode : uint32_t
    {
        eNone = 0,
        eFront = 1,
        eBack = 2,
        eFrontBack = 3,
    };

    enum class VertexType : uint32_t
    {
        eVertexP = 0,
        eVertexPN = 1,
        eVertexPT = 2,
        eVertexPC = 3,
        eVertexPT0 = 4,
        eVertexPNT = 5,
        eVertexPNC = 6,
        eVertexPNT0 = 7,
        eVertexPTC = 8,
        eVertexPTT0 = 9,
        eVertexPCT0 = 10,
        eVertexPNTC = 11,
        eVertexPNTT0 = 12,
        eVertexPNCT0 = 13,
        eVertexPTCT0 = 14,
        eVertexPNTCT0 = 15,
        eVertexPNTBCT0 = 16,
    };

    enum class PolygonMode : uint32_t
    {
        eFill = 0,
        eLine = 1,
        ePoint = 2,
    };

    enum class ColorSpace : uint32_t
    {
        eUndefined = 0,
        eLinear = 1,
        eSRGB = 2,
    };

    enum class ShaderStage : uint32_t
    {
        eUndefined = 0,
        eMaterialVertex = 3,
        eMaterialFragment = 4,
        eMaterialShared = 5,
        eCompute = 6,
        eComputeVertex = 7,
        eComputeFragment = 8,
        eComputeShared = 9,
    };

    enum class StencilCompareOperation : uint32_t
    {
        eAlwaysFalse = 0,
        eLess = 1,
        eEqual = 2,
        eLessEqual = 3,
        eGreater = 4,
        eNotEqual = 5,
        eGreaterEqual = 6,
        eAlwaysTrue = 7,
    };

    enum class StencilOperation : uint32_t
    {
        eKeep = 0,
        eZero = 1,
        eReplace = 2,
        eIncrementClamp = 3,
        eDecrementClamp = 4,
        eInvert = 5,
        eIncrementWrap = 6,
        eDecrementWrap = 7,
    };

    struct StencilFaceState
    {
        uint32_t stencilValue{0};
        uint32_t compareMask{0xFF};
        uint32_t writeMask{0xFF};
        StencilCompareOperation compareOperation{StencilCompareOperation::eAlwaysTrue};
        StencilOperation failOperation{StencilOperation::eKeep};
        StencilOperation passOperation{StencilOperation::eKeep};
        StencilOperation depthFailOperation{StencilOperation::eKeep};
    };

    struct StencilState
    {
        StencilFaceState front;
        StencilFaceState back;
    };

    struct TextureAssetInfo
    {
        std::string path;
        ColorSpace colorSpace{ColorSpace::eLinear};

        bool operator==(const TextureAssetInfo &other) const
        {
            return path == other.path && colorSpace == other.colorSpace;
        }
    };

    struct TextureInfoData
    {
        std::string path;
        ColorSpace colorSpace{ColorSpace::eLinear};
        uint32_t texCoord{0};
    };

    template <typename T>
    struct Parameter
    {
        std::string name;
        T value;
    };

    struct MaterialData
    {
        using Scalar = float;
        using Vector = glm::vec4;
        
    	template<typename Type>
    	using Parameters = std::vector<std::vector<Parameter<Type>>>;

        std::string name;

        std::string vertexShaderPath;
        std::string fragmentShaderPath;        

        Pass pass;
        Topology topology{Topology::eTriangleList};
        CullMode cullMode{CullMode::eBack};
        VertexType vertexType{VertexType::eVertexPNTT0};
        PolygonMode polygonMode{PolygonMode::eFill};

        bool depthWrite{true};

        StencilState stencil;

        Parameters<Scalar> scalars;
        Parameters<Vector> vectors;
        Parameters<TextureInfoData> textures;

        void setScalar(const std::string &key, Scalar value, ShaderStage stage = ShaderStage::eMaterialFragment) { setParameter(scalars, key, value, stage); }
        void setVector(const std::string &key, const Vector &value, ShaderStage stage = ShaderStage::eMaterialFragment) { setParameter(vectors, key, value, stage); }
        void setTexture(const std::string &key, const TextureInfoData &value, ShaderStage stage = ShaderStage::eMaterialFragment) { setParameter(textures, key, value, stage); }

        bool hasScalar(const std::string &key) const { return findParameter(scalars, key) != nullptr; }
        bool hasVector(const std::string &key) const { return findParameter(vectors, key) != nullptr; }
        bool hasTexture(const std::string &key) const { return findParameter(textures, key) != nullptr; }

        Scalar scalar(const std::string &key, Scalar fallback = Scalar{0.0f}) const
        {
            const Scalar *value = findParameter(scalars, key);
            return value != nullptr ? *value : fallback;
        }

        Vector vector(const std::string &key, const Vector &fallback = Vector{0.0f}) const
        {
            const Vector *value = findParameter(vectors, key);
            return value != nullptr ? *value : fallback;
        }

        TextureInfoData texture(const std::string &key) const
        {
            const TextureInfoData *value = findParameter(textures, key);
            return value != nullptr ? *value : TextureInfoData{};
        }

    private:
        template <typename T>
        static void setParameter(Parameters<T> &parameters, const std::string &key, const T &value, ShaderStage stage)
        {
            const size_t index = static_cast<size_t>(stage);
            if (parameters.size() <= index)
            {
                parameters.resize(index + 1);
            }

            std::vector<Parameter<T>> &slot = parameters[index];
            for (Parameter<T> &parameter : slot)
            {
                if (parameter.name == key)
                {
                    parameter.value = value;
                    return;
                }
            }
            slot.push_back(Parameter<T>{key, value});
        }

        template <typename T>
        static const T *findParameter(const Parameters<T> &parameters, const std::string &key)
        {
            for (const std::vector<Parameter<T>> &slot : parameters)
            {
                for (const Parameter<T> &parameter : slot)
                {
                    if (parameter.name == key)
                    {
                        return &parameter.value;
                    }
                }
            }
            return nullptr;
        }
    };

    struct RenderEntity
    {
        glm::mat4 modelMatrix{1.0f};

        
        int meshIndex{-1};
        std::string materialReference;

        BoundingBox boundingBox;

        std::vector<uint32_t> children;
    };
}

namespace std {
	template <>
	struct hash<XrayEngine::TextureAssetInfo> {
		size_t operator()(const XrayEngine::TextureAssetInfo& key) const noexcept {
			size_t seed = std::hash<std::string>{}(key.path);
			const size_t colorSpaceHash = std::hash<uint32_t>{}(static_cast<uint32_t>(key.colorSpace));

			// boost-style hash_combine, keeps path and colorSpace both contributing
			seed ^= colorSpaceHash + static_cast<size_t>(0x9e3779b97f4a7c15ULL) + (seed << 6) + (seed >> 2);

			return seed;
		}
	};
}