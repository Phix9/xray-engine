#include "render/passes/toneMappingPass.hpp"

#include <fullscreen_triangle_vert.hpp>
#include <toneMapping_frag.hpp>

namespace XrayEngine
{
    void ToneMappingPass::Initialize(const RenderPassInitInfo *initInfo)
    {
        RenderPass::Initialize(initInfo);
        SetupDescriptorSetLayout();
        SetupRenderPass();
        SetupPipelines();
        SetupSwapchainFramebuffers();
        SetupDescriptorSet();
    }

    void ToneMappingPass::Quit()
    {
        for (const vk::Framebuffer &framebuffer : swapchainFramebuffers)
        {
            vulkanRHI->DestroyFramebuffer(framebuffer);
        }

        vulkanRHI->DestroyRenderPass(renderResource->renderPasses[eRenderPassTypeToneMapping]);
    }

    void ToneMappingPass::SetupRenderPass()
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

        vk::RenderPassCreateInfo createInfo;
        createInfo.setAttachments(attachmentDescriptions).setSubpasses(subpass);
        renderResource->renderPasses[eRenderPassTypeToneMapping] = vulkanRHI->CreateRenderPass(createInfo);
    }

    void ToneMappingPass::SetupPipelines()
    {
        renderPipelines.resize(eRenderPipelineTypeCount);

        vk::ShaderModule vertShader = vulkanRHI->CreateShaderModule(FULLSCREEN_TRIANGLE_VERT);
        vk::ShaderModule fragShader = vulkanRHI->CreateShaderModule(TONEMAPPING_FRAG);

        // layout
        vk::PipelineLayoutCreateInfo layoutCreateInfo;
        std::vector<vk::DescriptorSetLayout> pipelineDescriptorSetLayouts = {descriptorSetLayouts[eDescriptorSetLayoutToneMapping]};
        layoutCreateInfo.setSetLayouts(pipelineDescriptorSetLayouts);
        renderPipelines[eRenderPipelineTypeToneMapping].layout = vulkanRHI->CreatePipelineLayout(layoutCreateInfo);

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
            .setRenderPass(renderResource->renderPasses[eRenderPassTypeToneMapping])
            .setSubpass(0)
            .setLayout(renderPipelines[eRenderPipelineTypeToneMapping].layout);

        renderPipelines[eRenderPipelineTypeToneMapping].pipeline = vulkanRHI->CreateGraphicsPipeline(createInfo);

        vulkanRHI->DestroyShaderModule(vertShader);
        vulkanRHI->DestroyShaderModule(fragShader);
    }

    void ToneMappingPass::SetupSwapchainFramebuffers()
    {
        swapchainFramebuffers.resize(vulkanRHI->GetSwapchainImageViews().size());

        for (size_t i = 0; i < swapchainFramebuffers.size(); i++)
        {
            std::vector<vk::ImageView> framebufferAttachmentsImageViews{vulkanRHI->GetSwapchainImageViews()[i],
                                                                        vulkanRHI->GetDepthImageInfo().imageView};

            vk::FramebufferCreateInfo framebufferCreateInfo;
            framebufferCreateInfo.setAttachments(framebufferAttachmentsImageViews)
                .setWidth(vulkanRHI->GetSwapchainInfo().extent.width)
                .setHeight(vulkanRHI->GetSwapchainInfo().extent.height)
                .setRenderPass(renderResource->renderPasses[eRenderPassTypeToneMapping])
                .setLayers(1);

            swapchainFramebuffers[i] = vulkanRHI->CreateFramebuffer(framebufferCreateInfo);
        }
    }

    void ToneMappingPass::SetupDescriptorSetLayout()
    {
        descriptorSetLayouts.resize(eDescriptorSetLayoutCount);

        std::vector<vk::DescriptorSetLayoutBinding> toneMappingBindings;
        toneMappingBindings.resize(2);

        // 0 - the linear HDR scene colour
        toneMappingBindings[0].setBinding(0)
            .setDescriptorType(vk::DescriptorType::eCombinedImageSampler)
            .setDescriptorCount(1)
            .setStageFlags(vk::ShaderStageFlagBits::eFragment);

        // 1 - the baked 32^3 colour lookup table
        toneMappingBindings[1].setBinding(1)
            .setDescriptorType(vk::DescriptorType::eCombinedImageSampler)
            .setDescriptorCount(1)
            .setStageFlags(vk::ShaderStageFlagBits::eFragment);

        vk::DescriptorSetLayoutCreateInfo createInfo;
        createInfo.setBindings(toneMappingBindings);

        descriptorSetLayouts[eDescriptorSetLayoutToneMapping] = vulkanRHI->CreateDescriptorSetLayout(createInfo);
    }

    void ToneMappingPass::SetupDescriptorSet()
    {
        descriptorSets.resize(eDescriptorSetLayoutCount);

        vk::DescriptorSetAllocateInfo allocateInfo;
        allocateInfo.setDescriptorPool(vulkanRHI->GetDescriptorPool())
            .setDescriptorSetCount(1)
            .setSetLayouts(descriptorSetLayouts[eDescriptorSetLayoutToneMapping]);
        descriptorSets[eDescriptorSetLayoutToneMapping] = vulkanRHI->AllocateDescriptorSets(allocateInfo);

        vk::DescriptorImageInfo imageInfo;
        imageInfo.setSampler(renderResource->sampler)
            .setImageView(renderResource->framebufferAttachments[eRenderPassAttachmentColor].imageView)
            .setImageLayout(vk::ImageLayout::eShaderReadOnlyOptimal);

        vk::WriteDescriptorSet write;
        write.setDescriptorType(vk::DescriptorType::eCombinedImageSampler)
            .setImageInfo(imageInfo)
            .setDstSet(descriptorSets[eDescriptorSetLayoutToneMapping])
            .setDstBinding(0)
            .setDescriptorCount(1);

        vk::DescriptorImageInfo lutInfo;
        lutInfo.setSampler(renderResource->chromaticsResource.colorLUTSampler)
            .setImageView(renderResource->chromaticsResource.colorLUT.imageView)
            .setImageLayout(vk::ImageLayout::eShaderReadOnlyOptimal);

        vk::WriteDescriptorSet lutWrite;
        lutWrite.setDescriptorType(vk::DescriptorType::eCombinedImageSampler)
            .setImageInfo(lutInfo)
            .setDstSet(descriptorSets[eDescriptorSetLayoutToneMapping])
            .setDstBinding(1)
            .setDescriptorCount(1);

        vulkanRHI->UpdateDescriptorSets({write, lutWrite}, {});
    }

    void ToneMappingPass::Draw()
    {
        vk::Rect2D renderArea;
        renderArea.setOffset({0, 0})
            .setExtent(vulkanRHI->GetSwapchainInfo().extent);

        std::vector<vk::ClearValue> clearValues(2);
        clearValues[0].setColor({0.0f, 0.0f, 0.0f, 0.0f});
        clearValues[1].setDepthStencil({1.0f, 0});

        vk::RenderPassBeginInfo beginInfo;
        beginInfo.setRenderPass(renderResource->renderPasses[eRenderPassTypeToneMapping])
            .setFramebuffer(swapchainFramebuffers[vulkanRHI->GetCurrentSwapchainImageIndex()])
            .setRenderArea(renderArea)
            .setClearValues(clearValues);

        const vk::CommandBuffer commandBuffer = vulkanRHI->GetCurrentCommandBuffer();

        vulkanRHI->CommandBeginRenderPass(commandBuffer, beginInfo, vk::SubpassContents::eInline);

        vulkanRHI->CommandSetViewport(commandBuffer, 0, {vulkanRHI->GetSwapchainInfo().viewport});
        vulkanRHI->CommandSetScissor(commandBuffer, 0, {vulkanRHI->GetSwapchainInfo().scissor});

        vulkanRHI->CommandBindPipeline(commandBuffer, vk::PipelineBindPoint::eGraphics,
                                        renderPipelines[eRenderPipelineTypeToneMapping].pipeline);

        vulkanRHI->CommandBindDescriptorSet(commandBuffer, vk::PipelineBindPoint::eGraphics,
                                            renderPipelines[eRenderPipelineTypeToneMapping].layout, 0,
                                            {descriptorSets[eDescriptorSetLayoutToneMapping]},
                                            {});

        vulkanRHI->CommandDraw(commandBuffer, 3, 1, 0, 0);

        vulkanRHI->CommandEndRenderPass(commandBuffer);
    }
}
