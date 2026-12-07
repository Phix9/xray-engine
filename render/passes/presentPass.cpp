#include "render/passes/presentPass.hpp"

#include <fullscreen_triangle_vert.hpp>
#include <present_frag.hpp>

namespace XrayEngine
{
    void PresentPass::Initialize(const RenderPassInitInfo *initInfo)
    {
        RenderPass::Initialize(initInfo);
        SetupDescriptorSetLayout();
        SetupRenderPass();
        SetupPipelines();
        SetupSwapchainFramebuffers();
        SetupDescriptorSet();
    }

    void PresentPass::Quit()
    {
        for (const vk::Framebuffer &swapchainFramebuffer : swapchainFramebuffers)
        {
            vulkanRHI->DestroyFramebuffer(swapchainFramebuffer);
        }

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

        vulkanRHI->DestroyRenderPass(renderResource->renderPasses[eRenderPassTypePresent]);
    }

    void PresentPass::SetupRenderPass()
    {
        vk::AttachmentDescription colorAttachment;
        colorAttachment.setFormat(vulkanRHI->GetSwapchainInfo().format)
            .setSamples(vk::SampleCountFlagBits::e1)
            .setInitialLayout(vk::ImageLayout::eUndefined)
            .setFinalLayout(vk::ImageLayout::ePresentSrcKHR)
            .setLoadOp(vk::AttachmentLoadOp::eClear)
            .setStoreOp(vk::AttachmentStoreOp::eStore)
            .setStencilLoadOp(vk::AttachmentLoadOp::eDontCare)
            .setStencilStoreOp(vk::AttachmentStoreOp::eDontCare);

        std::vector<vk::AttachmentDescription> attachmentDescriptions{colorAttachment};

        vk::AttachmentReference colorAttachmentRef;
        colorAttachmentRef.setAttachment(0).setLayout(vk::ImageLayout::eColorAttachmentOptimal);

        vk::SubpassDescription subpass;
        subpass.setPipelineBindPoint(vk::PipelineBindPoint::eGraphics)
            .setColorAttachments(colorAttachmentRef);

        vk::RenderPassCreateInfo createInfo;
        createInfo.setAttachments(attachmentDescriptions).setSubpasses(subpass);
        renderResource->renderPasses[eRenderPassTypePresent] = vulkanRHI->CreateRenderPass(createInfo);
    }

    void PresentPass::SetupPipelines()
    {
        renderPipelines.resize(eRenderPipelineTypeCount);

        vk::ShaderModule vertShader = vulkanRHI->CreateShaderModule(FULLSCREEN_TRIANGLE_VERT);
        vk::ShaderModule fragShader = vulkanRHI->CreateShaderModule(PRESENT_FRAG);

        // layout
        vk::PipelineLayoutCreateInfo layoutCreateInfo;
        std::vector<vk::DescriptorSetLayout> pipelineDescriptorSetLayouts = {descriptorSetLayouts[eDescriptorSetLayoutPresent]};
        layoutCreateInfo.setSetLayouts(pipelineDescriptorSetLayouts);
        renderPipelines[eRenderPipelineTypePresent].layout = vulkanRHI->CreatePipelineLayout(layoutCreateInfo);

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
        std::vector<vk::PipelineColorBlendAttachmentState> colorBlendAttachmentStates(1);
        colorBlendAttachmentStates[0].setBlendEnable(false).setColorWriteMask(vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG |
                                                                                vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA);

        vk::PipelineColorBlendStateCreateInfo colorBlendCreateInfo;
        colorBlendCreateInfo.setLogicOpEnable(false)
            .setAttachments(colorBlendAttachmentStates);

        // depth and stencil test
        vk::PipelineDepthStencilStateCreateInfo depthStencilStateCreateInfo;
        depthStencilStateCreateInfo.setDepthTestEnable(false)
            .setDepthWriteEnable(false)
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
            .setRenderPass(renderResource->renderPasses[eRenderPassTypePresent])
            .setSubpass(0)
            .setLayout(renderPipelines[eRenderPipelineTypePresent].layout);

        renderPipelines[eRenderPipelineTypePresent].pipeline = vulkanRHI->CreateGraphicsPipeline(createInfo);

        vulkanRHI->DestroyShaderModule(vertShader);
        vulkanRHI->DestroyShaderModule(fragShader);
    }

