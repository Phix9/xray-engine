#include "render/passes/forwardLightingPass.hpp"

namespace XrayEngine
{
    void ForwardLightingPass::Initialize(const RenderPassInitInfo *initInfo)
    {
        RenderPass::Initialize(initInfo);

        SetupRenderPass();
        SetupSwapchainFramebuffers();
        SetupDescriptorSet();
    }

    void ForwardLightingPass::Quit()
    {
        for (const vk::Framebuffer &framebuffer : swapchainFramebuffers)
        {
            vulkanRHI->DestroyFramebuffer(framebuffer);
        }

        vulkanRHI->DestroyRenderPass(renderResource->renderPasses[eRenderPassTypeForwardLighting]);
    }

    void ForwardLightingPass::SetupRenderPass()
    {
        vk::AttachmentDescription colorAttachment;
        colorAttachment.setFormat(renderResource->framebufferAttachments[eRenderPassAttachmentColor].format)
            .setSamples(vk::SampleCountFlagBits::e1)
            .setInitialLayout(vk::ImageLayout::eColorAttachmentOptimal)
            .setFinalLayout(vk::ImageLayout::eShaderReadOnlyOptimal)
            .setLoadOp(vk::AttachmentLoadOp::eLoad)
            .setStoreOp(vk::AttachmentStoreOp::eStore)
            .setStencilLoadOp(vk::AttachmentLoadOp::eDontCare)
            .setStencilStoreOp(vk::AttachmentStoreOp::eDontCare);

        vk::AttachmentDescription depthAttachment;
        depthAttachment.setFormat(vulkanRHI->GetDepthImageInfo().format)
            .setSamples(vk::SampleCountFlagBits::e1)
            .setInitialLayout(vk::ImageLayout::eDepthStencilAttachmentOptimal)
            .setFinalLayout(vk::ImageLayout::eDepthStencilAttachmentOptimal)
            .setLoadOp(vk::AttachmentLoadOp::eLoad)
            .setStoreOp(vk::AttachmentStoreOp::eStore)
            .setStencilLoadOp(vk::AttachmentLoadOp::eDontCare)
            .setStencilStoreOp(vk::AttachmentStoreOp::eDontCare);

        std::vector<vk::AttachmentDescription> attachmentDescriptions{colorAttachment, depthAttachment};

        vk::AttachmentReference colorAttachmentRef;
        colorAttachmentRef.setAttachment(0).setLayout(vk::ImageLayout::eColorAttachmentOptimal);
        vk::AttachmentReference depthAttachmentRef;
        depthAttachmentRef.setAttachment(1).setLayout(vk::ImageLayout::eDepthStencilAttachmentOptimal);

        vk::SubpassDescription subpass;
        subpass.setPipelineBindPoint(vk::PipelineBindPoint::eGraphics)
            .setColorAttachments(colorAttachmentRef)
            .setPDepthStencilAttachment(&depthAttachmentRef);

        vk::SubpassDependency externalDependOnColorWriteDependency;
        externalDependOnColorWriteDependency.setSrcSubpass(0)
            .setDstSubpass(VK_SUBPASS_EXTERNAL)
            .setSrcStageMask(vk::PipelineStageFlagBits::eColorAttachmentOutput)
            .setDstStageMask(vk::PipelineStageFlagBits::eFragmentShader)
            .setSrcAccessMask(vk::AccessFlagBits::eColorAttachmentWrite)
            .setDstAccessMask(vk::AccessFlagBits::eShaderRead);

        vk::RenderPassCreateInfo createInfo;
        createInfo.setAttachments(attachmentDescriptions)
            .setSubpasses(subpass)
            .setDependencies(externalDependOnColorWriteDependency);
        renderResource->renderPasses[eRenderPassTypeForwardLighting] = vulkanRHI->CreateRenderPass(createInfo);
    }

    void ForwardLightingPass::SetupSwapchainFramebuffers()
    {
        swapchainFramebuffers.resize(vulkanRHI->GetSwapchainImageViews().size());

        for (size_t i = 0; i < swapchainFramebuffers.size(); i++)
        {
            std::vector<vk::ImageView> framebufferAttachmentsImageViews{renderResource->framebufferAttachments[eRenderPassAttachmentColor].imageView,
                                                                        vulkanRHI->GetDepthImageInfo().imageView};

            vk::FramebufferCreateInfo framebufferCreateInfo;
            framebufferCreateInfo.setAttachments(framebufferAttachmentsImageViews)
                .setWidth(vulkanRHI->GetSwapchainInfo().extent.width)
                .setHeight(vulkanRHI->GetSwapchainInfo().extent.height)
                .setRenderPass(renderResource->renderPasses[eRenderPassTypeForwardLighting])
                .setLayers(1);

            swapchainFramebuffers[i] = vulkanRHI->CreateFramebuffer(framebufferCreateInfo);
        }
    }

    void ForwardLightingPass::SetupDescriptorSet()
    {
        descriptorSets.resize(eDescriptorSetLayoutCount);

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

    void ForwardLightingPass::Draw()
    {
        vk::Rect2D renderArea;
        renderArea.setOffset({0, 0})
            .setExtent(vulkanRHI->GetSwapchainInfo().extent);

        std::vector<vk::ClearValue> clearValues(2);
        clearValues[0].setColor({0.0f, 0.0f, 0.0f, 0.0f});
        clearValues[1].setDepthStencil({1.0f, 0});

        vk::RenderPassBeginInfo beginInfo;
        beginInfo.setRenderPass(renderResource->renderPasses[eRenderPassTypeForwardLighting])
            .setFramebuffer(swapchainFramebuffers[vulkanRHI->GetCurrentSwapchainImageIndex()])
            .setRenderArea(renderArea)
            .setClearValues(clearValues);

        const vk::CommandBuffer commandBuffer = vulkanRHI->GetCurrentCommandBuffer();

        vulkanRHI->CommandBeginRenderPass(commandBuffer, beginInfo, vk::SubpassContents::eInline);

        vulkanRHI->CommandSetViewport(commandBuffer, 0, {vulkanRHI->GetSwapchainInfo().viewport});
        vulkanRHI->CommandSetScissor(commandBuffer, 0, {vulkanRHI->GetSwapchainInfo().scissor});

        std::string lastMaterialReference;
        const MaterialLayout *lastMaterialLayout = nullptr;
        for (uint32_t entityIndex : renderResource->renderQueue[ePassForwardLighting])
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

        vulkanRHI->CommandEndRenderPass(commandBuffer);
    }
}
