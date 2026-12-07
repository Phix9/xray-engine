#pragma once

#include "render/renderPass.hpp"

namespace XrayEngine
{
    struct ToneMappingPassInitInfo : RenderPassInitInfo
    {
    };

    class ToneMappingPass : public RenderPass
    {
        enum RenderPipelineType : uint8_t
        {
            eRenderPipelineTypeToneMapping,
            eRenderPipelineTypeCount,
        };

        enum DescriptorSetLayoutType : uint8_t
        {
            eDescriptorSetLayoutToneMapping,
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
