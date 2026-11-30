#include "render/passes/transparencyPass.hpp"

#include <transparency_composite_vert.hpp>
#include <transparency_composite_frag.hpp>

namespace XrayEngine
{
    void TransparencyPass::Initialize(const RenderPassInitInfo *initInfo)
    {
        RenderPass::Initialize(initInfo);

        SetupDescriptorSetLayout();
        SetupRenderPass();
        SetupPipelines();
        SetupSwapchainFramebuffers();
        SetupDescriptorSet();
    }

    void TransparencyPass::Quit()
    {
        for (const vk::DescriptorSetLayout &layout : descriptorSetLayouts)
        {
            if (layout)
            {
                vulkanRHI->DestroyDescriptorSetLayout(layout);
            }
        }

        for (const RenderPipeline &renderPipeline : renderPipelines)
        {
            if (renderPipeline.layout)
            {
                vulkanRHI->DestroyPipelineLayout(renderPipeline.layout);
            }

            if (renderPipeline.pipeline)
            {
                vulkanRHI->DestroyPipeline(renderPipeline.pipeline);
            }
        }

        for (const vk::Framebuffer &framebuffer : swapchainFramebuffers)
        {
            vulkanRHI->DestroyFramebuffer(framebuffer);
        }

        vulkanRHI->DestroyRenderPass(renderResource->renderPasses[eRenderPassTypeTransparency]);
    }

