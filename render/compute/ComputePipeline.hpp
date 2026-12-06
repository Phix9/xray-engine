#pragma once

#include <vulkan/vulkan.hpp>
#include "render/interface/vulkanRHI.hpp"
#include "render/compute/chromatics/ACESPipeline.hpp"

namespace XrayEngine
{
    struct ComputePipelineInitInfo
    {
        std::shared_ptr<VulkanRHI> vulkanRHI;
        std::shared_ptr<RenderResource> renderResource;
    };

    class ComputePipeline
    {
    public:
        void Initialize(const ComputePipelineInitInfo *initInfo);
        void Quit();

        void Compute();

    private:
        std::shared_ptr<VulkanRHI> vulkanRHI;
        std::shared_ptr<ACESPipeline> acesPipeline;
    };
}