    void PresentPass::SetupSwapchainFramebuffers()
    {
        swapchainFramebuffers.resize(vulkanRHI->GetSwapchainImageViews().size());

        for (size_t i = 0; i < swapchainFramebuffers.size(); i++)
        {
            std::vector<vk::ImageView> framebufferAttachmentsImageViews{vulkanRHI->GetSwapchainImageViews()[i]};

            vk::FramebufferCreateInfo framebufferCreateInfo;
            framebufferCreateInfo.setAttachments(framebufferAttachmentsImageViews)
                .setWidth(vulkanRHI->GetSwapchainInfo().extent.width)
                .setHeight(vulkanRHI->GetSwapchainInfo().extent.height)
                .setRenderPass(renderResource->renderPasses[eRenderPassTypePresent])
                .setLayers(1);

            swapchainFramebuffers[i] = vulkanRHI->CreateFramebuffer(framebufferCreateInfo);
        }
    }

    void PresentPass::SetupDescriptorSetLayout()
    {
        descriptorSetLayouts.resize(eDescriptorSetLayoutCount);

        std::vector<vk::DescriptorSetLayoutBinding> presentBindings;
        presentBindings.resize(1);

        presentBindings[0].setBinding(0)
            .setDescriptorType(vk::DescriptorType::eCombinedImageSampler)
            .setDescriptorCount(1)
            .setStageFlags(vk::ShaderStageFlagBits::eFragment);

        vk::DescriptorSetLayoutCreateInfo createInfo;
        createInfo.setBindings(presentBindings);

        descriptorSetLayouts[eDescriptorSetLayoutPresent] = vulkanRHI->CreateDescriptorSetLayout(createInfo);
    }

    void PresentPass::SetupDescriptorSet()
    {
        for (int i = eRenderTargetOdd; i <= eRenderTargetEven; i++)
        {
            pingPongDescriptorSets[i].resize(eDescriptorSetLayoutCount);

            vk::DescriptorSetAllocateInfo allocateInfo;
            allocateInfo.setDescriptorPool(vulkanRHI->GetDescriptorPool())
                .setDescriptorSetCount(1)
                .setSetLayouts(descriptorSetLayouts[eDescriptorSetLayoutPresent]);
            pingPongDescriptorSets[i][eDescriptorSetLayoutPresent] = vulkanRHI->AllocateDescriptorSets(allocateInfo);

            vk::DescriptorImageInfo imageInfo;
            imageInfo.setSampler(renderResource->sampler)
                .setImageView(renderResource->framebufferAttachments[eRenderPassAttachmentColorOdd + i].imageView)
                .setImageLayout(vk::ImageLayout::eShaderReadOnlyOptimal);

            vk::WriteDescriptorSet write;
            write.setDescriptorType(vk::DescriptorType::eCombinedImageSampler)
                .setImageInfo(imageInfo)
                .setDstSet(pingPongDescriptorSets[i][eDescriptorSetLayoutPresent])
                .setDstBinding(0)
                .setDescriptorCount(1);

            vulkanRHI->UpdateDescriptorSets({write}, {});
        }
    }

    void PresentPass::Draw()
    {
        vk::Rect2D renderArea;
        renderArea.setOffset({0, 0})
            .setExtent(vulkanRHI->GetSwapchainInfo().extent);

        std::vector<vk::ClearValue> clearValues(1);
        clearValues[0].setColor({0.0f, 0.0f, 0.0f, 0.0f});

        vk::RenderPassBeginInfo beginInfo;
        beginInfo.setRenderPass(renderResource->renderPasses[eRenderPassTypePresent])
            .setFramebuffer(swapchainFramebuffers[vulkanRHI->GetCurrentSwapchainImageIndex()])
            .setRenderArea(renderArea)
            .setClearValues(clearValues);

        const vk::CommandBuffer commandBuffer = vulkanRHI->GetCurrentCommandBuffer();

        vulkanRHI->CommandBeginRenderPass(commandBuffer, beginInfo, vk::SubpassContents::eInline);

        vulkanRHI->CommandSetViewport(commandBuffer, 0, {vulkanRHI->GetSwapchainInfo().viewport});
        vulkanRHI->CommandSetScissor(commandBuffer, 0, {vulkanRHI->GetSwapchainInfo().scissor});

        vulkanRHI->CommandBindPipeline(commandBuffer, vk::PipelineBindPoint::eGraphics,
                                       renderPipelines[eRenderPipelineTypePresent].pipeline);

        vulkanRHI->CommandBindDescriptorSet(commandBuffer, vk::PipelineBindPoint::eGraphics,
                                            renderPipelines[eRenderPipelineTypePresent].layout, 0,
                                            {pingPongDescriptorSets[renderResource->currentRenderTarget][eDescriptorSetLayoutPresent]},
                                            {});

        vulkanRHI->CommandDraw(commandBuffer, 3, 1, 0, 0);

        vulkanRHI->CommandEndRenderPass(commandBuffer);
    }
}