    void TransparencyPass::SetupRenderPass()
    {
        // Attachment Description
        std::vector<vk::AttachmentDescription> attachmentDescriptions(eTransparencyAttachmentCount);

        vk::AttachmentDescription &accumAttachmentDescription = attachmentDescriptions[eTransparencyAttachmentAccum];
        accumAttachmentDescription.setFormat(renderResource->framebufferAttachments[eRenderPassAttachmentTransparencyAccum].format)
            .setSamples(vk::SampleCountFlagBits::e1)
            .setInitialLayout(vk::ImageLayout::eUndefined)
            .setFinalLayout(vk::ImageLayout::eShaderReadOnlyOptimal)
            .setLoadOp(vk::AttachmentLoadOp::eClear)
            .setStoreOp(vk::AttachmentStoreOp::eStore)
            .setStencilLoadOp(vk::AttachmentLoadOp::eDontCare)
            .setStencilStoreOp(vk::AttachmentStoreOp::eDontCare);

        vk::AttachmentDescription &revealageAttachmentDescription = attachmentDescriptions[eTransparencyAttachmentRevealage];
        revealageAttachmentDescription.setFormat(renderResource->framebufferAttachments[eRenderPassAttachmentTransparencyRevealage].format)
            .setSamples(vk::SampleCountFlagBits::e1)
            .setInitialLayout(vk::ImageLayout::eUndefined)
            .setFinalLayout(vk::ImageLayout::eShaderReadOnlyOptimal)
            .setLoadOp(vk::AttachmentLoadOp::eClear)
            .setStoreOp(vk::AttachmentStoreOp::eStore)
            .setStencilLoadOp(vk::AttachmentLoadOp::eDontCare)
            .setStencilStoreOp(vk::AttachmentStoreOp::eDontCare);

        vk::AttachmentDescription &colorAttachmentDescription = attachmentDescriptions[eTransparencyAttachmentColor];
        colorAttachmentDescription.setFormat(renderResource->framebufferAttachments[eRenderPassAttachmentColor].format)
            .setSamples(vk::SampleCountFlagBits::e1)
            .setInitialLayout(vk::ImageLayout::eColorAttachmentOptimal)
            .setFinalLayout(vk::ImageLayout::eShaderReadOnlyOptimal)
            .setLoadOp(vk::AttachmentLoadOp::eLoad)
            .setStoreOp(vk::AttachmentStoreOp::eStore)
            .setStencilLoadOp(vk::AttachmentLoadOp::eDontCare)
            .setStencilStoreOp(vk::AttachmentStoreOp::eDontCare);

        vk::AttachmentDescription &depthAttachmentDescription = attachmentDescriptions[eTransparencyAttachmentDepth];
        depthAttachmentDescription.setFormat(vulkanRHI->GetDepthImageInfo().format)
            .setSamples(vk::SampleCountFlagBits::e1)
            .setInitialLayout(vk::ImageLayout::eDepthStencilAttachmentOptimal)
            .setFinalLayout(vk::ImageLayout::eDepthStencilAttachmentOptimal)
            .setLoadOp(vk::AttachmentLoadOp::eLoad)
            .setStoreOp(vk::AttachmentStoreOp::eStore)
            .setStencilLoadOp(vk::AttachmentLoadOp::eDontCare)
            .setStencilStoreOp(vk::AttachmentStoreOp::eDontCare);

        // Subpass
        std::vector<vk::SubpassDescription> subpasses(eTransparencySubpassCount);

        // Subpass 0: accumulation
        std::vector<vk::AttachmentReference> accumulationColorAttachmentReferences(2);
        accumulationColorAttachmentReferences[0].setAttachment(eTransparencyAttachmentAccum).setLayout(vk::ImageLayout::eColorAttachmentOptimal);
        accumulationColorAttachmentReferences[1].setAttachment(eTransparencyAttachmentRevealage).setLayout(vk::ImageLayout::eColorAttachmentOptimal);

        vk::AttachmentReference accumulationDepthAttachmentReference;
        accumulationDepthAttachmentReference.setAttachment(eTransparencyAttachmentDepth).setLayout(vk::ImageLayout::eDepthStencilAttachmentOptimal);

        vk::SubpassDescription &accumulationSubpass = subpasses[eTransparencySubpassAccumulation];
        accumulationSubpass.setPipelineBindPoint(vk::PipelineBindPoint::eGraphics)
            .setColorAttachments(accumulationColorAttachmentReferences)
            .setPDepthStencilAttachment(&accumulationDepthAttachmentReference);

        // Subpass 1: composite
        std::vector<vk::AttachmentReference> compositeInputAttachmentReferences(2);
        compositeInputAttachmentReferences[0].setAttachment(eTransparencyAttachmentAccum).setLayout(vk::ImageLayout::eShaderReadOnlyOptimal);
        compositeInputAttachmentReferences[1].setAttachment(eTransparencyAttachmentRevealage).setLayout(vk::ImageLayout::eShaderReadOnlyOptimal);

        vk::AttachmentReference compositeColorAttachmentReference;
        compositeColorAttachmentReference.setAttachment(eTransparencyAttachmentColor).setLayout(vk::ImageLayout::eColorAttachmentOptimal);

        vk::SubpassDescription &compositeSubpass = subpasses[eTransparencySubpassComposite];
        compositeSubpass.setPipelineBindPoint(vk::PipelineBindPoint::eGraphics)
            .setInputAttachments(compositeInputAttachmentReferences)
            .setColorAttachments(compositeColorAttachmentReference);

        // Dependencies
        std::vector<vk::SubpassDependency> dependencies(4);

        vk::SubpassDependency &accumulationDependOnExternal = dependencies[0];
        accumulationDependOnExternal.setSrcSubpass(VK_SUBPASS_EXTERNAL)
            .setDstSubpass(eTransparencySubpassAccumulation)
            .setSrcStageMask(vk::PipelineStageFlagBits::eColorAttachmentOutput | vk::PipelineStageFlagBits::eLateFragmentTests)
            .setDstStageMask(vk::PipelineStageFlagBits::eColorAttachmentOutput | vk::PipelineStageFlagBits::eEarlyFragmentTests | vk::PipelineStageFlagBits::eLateFragmentTests)
            .setSrcAccessMask(vk::AccessFlagBits::eColorAttachmentWrite | vk::AccessFlagBits::eDepthStencilAttachmentWrite)
            .setDstAccessMask(vk::AccessFlagBits::eColorAttachmentWrite | vk::AccessFlagBits::eDepthStencilAttachmentRead);

        vk::SubpassDependency &compositeDependOnAccumulation = dependencies[1];
        compositeDependOnAccumulation.setSrcSubpass(eTransparencySubpassAccumulation)
            .setDstSubpass(eTransparencySubpassComposite)
            .setSrcStageMask(vk::PipelineStageFlagBits::eColorAttachmentOutput)
            .setDstStageMask(vk::PipelineStageFlagBits::eFragmentShader | vk::PipelineStageFlagBits::eColorAttachmentOutput)
            .setSrcAccessMask(vk::AccessFlagBits::eColorAttachmentWrite)
            .setDstAccessMask(vk::AccessFlagBits::eInputAttachmentRead | vk::AccessFlagBits::eColorAttachmentRead | vk::AccessFlagBits::eColorAttachmentWrite);

        vk::SubpassDependency &compositeDependOnExternal = dependencies[2];
        compositeDependOnExternal.setSrcSubpass(VK_SUBPASS_EXTERNAL)
            .setDstSubpass(eTransparencySubpassComposite)
            .setSrcStageMask(vk::PipelineStageFlagBits::eColorAttachmentOutput)
            .setDstStageMask(vk::PipelineStageFlagBits::eColorAttachmentOutput)
            .setSrcAccessMask(vk::AccessFlagBits::eColorAttachmentWrite)
            .setDstAccessMask(vk::AccessFlagBits::eColorAttachmentRead | vk::AccessFlagBits::eColorAttachmentWrite);

        vk::SubpassDependency &externalDependOnComposite = dependencies[3];
        externalDependOnComposite.setSrcSubpass(eTransparencySubpassComposite)
            .setDstSubpass(VK_SUBPASS_EXTERNAL)
            .setSrcStageMask(vk::PipelineStageFlagBits::eColorAttachmentOutput | vk::PipelineStageFlagBits::eFragmentShader)
            .setDstStageMask(vk::PipelineStageFlagBits::eFragmentShader)
            .setSrcAccessMask(vk::AccessFlagBits::eColorAttachmentWrite | vk::AccessFlagBits::eInputAttachmentRead)
            .setDstAccessMask(vk::AccessFlagBits::eShaderRead);

        // RenderPass
        vk::RenderPassCreateInfo createInfo;
        createInfo.setAttachments(attachmentDescriptions)
            .setSubpasses(subpasses)
            .setDependencies(dependencies);

        renderResource->renderPasses[eRenderPassTypeTransparency] = vulkanRHI->CreateRenderPass(createInfo);
    }

