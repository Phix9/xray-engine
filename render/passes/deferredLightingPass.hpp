#pragma once

#include "render/renderPass.hpp"

namespace XrayEngine
{
    struct DeferredLightingPassInitInfo : RenderPassInitInfo
    {
    };

    class DeferredLightingPass : public RenderPass
    {
        enum DeferredLightingAttachment : uint8_t
        {
            eDeferredLightingAttachmentGBufferA = 0,
            eDeferredLightingAttachmentGBufferB = 1,
            eDeferredLightingAttachmentGBufferC = 2,
            eDeferredLightingAttachmentColor = 3,
            eDeferredLightingAttachmentDepth = 4,
            eDeferredLightingAttachmentCount = 5,
        };

        enum DeferredLightingSubpass : uint8_t
        {
            eDeferredLightingSubpassGBuffer,
            eDeferredLightingSubpassDeferredLighting,
            eDeferredLightingSubpassCount,
        };

        enum RenderPipelineType : uint8_t
        {
            eRenderPipelineTypeMeshGBuffer,
            eRenderPipelineTypeDeferredLighting,
            eRenderPipelineTypeCount,
        };

        enum DescriptorSetLayoutType : uint8_t
        {
            eDescriptorSetLayoutPerFrame,
            eDescriptorSetLayoutDeferredLighting,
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
