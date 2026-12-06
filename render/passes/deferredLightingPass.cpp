#include "render/passes/deferredLightingPass.hpp"

#include <mesh_vert.hpp>
#include <mesh_gbuffer_frag.hpp>
#include <fullscreen_triangle_vert.hpp>
#include <deferred_lighting_frag.hpp>

namespace XrayEngine
{

    void DeferredLightingPass::Initialize(const RenderPassInitInfo *initInfo)
    {
        RenderPass::Initialize(initInfo);

        SetupDescriptorSetLayout();
        SetupRenderPass();
        SetupPipelines();
        SetupSwapchainFramebuffers();
        SetupDescriptorSet();
    }

    void DeferredLightingPass::Quit()
    {
        for (const vk::DescriptorSetLayout &layout : descriptorSetLayouts)
        {
            vulkanRHI->DestroyDescriptorSetLayout(layout);
        }

        for (const RenderPipeline &renderPipeline : renderPipelines)
        {
            vulkanRHI->DestroyPipelineLayout(renderPipeline.layout);
            vulkanRHI->DestroyPipeline(renderPipeline.pipeline);
        }

        for (const vk::Framebuffer &framebuffer : swapchainFramebuffers)
        {
            vulkanRHI->DestroyFramebuffer(framebuffer);
        }

        vulkanRHI->DestroyRenderPass(renderResource->renderPasses[eRenderPassTypeDeferredLighting]);
    }

