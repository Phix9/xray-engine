#pragma once

#include "render/renderPass.hpp"

namespace XrayEngine
{
    struct EmptyPostProcessPassInitInfo : RenderPassInitInfo
    {
    };

    class EmptyPostProcessPass : public RenderPass
    {   
        enum RenderPipelineType : uint8_t
        {
            eRenderPipelineTypeEmptyPostProcess,
            eRenderPipelineTypeCount,
        };

        enum DescriptorSetLayoutType : uint8_t
        {
            eDescriptorSetLayoutEmptyPostProcess,
            eDescriptorSetLayoutCount,
        };

    public:
        void Initialize(const RenderPassInitInfo *initInfo) override final;
        void Quit();
        void Draw();

    private:
        void SetupRenderPass();
        void SetupPipelines();
        void SetupSwapchainFramebuffers();
        void SetupDescriptorSetLayout();
        void SetupDescriptorSet();
    };
}
