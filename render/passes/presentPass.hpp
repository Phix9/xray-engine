#pragma once

#include "render/renderPass.hpp"

namespace XrayEngine
{
    struct PresentPassInitInfo : RenderPassInitInfo
    {
    };

    class PresentPass : public RenderPass
    {
        enum RenderPipelineType : uint8_t
        {
            eRenderPipelineTypePresent,
            eRenderPipelineTypeCount,
        };

        enum DescriptorSetLayoutType : uint8_t
        {
            eDescriptorSetLayoutPresent,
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