    void DeferredLightingPass::SetupRenderPass()
    {
        // Attachment Description
        std::vector<vk::AttachmentDescription> attachmentDescriptions(eDeferredLightingAttachmentCount);

        vk::AttachmentDescription &gBufferNormalAttachmentDescription = attachmentDescriptions[eDeferredLightingAttachmentGBufferA];
        gBufferNormalAttachmentDescription.setFormat(renderResource->framebufferAttachments[eRenderPassAttachmentGBufferA].format)
            .setSamples(vk::SampleCountFlagBits::e1)
            .setInitialLayout(vk::ImageLayout::eUndefined)
            .setFinalLayout(vk::ImageLayout::eShaderReadOnlyOptimal)
            .setLoadOp(vk::AttachmentLoadOp::eClear)
            .setStoreOp(vk::AttachmentStoreOp::eStore)
            .setStencilLoadOp(vk::AttachmentLoadOp::eDontCare)
            .setStencilStoreOp(vk::AttachmentStoreOp::eDontCare);

        vk::AttachmentDescription &gBufferMetallicRoughnessSpecluarAttachmentDescription = attachmentDescriptions[eDeferredLightingAttachmentGBufferB];
        gBufferMetallicRoughnessSpecluarAttachmentDescription.setFormat(renderResource->framebufferAttachments[eRenderPassAttachmentGBufferB].format)
            .setSamples(vk::SampleCountFlagBits::e1)
            .setInitialLayout(vk::ImageLayout::eUndefined)
            .setFinalLayout(vk::ImageLayout::eShaderReadOnlyOptimal)
            .setLoadOp(vk::AttachmentLoadOp::eClear)
            .setStoreOp(vk::AttachmentStoreOp::eStore)
            .setStencilLoadOp(vk::AttachmentLoadOp::eDontCare)
            .setStencilStoreOp(vk::AttachmentStoreOp::eDontCare);

        vk::AttachmentDescription &gBufferAlbedoAttachmentDescription = attachmentDescriptions[eDeferredLightingAttachmentGBufferC];
        gBufferAlbedoAttachmentDescription.setFormat(renderResource->framebufferAttachments[eRenderPassAttachmentGBufferC].format)
            .setSamples(vk::SampleCountFlagBits::e1)
            .setInitialLayout(vk::ImageLayout::eUndefined)
            .setFinalLayout(vk::ImageLayout::eShaderReadOnlyOptimal)
            .setLoadOp(vk::AttachmentLoadOp::eClear)
            .setStoreOp(vk::AttachmentStoreOp::eStore)
            .setStencilLoadOp(vk::AttachmentLoadOp::eDontCare)
            .setStencilStoreOp(vk::AttachmentStoreOp::eDontCare);

        vk::AttachmentDescription &colorAttachmentDescription = attachmentDescriptions[eDeferredLightingAttachmentColor];
        colorAttachmentDescription.setFormat(renderResource->framebufferAttachments[eRenderPassAttachmentColor].format)
            .setSamples(vk::SampleCountFlagBits::e1)
            .setInitialLayout(vk::ImageLayout::eUndefined)
            .setFinalLayout(vk::ImageLayout::eColorAttachmentOptimal)
            .setLoadOp(vk::AttachmentLoadOp::eClear)
            .setStoreOp(vk::AttachmentStoreOp::eStore)
            .setStencilLoadOp(vk::AttachmentLoadOp::eDontCare)
            .setStencilStoreOp(vk::AttachmentStoreOp::eDontCare);

        vk::AttachmentDescription &depthAttachmentDescription = attachmentDescriptions[eDeferredLightingAttachmentDepth];
        depthAttachmentDescription.setFormat(vulkanRHI->GetDepthImageInfo().format)
            .setSamples(vk::SampleCountFlagBits::e1)
            .setInitialLayout(vk::ImageLayout::eUndefined)
            .setFinalLayout(vk::ImageLayout::eDepthStencilAttachmentOptimal)
            .setLoadOp(vk::AttachmentLoadOp::eClear)
            .setStoreOp(vk::AttachmentStoreOp::eStore)
            .setStencilLoadOp(vk::AttachmentLoadOp::eDontCare)
            .setStencilStoreOp(vk::AttachmentStoreOp::eDontCare);

        // Subpass
        std::vector<vk::SubpassDescription> subpasses(eDeferredLightingSubpassCount);

        std::vector<vk::AttachmentReference> GBufferSubpassColorAttachmentReferences(3);
        GBufferSubpassColorAttachmentReferences[0].setAttachment(eDeferredLightingAttachmentGBufferA).setLayout(vk::ImageLayout::eColorAttachmentOptimal);
        GBufferSubpassColorAttachmentReferences[1].setAttachment(eDeferredLightingAttachmentGBufferB).setLayout(vk::ImageLayout::eColorAttachmentOptimal);
        GBufferSubpassColorAttachmentReferences[2].setAttachment(eDeferredLightingAttachmentGBufferC).setLayout(vk::ImageLayout::eColorAttachmentOptimal);

        vk::AttachmentReference GBufferPassDepthAttachmentReference;
        GBufferPassDepthAttachmentReference.setAttachment(eDeferredLightingAttachmentDepth)
            .setLayout(vk::ImageLayout::eDepthStencilAttachmentOptimal);

        vk::SubpassDescription &GBufferSubpass = subpasses[eDeferredLightingSubpassGBuffer];
        GBufferSubpass.setPipelineBindPoint(vk::PipelineBindPoint::eGraphics)
            .setColorAttachments(GBufferSubpassColorAttachmentReferences)
            .setPDepthStencilAttachment(&GBufferPassDepthAttachmentReference);

        std::vector<vk::AttachmentReference> deferredLightingInputAttachmentReferences(4);
        deferredLightingInputAttachmentReferences[0].setAttachment(eDeferredLightingAttachmentGBufferA).setLayout(vk::ImageLayout::eShaderReadOnlyOptimal);
        deferredLightingInputAttachmentReferences[1].setAttachment(eDeferredLightingAttachmentGBufferB).setLayout(vk::ImageLayout::eShaderReadOnlyOptimal);
        deferredLightingInputAttachmentReferences[2].setAttachment(eDeferredLightingAttachmentGBufferC).setLayout(vk::ImageLayout::eShaderReadOnlyOptimal);
        deferredLightingInputAttachmentReferences[3].setAttachment(eDeferredLightingAttachmentDepth).setLayout(vk::ImageLayout::eShaderReadOnlyOptimal);

        vk::AttachmentReference deferredLightingColorAttachmentReference;
        deferredLightingColorAttachmentReference.setAttachment(eDeferredLightingAttachmentColor)
            .setLayout(vk::ImageLayout::eColorAttachmentOptimal);

        vk::SubpassDescription &deferredLightingSubpass = subpasses[eDeferredLightingSubpassDeferredLighting];
        deferredLightingSubpass.setPipelineBindPoint(vk::PipelineBindPoint::eGraphics)
            .setInputAttachments(deferredLightingInputAttachmentReferences)
            .setColorAttachments(deferredLightingColorAttachmentReference);

        // Dependencies
        std::vector<vk::SubpassDependency> dependencies(4);

        vk::SubpassDependency &GBufferDependOnExternal = dependencies[0];
        GBufferDependOnExternal.setSrcSubpass(VK_SUBPASS_EXTERNAL)
            .setDstSubpass(eDeferredLightingSubpassGBuffer)
            .setSrcStageMask(vk::PipelineStageFlagBits::eColorAttachmentOutput | vk::PipelineStageFlagBits::eLateFragmentTests)
            .setDstStageMask(vk::PipelineStageFlagBits::eColorAttachmentOutput | vk::PipelineStageFlagBits::eEarlyFragmentTests)
            .setSrcAccessMask(vk::AccessFlagBits::eColorAttachmentWrite | vk::AccessFlagBits::eDepthStencilAttachmentWrite)
            .setDstAccessMask(vk::AccessFlagBits::eColorAttachmentWrite | vk::AccessFlagBits::eDepthStencilAttachmentWrite);

        vk::SubpassDependency &deferredLightingDependOnGBufferPass = dependencies[1];
        deferredLightingDependOnGBufferPass.setSrcSubpass(eDeferredLightingSubpassGBuffer)
            .setDstSubpass(eDeferredLightingSubpassDeferredLighting)
            .setSrcStageMask(vk::PipelineStageFlagBits::eColorAttachmentOutput | vk::PipelineStageFlagBits::eLateFragmentTests)
            .setDstStageMask(vk::PipelineStageFlagBits::eFragmentShader)
            .setSrcAccessMask(vk::AccessFlagBits::eColorAttachmentWrite | vk::AccessFlagBits::eDepthStencilAttachmentWrite)
            .setDstAccessMask(vk::AccessFlagBits::eInputAttachmentRead);

        vk::SubpassDependency &forwardLightingDependOnDeferredLighting = dependencies[2];
        forwardLightingDependOnDeferredLighting.setSrcSubpass(eDeferredLightingSubpassDeferredLighting)
            .setDstSubpass(VK_SUBPASS_EXTERNAL)
            .setSrcStageMask(vk::PipelineStageFlagBits::eColorAttachmentOutput)
            .setDstStageMask(vk::PipelineStageFlagBits::eColorAttachmentOutput)
            .setSrcAccessMask(vk::AccessFlagBits::eColorAttachmentWrite)
            .setDstAccessMask(vk::AccessFlagBits::eColorAttachmentRead | vk::AccessFlagBits::eColorAttachmentWrite);

        vk::SubpassDependency &forwardLightingDependOnDepth = dependencies[3];
        forwardLightingDependOnDepth.setSrcSubpass(eDeferredLightingSubpassGBuffer)
            .setDstSubpass(VK_SUBPASS_EXTERNAL)
            .setSrcStageMask(vk::PipelineStageFlagBits::eLateFragmentTests)
            .setDstStageMask(vk::PipelineStageFlagBits::eEarlyFragmentTests | vk::PipelineStageFlagBits::eLateFragmentTests)
            .setSrcAccessMask(vk::AccessFlagBits::eDepthStencilAttachmentWrite)
            .setDstAccessMask(vk::AccessFlagBits::eDepthStencilAttachmentRead | vk::AccessFlagBits::eDepthStencilAttachmentWrite);

        // RenderPass
        vk::RenderPassCreateInfo createInfo;
        createInfo.setAttachments(attachmentDescriptions)
            .setSubpasses(subpasses)
            .setDependencies(dependencies);

        renderResource->renderPasses[eRenderPassTypeDeferredLighting] = vulkanRHI->CreateRenderPass(createInfo);
    }