    void TransparencyPass::SetupPipelines()
    {
        renderPipelines.resize(eRenderPipelineTypeCount);

        vk::ShaderModule vertShader = vulkanRHI->CreateShaderModule(TRANSPARENCY_COMPOSITE_VERT);
        vk::ShaderModule fragShader = vulkanRHI->CreateShaderModule(TRANSPARENCY_COMPOSITE_FRAG);

        // layout
        vk::PipelineLayoutCreateInfo layoutCreateInfo;
        std::vector<vk::DescriptorSetLayout> pipelineDescriptorSetLayouts = {descriptorSetLayouts[eDescriptorSetLayoutComposite]};
        layoutCreateInfo.setSetLayouts(pipelineDescriptorSetLayouts);
        renderPipelines[eRenderPipelineTypeComposite].layout = vulkanRHI->CreatePipelineLayout(layoutCreateInfo);

        // shader
        vk::PipelineShaderStageCreateInfo vertShaderStageCreateInfo;
        vertShaderStageCreateInfo.setStage(vk::ShaderStageFlagBits::eVertex)
            .setModule(vertShader)
            .setPName("main");
        vk::PipelineShaderStageCreateInfo fragShaderStageCreateInfo;
        fragShaderStageCreateInfo.setStage(vk::ShaderStageFlagBits::eFragment)
            .setModule(fragShader)
            .setPName("main");
        std::vector<vk::PipelineShaderStageCreateInfo> shaderStages{vertShaderStageCreateInfo, fragShaderStageCreateInfo};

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
            .setCullMode(vk::CullModeFlagBits::eNone)
            .setFrontFace(vk::FrontFace::eCounterClockwise)
            .setPolygonMode(vk::PolygonMode::eFill)
            .setLineWidth(1.0f);

        // multisample
        vk::PipelineMultisampleStateCreateInfo multisampleStateCreateInfo;
        multisampleStateCreateInfo.setSampleShadingEnable(false)
            .setRasterizationSamples(vk::SampleCountFlagBits::e1);

        // color blending: composite the resolved transparency over the opaque color
        vk::PipelineColorBlendAttachmentState colorBlendAttachmentState;
        colorBlendAttachmentState.setBlendEnable(true)
            .setSrcColorBlendFactor(vk::BlendFactor::eSrcAlpha)
            .setDstColorBlendFactor(vk::BlendFactor::eOneMinusSrcAlpha)
            .setColorBlendOp(vk::BlendOp::eAdd)
            .setSrcAlphaBlendFactor(vk::BlendFactor::eOne)
            .setDstAlphaBlendFactor(vk::BlendFactor::eOneMinusSrcAlpha)
            .setAlphaBlendOp(vk::BlendOp::eAdd)
            .setColorWriteMask(vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG |
                               vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA);

        vk::PipelineColorBlendStateCreateInfo colorBlendCreateInfo;
        colorBlendCreateInfo.setLogicOpEnable(false)
            .setAttachments(colorBlendAttachmentState);

        // depth and stencil: disabled for the fullscreen composite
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
            .setRenderPass(renderResource->renderPasses[eRenderPassTypeTransparency])
            .setSubpass(eTransparencySubpassComposite)
            .setLayout(renderPipelines[eRenderPipelineTypeComposite].layout);

        renderPipelines[eRenderPipelineTypeComposite].pipeline = vulkanRHI->CreateGraphicsPipeline(createInfo);

        vulkanRHI->DestroyShaderModule(vertShader);
        vulkanRHI->DestroyShaderModule(fragShader);
    }

