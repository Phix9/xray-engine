#pragma once

#include "render/renderPass.hpp"

namespace XrayEngine
{
    struct TransparencyPassInitInfo : RenderPassInitInfo
    {
    };

    class TransparencyPass : public RenderPass
    {
        enum TransparencyAttachment : uint8_t
        {
            eTransparencyAttachmentAccum = 0,
            eTransparencyAttachmentRevealage = 1,
            eTransparencyAttachmentColor = 2,
            eTransparencyAttachmentDepth = 3,
            eTransparencyAttachmentCount = 4,
        };

        enum TransparencySubpass : uint8_t
        {
            eTransparencySubpassAccumulation,
            eTransparencySubpassComposite,
            eTransparencySubpassCount,
        };

        enum RenderPipelineType : uint8_t
        {
            eRenderPipelineTypeComposite,
            eRenderPipelineTypeCount,
        };

        enum DescriptorSetLayoutType : uint8_t
        {
            eDescriptorSetLayoutPerFrame,
            eDescriptorSetLayoutComposite,
            eDescriptorSetLayoutCount,
        };

    public:
        void Initialize(const RenderPassInitInfo *initInfo) override final;
        void Quit();
        void Draw();

    private:
        void SetupRenderPass();
        void SetupPipelines();
        void SetupDescriptorSetLayout();
        void SetupSwapchainFramebuffers();
        void SetupDescriptorSet();
    };
}