    void DeferredLightingPass::SetupPipelines()
    {
        renderPipelines.resize(eRenderPipelineTypeCount);

        // mesh gbuffer
        {
            vk::ShaderModule vertShader = vulkanRHI->CreateShaderModule(MESH_VERT);
            vk::ShaderModule fragShader = vulkanRHI->CreateShaderModule(MESH_GBUFFER_FRAG);

            // layout
            vk::PipelineLayoutCreateInfo layoutCreateInfo;
            std::vector<vk::DescriptorSetLayout> pipelineDescriptorSetLayouts = {renderResource->globalDescriptorSetLayouts[eGlobalDescriptorSetLayoutPerFrame],
                                                                                 renderResource->globalDescriptorSetLayouts[eGlobalDescriptorSetLayoutPBRMaterial]};
            layoutCreateInfo.setSetLayouts(pipelineDescriptorSetLayouts);
            renderPipelines[eRenderPipelineTypeMeshGBuffer].layout = vulkanRHI->CreatePipelineLayout(layoutCreateInfo);

            // shader
            vk::PipelineShaderStageCreateInfo vertShaderStageCreateInfo;
            vertShaderStageCreateInfo.setStage(vk::ShaderStageFlagBits::eVertex)
                .setModule(vertShader)
                .setPName("main");
            vk::PipelineShaderStageCreateInfo fragShaderStageCreateIngo;
            fragShaderStageCreateIngo.setStage(vk::ShaderStageFlagBits::eFragment)
                .setModule(fragShader)
                .setPName("main");
            std::vector<vk::PipelineShaderStageCreateInfo> shaderStages{vertShaderStageCreateInfo, fragShaderStageCreateIngo};

            // vertex input
            vk::PipelineVertexInputStateCreateInfo vertexInputStateCreateInfo;
            std::vector<vk::VertexInputAttributeDescription> attributeDescription = MeshVertex::GetAttributeDescriptions();
            std::vector<vk::VertexInputBindingDescription> bindingDescriptions = MeshVertex::GetBindingDescriptions();
            vertexInputStateCreateInfo.setVertexAttributeDescriptions(attributeDescription)
                .setVertexBindingDescriptions(bindingDescriptions);

            // input assembly
            vk::PipelineInputAssemblyStateCreateInfo inputAssemblyStateCreateInfo;
            inputAssemblyStateCreateInfo.setPrimitiveRestartEnable(false)
                .setTopology(vk::PrimitiveTopology::eTriangleList);

            // viewport
            vk::PipelineViewportStateCreateInfo viewportStateCreateInfo;
            vk::Viewport viewport = vulkanRHI->GetSwapchainInfo().viewport;
            vk::Rect2D scissor = vulkanRHI->GetSwapchainInfo().scissor;
            viewportStateCreateInfo.setViewports(viewport)
                .setScissors(scissor);

            // rasterization
            vk::PipelineRasterizationStateCreateInfo rasterizationStateCreateInfo;
            rasterizationStateCreateInfo.setRasterizerDiscardEnable(false)
                .setCullMode(vk::CullModeFlagBits::eBack)
                .setFrontFace(vk::FrontFace::eCounterClockwise)
                .setPolygonMode(vk::PolygonMode::eFill)
                .setLineWidth(1.0f);

            // multisample
            vk::PipelineMultisampleStateCreateInfo multisampleStateCreateInfo;
            multisampleStateCreateInfo.setSampleShadingEnable(false)
                .setRasterizationSamples(vk::SampleCountFlagBits::e1);

            // color blending
            std::vector<vk::PipelineColorBlendAttachmentState> colorBlendAttachmentStates(3);
            colorBlendAttachmentStates[0].setBlendEnable(false).setColorWriteMask(vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG |
                                                                                  vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA);
            colorBlendAttachmentStates[1].setBlendEnable(false).setColorWriteMask(vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG |
                                                                                  vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA);
            colorBlendAttachmentStates[2].setBlendEnable(false).setColorWriteMask(vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG |
                                                                                  vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA);

            vk::PipelineColorBlendStateCreateInfo colorBlendCreateInfo;
            colorBlendCreateInfo.setLogicOpEnable(false)
                .setAttachments(colorBlendAttachmentStates);

            // depth and stencil test
            vk::PipelineDepthStencilStateCreateInfo depthStencilStateCreateInfo;
            depthStencilStateCreateInfo.setDepthTestEnable(true)
                .setDepthWriteEnable(true)
                .setDepthCompareOp(vk::CompareOp::eLess)
                .setDepthBoundsTestEnable(false)
                .setStencilTestEnable(false);

            // dynamic state
            std::vector<vk::DynamicState> dynamicStates{vk::DynamicState::eViewport, vk::DynamicState::eScissor};
            vk::PipelineDynamicStateCreateInfo dynamicStateCreateInfo;
            dynamicStateCreateInfo.setDynamicStates(dynamicStates);

            vk::GraphicsPipelineCreateInfo createInfo;
            createInfo.setPVertexInputState(&vertexInputStateCreateInfo)
                .setPInputAssemblyState(&inputAssemblyStateCreateInfo)
                .setStages(shaderStages)
                .setPViewportState(&viewportStateCreateInfo)
                .setPRasterizationState(&rasterizationStateCreateInfo)
                .setPMultisampleState(&multisampleStateCreateInfo)
                .setPColorBlendState(&colorBlendCreateInfo)
                .setPDepthStencilState(&depthStencilStateCreateInfo)
                .setPDynamicState(&dynamicStateCreateInfo)
                .setRenderPass(renderResource->renderPasses[eRenderPassTypeDeferredLighting])
                .setSubpass(eDeferredLightingSubpassGBuffer)
                .setLayout(renderPipelines[eRenderPipelineTypeMeshGBuffer].layout);

            renderPipelines[eRenderPipelineTypeMeshGBuffer].pipeline = vulkanRHI->CreateGraphicsPipeline(createInfo);

            vulkanRHI->DestroyShaderModule(vertShader);
            vulkanRHI->DestroyShaderModule(fragShader);
        }

        // deferred lighting
        {
            vk::ShaderModule vertShader = vulkanRHI->CreateShaderModule(FULLSCREEN_TRIANGLE_VERT);
            vk::ShaderModule fragShader = vulkanRHI->CreateShaderModule(DEFERRED_LIGHTING_FRAG);

            // layout
            vk::PipelineLayoutCreateInfo layoutCreateInfo;
            std::vector<vk::DescriptorSetLayout> pipelineDescriptorSetLayouts = {renderResource->globalDescriptorSetLayouts[eGlobalDescriptorSetLayoutPerFrame],
                                                                                 descriptorSetLayouts[eDescriptorSetLayoutDeferredLighting]};
            layoutCreateInfo.setSetLayouts(pipelineDescriptorSetLayouts);
            renderPipelines[eRenderPipelineTypeDeferredLighting].layout = vulkanRHI->CreatePipelineLayout(layoutCreateInfo);

            // shader
            vk::PipelineShaderStageCreateInfo vertShaderStageCreateInfo;
            vertShaderStageCreateInfo.setStage(vk::ShaderStageFlagBits::eVertex)
                .setModule(vertShader)
                .setPName("main");
            vk::PipelineShaderStageCreateInfo fragShaderStageCreateIngo;
            fragShaderStageCreateIngo.setStage(vk::ShaderStageFlagBits::eFragment)
                .setModule(fragShader)
                .setPName("main");
            std::vector<vk::PipelineShaderStageCreateInfo> shaderStages{vertShaderStageCreateInfo, fragShaderStageCreateIngo};

            // vertex input
            vk::PipelineVertexInputStateCreateInfo vertexInputStateCreateInfo;

            // input assembly
            vk::PipelineInputAssemblyStateCreateInfo inputAssemblyStateCreateInfo;
            inputAssemblyStateCreateInfo.setPrimitiveRestartEnable(false)
                .setTopology(vk::PrimitiveTopology::eTriangleList);

            // viewport
            vk::PipelineViewportStateCreateInfo viewportStateCreateInfo;
            vk::Viewport viewport = vulkanRHI->GetSwapchainInfo().viewport;
            vk::Rect2D scissor = vulkanRHI->GetSwapchainInfo().scissor;
            viewportStateCreateInfo.setViewports(viewport)
                .setScissors(scissor);

            // rasterization
            vk::PipelineRasterizationStateCreateInfo rasterizationStateCreateInfo;
            rasterizationStateCreateInfo.setRasterizerDiscardEnable(false)
                .setCullMode(vk::CullModeFlagBits::eBack)
                .setFrontFace(vk::FrontFace::eCounterClockwise)
                .setPolygonMode(vk::PolygonMode::eFill)
                .setLineWidth(1.0f);

            // multisample
            vk::PipelineMultisampleStateCreateInfo multisampleStateCreateInfo;
            multisampleStateCreateInfo.setSampleShadingEnable(false)
                .setRasterizationSamples(vk::SampleCountFlagBits::e1);

            // color blending
            vk::PipelineColorBlendAttachmentState colorBlendAttachmentState;
            colorBlendAttachmentState.setBlendEnable(false)
                .setColorWriteMask(vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG |
                                   vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA);

            vk::PipelineColorBlendStateCreateInfo colorBlendCreateInfo;
            colorBlendCreateInfo.setLogicOpEnable(false)
                .setAttachments(colorBlendAttachmentState);

            // depth and stencil test
            vk::PipelineDepthStencilStateCreateInfo depthStencilStateCreateInfo;
            depthStencilStateCreateInfo.setDepthTestEnable(false)
                .setDepthWriteEnable(false)
                .setDepthCompareOp(vk::CompareOp::eAlways)
                .setDepthBoundsTestEnable(false)
                .setStencilTestEnable(false);

            // dynamic state
            std::vector<vk::DynamicState> dynamicStates{vk::DynamicState::eViewport, vk::DynamicState::eScissor};
            vk::PipelineDynamicStateCreateInfo dynamicStateCreateInfo;
            dynamicStateCreateInfo.setDynamicStates(dynamicStates);

            vk::GraphicsPipelineCreateInfo createInfo;
            createInfo.setPVertexInputState(&vertexInputStateCreateInfo)
                .setPInputAssemblyState(&inputAssemblyStateCreateInfo)
                .setStages(shaderStages)
                .setPViewportState(&viewportStateCreateInfo)
                .setPRasterizationState(&rasterizationStateCreateInfo)
                .setPMultisampleState(&multisampleStateCreateInfo)
                .setPColorBlendState(&colorBlendCreateInfo)
                .setPDepthStencilState(&depthStencilStateCreateInfo)
                .setPDynamicState(&dynamicStateCreateInfo)
                .setRenderPass(renderResource->renderPasses[eRenderPassTypeDeferredLighting])
                .setSubpass(eDeferredLightingSubpassDeferredLighting)
                .setLayout(renderPipelines[eRenderPipelineTypeDeferredLighting].layout);

            renderPipelines[eRenderPipelineTypeDeferredLighting].pipeline = vulkanRHI->CreateGraphicsPipeline(createInfo);

            vulkanRHI->DestroyShaderModule(vertShader);
            vulkanRHI->DestroyShaderModule(fragShader);
        }
    }