    void TransparencyPass::SetupDescriptorSetLayout()
    {
        descriptorSetLayouts.resize(eDescriptorSetLayoutCount);

        std::vector<vk::DescriptorSetLayoutBinding> compositeBindings(2);
        compositeBindings[0].setBinding(0).setDescriptorType(vk::DescriptorType::eInputAttachment).setDescriptorCount(1).setStageFlags(vk::ShaderStageFlagBits::eFragment);
        compositeBindings[1].setBinding(1).setDescriptorType(vk::DescriptorType::eInputAttachment).setDescriptorCount(1).setStageFlags(vk::ShaderStageFlagBits::eFragment);

        vk::DescriptorSetLayoutCreateInfo createInfo;
        createInfo.setBindings(compositeBindings);

        descriptorSetLayouts[eDescriptorSetLayoutComposite] = vulkanRHI->CreateDescriptorSetLayout(createInfo);
    }

    void TransparencyPass::SetupSwapchainFramebuffers()
    {
        swapchainFramebuffers.resize(vulkanRHI->GetSwapchainImageViews().size());

        for (size_t i = 0; i < swapchainFramebuffers.size(); i++)
        {
            std::vector<vk::ImageView> framebufferAttachmentsImageViews{renderResource->framebufferAttachments[eRenderPassAttachmentTransparencyAccum].imageView,
                                                                        renderResource->framebufferAttachments[eRenderPassAttachmentTransparencyRevealage].imageView,
                                                                        renderResource->framebufferAttachments[eRenderPassAttachmentColor].imageView,
                                                                        vulkanRHI->GetDepthImageInfo().imageView};

            vk::FramebufferCreateInfo framebufferCreateInfo;
            framebufferCreateInfo.setAttachments(framebufferAttachmentsImageViews)
                .setWidth(vulkanRHI->GetSwapchainInfo().extent.width)
                .setHeight(vulkanRHI->GetSwapchainInfo().extent.height)
                .setRenderPass(renderResource->renderPasses[eRenderPassTypeTransparency])
                .setLayers(1);

            swapchainFramebuffers[i] = vulkanRHI->CreateFramebuffer(framebufferCreateInfo);
        }
    }

    void TransparencyPass::SetupDescriptorSet()
    {
        descriptorSets.resize(eDescriptorSetLayoutCount);

        // per-frame descriptor set (used by the accumulation material pipelines)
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

            vk::WriteDescriptorSet write;
            write.setDescriptorType(vk::DescriptorType::eStorageBufferDynamic)
                .setBufferInfo(bufferInfo)
                .setDstSet(descriptorSets[eDescriptorSetLayoutPerFrame])
                .setDstBinding(0)
                .setDescriptorCount(1);

            vulkanRHI->UpdateDescriptorSets({write}, {});
        }

