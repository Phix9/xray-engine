#pragma once

#include "render/renderPass.hpp"

namespace XrayEngine
{
    struct ForwardLightingPassInitInfo : RenderPassInitInfo
    {
    };

    class ForwardLightingPass : public RenderPass
    {
        enum DescriptorSetLayoutType : uint8_t
        {
            eDescriptorSetLayoutPerFrame,
            eDescriptorSetLayoutCount,
        };

    public:
        void Initialize(const RenderPassInitInfo *initInfo) override final;
        void Quit();
        void Draw();

    private:
        void SetupRenderPass();
        void SetupSwapchainFramebuffers();
        void SetupDescriptorSet();
    };
}