    void DeferredLightingPass::SetupSwapchainFramebuffers()
    {
        swapchainFramebuffers.resize(vulkanRHI->GetSwapchainImageViews().size());

        for (int i = 0; i < swapchainFramebuffers.size(); i++)
        {
            std::vector<vk::ImageView> framebufferAttachmentsImageViews{renderResource->framebufferAttachments[eRenderPassAttachmentGBufferA].imageView,
                                                                        renderResource->framebufferAttachments[eRenderPassAttachmentGBufferB].imageView,
                                                                        renderResource->framebufferAttachments[eRenderPassAttachmentGBufferC].imageView,
                                                                        renderResource->framebufferAttachments[eRenderPassAttachmentColor].imageView,
                                                                        vulkanRHI->GetDepthImageInfo().imageView};

            vk::FramebufferCreateInfo createInfo;
            createInfo.setAttachments(framebufferAttachmentsImageViews)
                .setWidth(vulkanRHI->GetSwapchainInfo().extent.width)
                .setHeight(vulkanRHI->GetSwapchainInfo().extent.height)
                .setRenderPass(renderResource->renderPasses[eRenderPassTypeDeferredLighting])
                .setLayers(1);

            swapchainFramebuffers[i] = vulkanRHI->CreateFramebuffer(createInfo);
        }
    }

