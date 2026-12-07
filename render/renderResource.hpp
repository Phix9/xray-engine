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
#include "render/renderHelper.hpp"

namespace XrayEngine
{
    enum GlobalDescriptorSetLayoutType : uint8_t
    {
        eGlobalDescriptorSetLayoutPerFrame,
        eGlobalDescriptorSetLayoutPBRMaterial,
        eGlobalDescriptorSetLayoutCount,
    };

    enum GlobalDescriptorSetType : uint8_t
    {
        eGlobalDescriptorSetPerFrame,
        eGlobalDescriptorSetCount,
    };

    enum RenderPassType : uint8_t
    {
        eRenderPassTypeUndefined,
        eRenderPassTypeDeferredLighting,
        eRenderPassTypeForwardLighting,
        eRenderPassTypeTransparency,
        eRenderPassTypeToneMapping,
        eRenderPassTypeFXAA,
        eRenderPassTypePresent,
        eRenderPassTypeCount,
    };

    enum RenderPassAttachment : uint8_t
    {
        eRenderPassAttachmentColorOdd,
        eRenderPassAttachmentColorEven,
        eRenderPassAttachmentGBufferA,
        eRenderPassAttachmentGBufferB,
        eRenderPassAttachmentGBufferC,
        eRenderPassAttachmentTransparencyAccum,
        eRenderPassAttachmentTransparencyRevealage,
        eRenderPassAttachmentCount,
    };

    enum RenderTarget : uint8_t
    {
        eRenderTargetOdd,
        eRenderTargetEven,
        eRenderTargetCount,
    };

    struct RenderResourceInitInfo
    {
        std::shared_ptr<VulkanRHI> vulkanRHI;
    };

    struct FramebufferAttachment
    {
        vk::Image image;
        vk::DeviceMemory memory;
        vk::ImageView imageView;
        vk::Format format;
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

        std::vector<TextureAssetInfo> textureReferences;
        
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

    struct ChromaticsResource
    {
        RHITexture colorLUT;
        vk::Sampler colorLUTSampler;
    };

    struct FXAAResource
    {
        vk::Sampler FXAASampler;
    };

    class RenderResource
    {
    public:
        uint32_t perFrameDynamicOffset;
        RenderTarget currentRenderTarget;

        std::shared_ptr<VulkanRHI> vulkanRHI;

        std::vector<RHIMesh> meshPool;
        std::unordered_map<std::string, RHIMaterial> materialPool;
        std::unordered_map<TextureAssetInfo, RHITexture> texturePool;
        std::unordered_map<std::string, MaterialLayout> materialLayouts;
        std::unordered_map<std::string, ShaderModule> shaderModules;

        std::vector<vk::RenderPass> renderPasses{eRenderPassTypeCount};
        std::vector<vk::DescriptorSet> globalDescriptorSets{eGlobalDescriptorSetCount};
        std::vector<vk::DescriptorSetLayout> globalDescriptorSetLayouts{eGlobalDescriptorSetLayoutCount};

        std::vector<FramebufferAttachment> framebufferAttachments;

        std::vector<uint32_t> renderObjects;
        std::vector<RenderEntity> renderEntities;

        std::vector<std::vector<uint32_t>> renderQueue{ePassCount};

        std::vector<RHITexture> defalutTexture;

        vk::Sampler sampler;

        ChromaticsResource chromaticsResource;
        FXAAResource fxaaResource;

        Storage storage;

        MeshPerFrameStorageBufferObject meshPerFrameStorageBufferObject;

        void Initialize(RenderResourceInitInfo initInfo);
        void Quit();
        void CreateModel(std::string filePath);
        void CreateMaterial(std::string filePath);
        void CreateRenderQueue();
        void ResetRingBufferOffset();
        void ResetRenderTarget();
        void SwapRenderTarget();
        void UpdatePerFramebuffer(std::shared_ptr<RenderScene> renderScene, std::shared_ptr<RenderCamera> camera);
        void TransitionImageLayout(vk::Image image, vk::ImageLayout oldLayout, vk::ImageLayout newLayout);

        RHIMesh CreateRHIMesh(const MeshData &meshData);
        RHITexture CreateRHITexture(const TextureData &textureData);
        RHIMaterial CreateRHIMaterial(const MaterialData &materialData);

    private:
        void CreateStorageBuffer();
        void CreateFrameBufferAttachments();
        void CreateChromaticsResource();
        void CreateFXAAResource();

        MaterialLayout CreateDeferredLightingMaterialLayout(const MaterialData& materialData);
        MaterialLayout CreateForwardLightingMaterialLayout(const MaterialData& materialData);
        MaterialLayout CreateTransparencyMaterialLayout(const MaterialData& materialData);

        void SetupGlobalDescriptorSet();
        void SetupGlobalDescriptorSetLayout();
    };
}