        // composite descriptor set (accum + revealage input attachments)
        {
            vk::DescriptorSetAllocateInfo allocateInfo;
            allocateInfo.setDescriptorPool(vulkanRHI->GetDescriptorPool())
                .setDescriptorSetCount(1)
                .setSetLayouts(descriptorSetLayouts[eDescriptorSetLayoutComposite]);
            descriptorSets[eDescriptorSetLayoutComposite] = vulkanRHI->AllocateDescriptorSets(allocateInfo);

            vk::DescriptorImageInfo accumImageInfo;
            accumImageInfo.setImageView(renderResource->framebufferAttachments[eRenderPassAttachmentTransparencyAccum].imageView)
                .setImageLayout(vk::ImageLayout::eShaderReadOnlyOptimal);
            vk::DescriptorImageInfo revealageImageInfo;
            revealageImageInfo.setImageView(renderResource->framebufferAttachments[eRenderPassAttachmentTransparencyRevealage].imageView)
                .setImageLayout(vk::ImageLayout::eShaderReadOnlyOptimal);

            std::vector<vk::WriteDescriptorSet> writes(2);
            writes[0].setDescriptorType(vk::DescriptorType::eInputAttachment).setImageInfo(accumImageInfo).setDstSet(descriptorSets[eDescriptorSetLayoutComposite]).setDstBinding(0).setDescriptorCount(1);
            writes[1].setDescriptorType(vk::DescriptorType::eInputAttachment).setImageInfo(revealageImageInfo).setDstSet(descriptorSets[eDescriptorSetLayoutComposite]).setDstBinding(1).setDescriptorCount(1);

            vulkanRHI->UpdateDescriptorSets(writes, {});
        }
    }

    void TransparencyPass::Draw()
    {
        vk::Rect2D renderArea;
        renderArea.setOffset({0, 0})
            .setExtent(vulkanRHI->GetSwapchainInfo().extent);

        std::vector<vk::ClearValue> clearValues(eTransparencyAttachmentCount);
        clearValues[eTransparencyAttachmentAccum].setColor({0.0f, 0.0f, 0.0f, 0.0f});
        clearValues[eTransparencyAttachmentRevealage].setColor({1.0f, 1.0f, 1.0f, 1.0f});
        clearValues[eTransparencyAttachmentColor].setColor({0.0f, 0.0f, 0.0f, 0.0f});
        clearValues[eTransparencyAttachmentDepth].setDepthStencil({1.0f, 0});

        vk::RenderPassBeginInfo beginInfo;
        beginInfo.setRenderPass(renderResource->renderPasses[eRenderPassTypeTransparency])
            .setFramebuffer(swapchainFramebuffers[vulkanRHI->GetCurrentSwapchainImageIndex()])
            .setRenderArea(renderArea)
            .setClearValues(clearValues);

        const vk::CommandBuffer commandBuffer = vulkanRHI->GetCurrentCommandBuffer();

        vulkanRHI->CommandBeginRenderPass(commandBuffer, beginInfo, vk::SubpassContents::eInline);

        // Subpass 0: accumulation
        {
            vulkanRHI->CommandSetViewport(commandBuffer, 0, {vulkanRHI->GetSwapchainInfo().viewport});
            vulkanRHI->CommandSetScissor(commandBuffer, 0, {vulkanRHI->GetSwapchainInfo().scissor});

            std::string lastMaterialReference;
            const MaterialLayout *lastMaterialLayout = nullptr;
            for (uint32_t entityIndex : renderResource->renderQueue[ePassTransparency])
            {
                const RenderEntity &entity = renderResource->renderEntities[entityIndex];
                const RHIMaterial &material = renderResource->materialPool.at(entity.materialReference);

                if (&material.materialLayout != lastMaterialLayout)
                {
                    lastMaterialLayout = &material.materialLayout;
                    vulkanRHI->CommandBindPipeline(commandBuffer, vk::PipelineBindPoint::eGraphics,
                                                   material.materialLayout.pipeline);
                }

                if (entity.materialReference != lastMaterialReference)
                {
                    lastMaterialReference = entity.materialReference;
                    vulkanRHI->CommandBindDescriptorSet(commandBuffer, vk::PipelineBindPoint::eGraphics,
                                                        material.materialLayout.pipelineLayout, 0,
                                                        {descriptorSets[eDescriptorSetLayoutPerFrame], material.descriptorSet},
                                                        {renderResource->perFrameDynamicOffset});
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

        // Subpass 1: composite
        {
            vulkanRHI->CommandSetViewport(commandBuffer, 0, {vulkanRHI->GetSwapchainInfo().viewport});
            vulkanRHI->CommandSetScissor(commandBuffer, 0, {vulkanRHI->GetSwapchainInfo().scissor});

            vulkanRHI->CommandBindPipeline(commandBuffer, vk::PipelineBindPoint::eGraphics,
                                           renderPipelines[eRenderPipelineTypeComposite].pipeline);

            vulkanRHI->CommandBindDescriptorSet(commandBuffer, vk::PipelineBindPoint::eGraphics,
                                                renderPipelines[eRenderPipelineTypeComposite].layout, 0,
                                                {descriptorSets[eDescriptorSetLayoutComposite]}, {});

            vulkanRHI->CommandDraw(commandBuffer, 3, 1, 0, 0);
        }

        vulkanRHI->CommandEndRenderPass(commandBuffer);
    }
}