    void DeferredLightingPass::SetupDescriptorSetLayout()
    {
        descriptorSetLayouts.resize(eDescriptorSetLayoutCount);

        {
            std::vector<vk::DescriptorSetLayoutBinding> deferredLightingBindings;
            deferredLightingBindings.resize(4);

            deferredLightingBindings[0].setBinding(0).setDescriptorType(vk::DescriptorType::eInputAttachment).setDescriptorCount(1).setStageFlags(vk::ShaderStageFlagBits::eFragment);
            deferredLightingBindings[1].setBinding(1).setDescriptorType(vk::DescriptorType::eInputAttachment).setDescriptorCount(1).setStageFlags(vk::ShaderStageFlagBits::eFragment);
            deferredLightingBindings[2].setBinding(2).setDescriptorType(vk::DescriptorType::eInputAttachment).setDescriptorCount(1).setStageFlags(vk::ShaderStageFlagBits::eFragment);
            deferredLightingBindings[3].setBinding(3).setDescriptorType(vk::DescriptorType::eInputAttachment).setDescriptorCount(1).setStageFlags(vk::ShaderStageFlagBits::eFragment);

            vk::DescriptorSetLayoutCreateInfo createInfo;
            createInfo.setBindings(deferredLightingBindings);

            descriptorSetLayouts[eDescriptorSetLayoutDeferredLighting] = vulkanRHI->CreateDescriptorSetLayout(createInfo);
        }
    }

