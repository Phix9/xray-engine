#pragma once

#include "render/renderPass.hpp"

namespace XrayEngine
{
    struct FXAAPassInitInfo : RenderPassInitInfo
    {
    };

    class FXAAPass : public RenderPass
    {
        enum RenderPipelineType : uint8_t
        {
            eRenderPipelineTypeFXAA,
            eRenderPipelineTypeCount,
        };

        enum DescriptorSetLayoutType : uint8_t
        {
            eDescriptorSetLayoutFXAA,
            eDescriptorSetLayoutCount,
        };

    public:
        void Initialize(const RenderPassInitInfo *initInfo) override final;
        void Quit();
        void Draw();

    private:
        void SetupRenderPass();
        void SetupPipelines();
        void SetupPostProcessFramebuffers();
        void SetupDescriptorSetLayout();
        void SetupDescriptorSet();
    };
}
