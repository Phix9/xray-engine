#pragma once

#include <vulkan/vulkan.hpp>

#include "render/renderPass.hpp"
#include "render/renderResource.hpp"
#include "render/compute/chromatics/ACESTransform.hpp"

namespace XrayEngine
{
    struct ACESPipelineInitInfo
    {
        std::shared_ptr<VulkanRHI> vulkanRHI;
        std::shared_ptr<RenderResource> renderResource;
    };

    class ACESPipeline
    {
        struct OutputTransformParamsObject
        {
            glm::vec4 LIMIT_RGB_TO_XYZ[3];
            glm::vec4 LIMIT_XYZ_TO_RGB[3];
            float peakLuminance;
        };

    public:
        void Initialize(const ACESPipelineInitInfo *initInfo);
        void Quit();
        
        void Dispatch();
        
    private:
        static constexpr float peakLuminance = 100.0f;
        static constexpr float hueLimit = 360.0f;
        static constexpr uint32_t tableSize = 360;
        static constexpr uint32_t paddedTableSize = tableSize + 2;
        static constexpr uint32_t cuspCornerCount = 6;
        static constexpr uint32_t paddedCuspCornerCount = cuspCornerCount + 2;
        static constexpr uint32_t maxSortedCornerCount = cuspCornerCount * 2;
        static constexpr uint32_t baseIndex = 1;
        
        bool LUTInitialize = false;

        // Side length of the 3D colour lookup table the compute shader fills.
        static constexpr uint32_t lutSize = 32;

        // Must match local_size_x/y/z of the baking compute shader.
        static constexpr uint32_t lutWorkgroupSize = 8;

        vk::Pipeline pipeline;
        vk::PipelineLayout pipelineLayout;
        vk::DescriptorSetLayout descriptorSetLayout;
        vk::DescriptorSet descriptorSet;

        // The transform parameters are constant, so they get their own buffer
        // instead of a slot in the per frame ring buffer.
        vk::Buffer outputTransformParamsBuffer;
        vk::DeviceMemory outputTransformParamsBufferMemory;

        std::shared_ptr<VulkanRHI> vulkanRHI;
        std::shared_ptr<RenderResource> renderResource;

        OutputTransformParamsObject outputTransformParamsObject;

        RHITexture reachMTable;
        RHITexture gamutCuspTable;
        RHITexture upperHullGammaTable;

        void SetupPipeline();
        void SetupDescriptorSetLayout();
        void SetupDescriptorSet();

        void MakeOutputTransformParams();
        void MakeReachMTable(const glm::vec3 &XYZ_w, float limitJMax);
        void MakeUniformHueGamutTable(const glm::vec3 &XYZ_wReach, const glm::vec3 &XYZ_wLimit, float limitJMax, std::vector<glm::vec3> &gamutCuspTableData);
        void MakeUpperHullGammaTable(const glm::vec3 &XYZ_wLimit, float limitJMax, std::vector<glm::vec3> &gamutCuspTableData);
    };
}