    void DeferredLightingPass::SetupDescriptorSet()
    {
        descriptorSets.resize(eDescriptorSetLayoutCount);

        {
            vk::DescriptorSetAllocateInfo allocateInfo;
            allocateInfo.setDescriptorPool(vulkanRHI->GetDescriptorPool())
                .setDescriptorSetCount(1)
                .setSetLayouts(renderResource->globalDescriptorSetLayouts[eGlobalDescriptorSetLayoutPerFrame]);

            descriptorSets[eDescriptorSetLayoutPerFrame] = vulkanRHI->AllocateDescriptorSets(allocateInfo);

            vk::DescriptorBufferInfo bufferInfo;
            bufferInfo.setOffset(0)
                .setRange(sizeof(MeshPerFrameStorageBufferObject))
                .setBuffer(renderResource->storage.ringBuffer);

            std::vector<vk::WriteDescriptorSet> writes;
            writes.resize(1);

            writes[0].setDescriptorType(vk::DescriptorType::eStorageBufferDynamic).setBufferInfo(bufferInfo).setDstSet(descriptorSets[eDescriptorSetLayoutPerFrame]).setDstBinding(0).setDescriptorCount(1);

            vulkanRHI->UpdateDescriptorSets(writes, {});
        }

        {
            vk::DescriptorSetAllocateInfo allocateInfo;
            allocateInfo.setDescriptorPool(vulkanRHI->GetDescriptorPool())
                .setDescriptorSetCount(1)
                .setSetLayouts(descriptorSetLayouts[eDescriptorSetLayoutDeferredLighting]);

            descriptorSets[eDescriptorSetLayoutDeferredLighting] = vulkanRHI->AllocateDescriptorSets(allocateInfo);

            vk::DescriptorImageInfo gBufferAImageInfo;
            gBufferAImageInfo.setImageView(renderResource->framebufferAttachments[eRenderPassAttachmentGBufferA].imageView)
                .setImageLayout(vk::ImageLayout::eShaderReadOnlyOptimal);
            vk::DescriptorImageInfo gBufferBImageInfo;
            gBufferBImageInfo.setImageView(renderResource->framebufferAttachments[eRenderPassAttachmentGBufferB].imageView)
                .setImageLayout(vk::ImageLayout::eShaderReadOnlyOptimal);
            vk::DescriptorImageInfo gBufferCImageInfo;
            gBufferCImageInfo.setImageView(renderResource->framebufferAttachments[eRenderPassAttachmentGBufferC].imageView)
                .setImageLayout(vk::ImageLayout::eShaderReadOnlyOptimal);
            vk::DescriptorImageInfo depthImageInfo;
            depthImageInfo.setImageView(vulkanRHI->GetDepthImageInfo().imageView)
                .setImageLayout(vk::ImageLayout::eShaderReadOnlyOptimal);

            std::vector<vk::WriteDescriptorSet> writes;
            writes.resize(4);

            writes[0].setDescriptorType(vk::DescriptorType::eInputAttachment).setImageInfo(gBufferAImageInfo).setDstSet(descriptorSets[eDescriptorSetLayoutDeferredLighting]).setDstBinding(0).setDescriptorCount(1);
            writes[1].setDescriptorType(vk::DescriptorType::eInputAttachment).setImageInfo(gBufferBImageInfo).setDstSet(descriptorSets[eDescriptorSetLayoutDeferredLighting]).setDstBinding(1).setDescriptorCount(1);
            writes[2].setDescriptorType(vk::DescriptorType::eInputAttachment).setImageInfo(gBufferCImageInfo).setDstSet(descriptorSets[eDescriptorSetLayoutDeferredLighting]).setDstBinding(2).setDescriptorCount(1);
            writes[3].setDescriptorType(vk::DescriptorType::eInputAttachment).setImageInfo(depthImageInfo).setDstSet(descriptorSets[eDescriptorSetLayoutDeferredLighting]).setDstBinding(3).setDescriptorCount(1);

            vulkanRHI->UpdateDescriptorSets(writes, {});
        }
    }

