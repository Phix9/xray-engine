#include "render/renderSystem.hpp"
#include "testMesh.hpp"

namespace XrayEngine
{
    RenderSystem::~RenderSystem() {}

    void RenderSystem::Initialize(const RenderSystemInitInfo &renderSystemInitInfo)
    {
        inputSystem = renderSystemInitInfo.inputSystem;

        VulkanRHIInitInfo vulkanRHIInitInfo;
        vulkanRHIInitInfo.window = renderSystemInitInfo.window;
        vulkanRHIInitInfo.windowWidth = renderSystemInitInfo.windowWidth;
        vulkanRHIInitInfo.windowHeight = renderSystemInitInfo.windowHeight;
        vulkanRHI = std::make_shared<VulkanRHI>();
        vulkanRHI->Initialize(vulkanRHIInitInfo);

        renderScene = std::make_shared<RenderScene>();
        renderScene->ambientLight = {glm::vec3{0.03f}};

        renderScene->directionLight = {
            glm::normalize(glm::vec3{-0.5f, -1.0f, -0.3f}),
            glm::vec3{1.0f, 0.96f, 0.9f}};

        PointLight warmLight;
        warmLight.position = glm::vec3{2.0f, 2.0f, 2.0f};
        warmLight.intensity = glm::vec3{20.0f, 15.0f, 10.0f};
        renderScene->pointLightList.lights.push_back(warmLight);

        PointLight coolLight;
        coolLight.position = glm::vec3{-2.0f, 1.5f, 2.0f};
        coolLight.intensity = glm::vec3{8.0f, 12.0f, 20.0f};
        renderScene->pointLightList.lights.push_back(coolLight);

        PointLight backLight;
        backLight.position = glm::vec3{0.0f, 2.5f, -2.5f};
        backLight.intensity = glm::vec3{15.0f, 15.0f, 15.0f};
        renderScene->pointLightList.lights.push_back(backLight);

        RenderCameraInitInfo renderCameraInitInfo;
        renderCameraInitInfo.inputSystem = inputSystem;
        renderCamera = std::make_shared<RenderCamera>();
        renderCamera->Initialize(renderCameraInitInfo);

        RenderResourceInitInfo renderResourceInitInfo;
        renderResourceInitInfo.vulkanRHI = vulkanRHI;
        renderResource = std::make_shared<RenderResource>();
        renderResource->Initialize(renderResourceInitInfo);

        ComputePipelineInitInfo computePipelineInitInfo;
        computePipelineInitInfo.vulkanRHI = vulkanRHI;
        computePipelineInitInfo.renderResource = renderResource;
        computePipeline = std::make_shared<ComputePipeline>();
        computePipeline->Initialize(&computePipelineInitInfo);

        DeferredLightingPassInitInfo deferredLightingPassInitInfo;
        deferredLightingPassInitInfo.vulkanRHI = vulkanRHI;
        deferredLightingPassInitInfo.renderResource = renderResource;
        deferredLightingPass = std::make_shared<DeferredLightingPass>();
        deferredLightingPass->Initialize(&deferredLightingPassInitInfo);

        ForwardLightingPassInitInfo forwardLightingPassInitInfo;
        forwardLightingPassInitInfo.vulkanRHI = vulkanRHI;
        forwardLightingPassInitInfo.renderResource = renderResource;
        forwardLightingPass = std::make_shared<ForwardLightingPass>();
        forwardLightingPass->Initialize(&forwardLightingPassInitInfo);

        TransparencyPassInitInfo transparencyPassInitInfo;
        transparencyPassInitInfo.vulkanRHI = vulkanRHI;
        transparencyPassInitInfo.renderResource = renderResource;
        transparencyPass = std::make_shared<TransparencyPass>();
        transparencyPass->Initialize(&transparencyPassInitInfo);

        ToneMappingPassInitInfo toneMappingPassInitInfo;
        toneMappingPassInitInfo.vulkanRHI = vulkanRHI;
        toneMappingPassInitInfo.renderResource = renderResource;
        toneMappingPass = std::make_shared<ToneMappingPass>();
        toneMappingPass->Initialize(&toneMappingPassInitInfo);

        FXAAPassInitInfo fxaaPassInitInfo;
        fxaaPassInitInfo.vulkanRHI = vulkanRHI;
        fxaaPassInitInfo.renderResource = renderResource;
        fxaaPass = std::make_shared<FXAAPass>();
        fxaaPass->Initialize(&fxaaPassInitInfo);

        PresentPassInitInfo presentPassInitInfo;
        presentPassInitInfo.vulkanRHI = vulkanRHI;
        presentPassInitInfo.renderResource = renderResource;
        presentPass = std::make_shared<PresentPass>();
        presentPass->Initialize(&presentPassInitInfo);

        renderResource->CreateModel("asset/models/blue_archivekasumizawa_miyu/scene.gltf");

        renderResource->CreateMaterial("asset/models/blue_archivekasumizawa_miyu/materials/LBS_Outline_Material.json");
        renderResource->CreateMaterial("asset/models/blue_archivekasumizawa_miyu/materials/Miyu_Head.json");
        renderResource->CreateMaterial("asset/models/blue_archivekasumizawa_miyu/materials/Miyu_Body.json");
        renderResource->CreateMaterial("asset/models/blue_archivekasumizawa_miyu/materials/Miyu_Cloth.json");
        renderResource->CreateMaterial("asset/models/blue_archivekasumizawa_miyu/materials/Miyu_Hair.json");
        renderResource->CreateMaterial("asset/models/blue_archivekasumizawa_miyu/materials/Miyu_Hair_LBS_Outline.json");
        renderResource->CreateMaterial("asset/models/blue_archivekasumizawa_miyu/materials/Miyu_Misc.json");
        renderResource->CreateMaterial("asset/models/blue_archivekasumizawa_miyu/materials/Miyu_Weapon.json");
        renderResource->CreateMaterial("asset/models/blue_archivekasumizawa_miyu/materials/Ground.json");

        GenerateRenderEntities(renderResource->renderEntities);

        renderResource->CreateRenderQueue();
    }
    
    void RenderSystem::Quit()
    {
        vulkanRHI->WaitIdle();

        renderResource->Quit();

        computePipeline->Quit();

        deferredLightingPass->Quit();
        forwardLightingPass->Quit();
        transparencyPass->Quit();
        toneMappingPass->Quit();
        fxaaPass->Quit();
        presentPass->Quit();

        vulkanRHI->Quit();
    }

    void RenderSystem::RenderTick()
    {
        renderCamera->Update();

        renderResource->UpdatePerFramebuffer(renderScene, renderCamera);
        vulkanRHI->PrepareBeforeRender();
        renderResource->ResetRingBufferOffset();
        renderResource->ResetRenderTarget();

        computePipeline->Compute();

        deferredLightingPass->Draw();
        forwardLightingPass->Draw();
        transparencyPass->Draw();
        toneMappingPass->Draw();
        fxaaPass->Draw();
        presentPass->Draw();

        vulkanRHI->SubmitRendering();
    }

    void RenderSystem::ProcessRenderData()
    {
        
    }
}