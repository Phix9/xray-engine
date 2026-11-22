#pragma once

#include <unordered_map>
#include <vulkan/vulkan.hpp>
#include <tiny_obj_loader.h>
#include <glm/glm.hpp>

#include "resource/assetLoader.hpp"
#include "resource/shaderModule.hpp"
#include "render/interface/vulkanRHI.hpp"
#include "render/renderData.hpp"
#include "render/renderScene.hpp"
#include "render/renderCamera.hpp"

namespace XrayEngine
{
    enum GlobalDescriptorSetLayoutType : uint8_t
    {
        eGlobalDescriptorSetLayoutPerFrame,
        eGlobalDescriptorSetLayoutPBRMaterial,
        eGlobalDescriptorSetLayoutCount,
    };

    enum RenderPassType : uint8_t
    {
        eRenderPassTypeMainCamera,
        eRenderPassTypeCount,
    };

    struct RenderResourceInitInfo
    {
        std::shared_ptr<VulkanRHI> vulkanRHI;
    };

    struct RHIMesh
    {
        uint32_t vertexCount{0};
        uint32_t indexCount{0};

        vk::Buffer vertexBuffer;
        vk::DeviceMemory vertexBufferMemory;

        vk::Buffer indexBuffer;
        vk::DeviceMemory indexBufferMemory;
    };

    struct RHITexture
    {
        vk::Image image;
        vk::ImageView imageView;
        vk::DeviceMemory memory;
    };

    struct MaterialLayout
    {
        Pass pass;
        vk::Pipeline pipeline;
        vk::PipelineLayout pipelineLayout;
        vk::DescriptorSetLayout descriptorSetLayout;
    };

    struct RHIMaterial 
    {
        MaterialLayout& materialLayout;

        std::vector<std::string> textureReferences;
        
        vk::Buffer materialUniformBuffer;
        vk::DeviceMemory materialUniformBufferMemory;

        vk::DescriptorSet descriptorSet;

        RHIMaterial(MaterialLayout& layout) : materialLayout(layout) {}
    };

    struct Storage
    {
        uint32_t minUniformBufferOffsetAlignment;
        uint32_t minStorageBufferOffsetAlignment;
        uint32_t maxStorageBufferRange;

        std::vector<uint32_t> ringBufferBegins;
        std::vector<uint32_t> ringBufferEnds;
        std::vector<uint32_t> ringBufferSizes;

        vk::Buffer ringBuffer;
        vk::DeviceMemory ringBufferMemory;

        void* mappedMemory;
    };

    struct DirectionalLightObject
    {
        glm::vec3 direcion;
        float direction_padding;
        glm::vec3 color;
        float color_padding;
    };

    struct PointLightObject
    {
        glm::vec3 position;
        float radius;
        glm::vec3 intensity;
        float intensity_padding;
    };

    struct MeshPerFrameStorageBufferObject
    {
        glm::mat4 projectViewMatrix;
        glm::mat4 inverseProjectViewMatrix;
        glm::vec3 cameraPosition;
        float cameraPosition_padding{0.0f};
        glm::vec3 ambientLight;
        float ambientLight_padding{0.0f};
        uint32_t pointLightCount;
        uint32_t pointLightCount_padding1;
        uint32_t pointLightCount_padding2;
        uint32_t pointLightCount_padding3;
        PointLightObject pointLights[16];
        DirectionalLightObject directionalLight;
    };

    struct MaterialUniformBufferObject
    {
        std::vector<float> uniforms;
    };

    class RenderResource
    {
    public:
        std::shared_ptr<VulkanRHI> vulkanRHI;

        std::vector<RHIMesh> meshPool;
        std::unordered_map<std::string, RHIMaterial> materialPool;
        std::unordered_map<std::string, RHITexture> texturePool;
        std::unordered_map<std::string, MaterialLayout> materialLayouts;
        std::unordered_map<std::string, ShaderModule> shaderModules;
        
        std::vector<vk::RenderPass> renderPasses{eRenderPassTypeCount};
        std::vector<vk::DescriptorSetLayout> globalDescriptorSetLayouts{eGlobalDescriptorSetLayoutCount};
        
        std::vector<uint32_t> renderObjects;
        std::vector<RenderEntity> renderEntities;

        std::vector<std::vector<uint32_t>> renderQueue{ePassCount};

        std::vector<RHITexture> defalutTexture;

        vk::Sampler sampler;

        Storage storage;

        MeshPerFrameStorageBufferObject meshPerFrameStorageBufferObject;

        void Initialize(RenderResourceInitInfo initInfo);
        void Quit();
        void CreateModel(std::string filePath);
        void CreateMaterial(std::string filePath);
        void CreateStorageBuffer();
        void CreateRenderQueue();
        void ResetRingBufferOffset();
        void UpdatePerFramebuffer(std::shared_ptr<RenderScene> renderScene, std::shared_ptr<RenderCamera> camera);
        void TransitionImageLayout(vk::Image image, vk::ImageLayout oldLayout, vk::ImageLayout newLayout);

    private:
        RHIMesh CreateRHIMesh(const MeshData &meshData);
        RHITexture CreateRHITexture(const TextureData &textureData);
        RHIMaterial CreateRHIMaterial(const MaterialData &materialData);
        MaterialLayout CreateMaterialLayout(const MaterialData &materialData);

        void SetupGlobalDescriptorSetLayout();
    };
}