    void DeferredLightingPass::Draw()
    {
        vk::Rect2D renderArea;
        renderArea.setOffset({0, 0})
            .setExtent(vulkanRHI->GetSwapchainInfo().extent);

        std::vector<vk::ClearValue> clearValues(eDeferredLightingAttachmentCount);
        clearValues[eDeferredLightingAttachmentGBufferA].setColor({0.0f, 0.0f, 0.0f, 0.0f});
        clearValues[eDeferredLightingAttachmentGBufferB].setColor({0.0f, 0.0f, 0.0f, 0.0f});
        clearValues[eDeferredLightingAttachmentGBufferC].setColor({0.0f, 0.0f, 0.0f, 0.0f});
        clearValues[eDeferredLightingAttachmentColor].setColor({0.0f, 0.0f, 0.0f, 0.0f});
        clearValues[eDeferredLightingAttachmentDepth].setDepthStencil({1.0f, 0});

        vk::RenderPassBeginInfo beginInfo;
        beginInfo.setRenderPass(renderResource->renderPasses[eRenderPassTypeDeferredLighting])
            .setFramebuffer(swapchainFramebuffers[vulkanRHI->GetCurrentSwapchainImageIndex()])
            .setRenderArea(renderArea)
            .setClearValues(clearValues);

        const vk::CommandBuffer commandBuffer = vulkanRHI->GetCurrentCommandBuffer();

        vulkanRHI->CommandBeginRenderPass(commandBuffer, beginInfo, vk::SubpassContents::eInline);

        // Subpass 0: mesh GBuffer pass
        {
            vulkanRHI->CommandBindPipeline(commandBuffer, vk::PipelineBindPoint::eGraphics,
                                           renderPipelines[eRenderPipelineTypeMeshGBuffer].pipeline);

            vulkanRHI->CommandSetViewport(commandBuffer, 0, {vulkanRHI->GetSwapchainInfo().viewport});
            vulkanRHI->CommandSetScissor(commandBuffer, 0, {vulkanRHI->GetSwapchainInfo().scissor});

            vulkanRHI->CommandBindDescriptorSet(commandBuffer, vk::PipelineBindPoint::eGraphics,
                                                renderPipelines[eRenderPipelineTypeMeshGBuffer].layout, 0,
                                                {descriptorSets[eDescriptorSetLayoutPerFrame]}, {renderResource->perFrameDynamicOffset});

            std::string lastMaterialReference;
            for (uint32_t entityIndex : renderResource->renderQueue[ePassDeferredLighting])
            {
                const RenderEntity &entity = renderResource->renderEntities[entityIndex];

                if (entity.materialReference != lastMaterialReference)
                {
                    lastMaterialReference = entity.materialReference;
                    vulkanRHI->CommandBindDescriptorSet(commandBuffer, vk::PipelineBindPoint::eGraphics,
                                                        renderPipelines[eRenderPipelineTypeMeshGBuffer].layout, 1,
                                                        {renderResource->materialPool.at(entity.materialReference).descriptorSet}, {});
                }

                const RHIMesh &mesh = renderResource->meshPool[entity.meshIndex];

                vulkanRHI->CommandBindVertexBuffers(commandBuffer, 0, {mesh.vertexBuffer}, {0});

                if (mesh.indexCount > 0)
                {
                    vulkanRHI->CommandBindIndexBuffer(commandBuffer, mesh.indexBuffer, 0, vk::IndexType::eUint32);
                    vulkanRHI->CommandDrawIndexed(commandBuffer, mesh.indexCount, 1, 0, 0, 0);
                }
            }

            vulkanRHI->CommandNextSubpass(commandBuffer, vk::SubpassContents::eInline);
        }

        // Subpass 1: deferred lighting pass
        {
            vulkanRHI->CommandBindPipeline(commandBuffer, vk::PipelineBindPoint::eGraphics,
                                           renderPipelines[eRenderPipelineTypeDeferredLighting].pipeline);

            std::vector<vk::DescriptorSet> deferredLightingDescriptorSets{
                descriptorSets[eDescriptorSetLayoutPerFrame],
                descriptorSets[eDescriptorSetLayoutDeferredLighting]};

            vulkanRHI->CommandBindDescriptorSet(commandBuffer, vk::PipelineBindPoint::eGraphics,
                                                renderPipelines[eRenderPipelineTypeDeferredLighting].layout, 0,
                                                deferredLightingDescriptorSets, {renderResource->perFrameDynamicOffset});

            vulkanRHI->CommandSetViewport(commandBuffer, 0, {vulkanRHI->GetSwapchainInfo().viewport});
            vulkanRHI->CommandSetScissor(commandBuffer, 0, {vulkanRHI->GetSwapchainInfo().scissor});

            vulkanRHI->CommandDraw(commandBuffer, 3, 1, 0, 0);
        }

        vulkanRHI->CommandEndRenderPass(commandBuffer);
    }
}
