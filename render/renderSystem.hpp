#pragma once

#include <memory>
#include <vulkan/vulkan.hpp>

#include "input/inputSystem.hpp"
#include "render/interface/vulkanRHI.hpp"
#include "render/renderResource.hpp"
#include "render/renderScene.hpp"
#include "render/renderCamera.hpp"
#include "render/renderPass.hpp"
#include "render/compute/ComputePipeline.hpp"
#include "render/passes/deferredLightingPass.hpp"
#include "render/passes/forwardLightingPass.hpp"
#include "render/passes/transparencyPass.hpp"
#include "render/passes/toneMappingPass.hpp"
#include "render/passes/fxaaPass.hpp"
#include "render/passes/presentPass.hpp"

namespace XrayEngine
{
    struct RenderSystemInitInfo
    {
        std::shared_ptr<InputSystem> inputSystem;
        GLFWwindow *window;
        float windowWidth;
        float windowHeight;
    };

    class RenderSystem
    {
    public:
        RenderSystem() = default;
        ~RenderSystem();

        void Initialize(const RenderSystemInitInfo& renderSystemInitInfo);
        void Quit();

        void RenderTick();

    private:
        std::shared_ptr<InputSystem> inputSystem;

        std::shared_ptr<VulkanRHI> vulkanRHI;
        std::shared_ptr<RenderScene> renderScene;
        std::shared_ptr<RenderCamera> renderCamera;
        std::shared_ptr<RenderResource> renderResource;
        std::shared_ptr<ComputePipeline> computePipeline;
        std::shared_ptr<DeferredLightingPass> deferredLightingPass;
        std::shared_ptr<ForwardLightingPass> forwardLightingPass;
        std::shared_ptr<TransparencyPass> transparencyPass;
        std::shared_ptr<ToneMappingPass> toneMappingPass;
        std::shared_ptr<FXAAPass> fxaaPass;
        std::shared_ptr<PresentPass> presentPass;

        void ProcessRenderData();
    };
}