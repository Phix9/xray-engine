#include "render/renderResource.hpp"

namespace XrayEngine
{
    void RenderResource::Initialize(RenderResourceInitInfo initInfo)
    {
        vulkanRHI = initInfo.vulkanRHI;
        CreateStorageBuffer();
        SetupGlobalDescriptorSetLayout();
        SetupGlobalDescriptorSet();
        sampler = vulkanRHI->CreateDefaultLinearSampler();

        CreateFrameBufferAttachments();

        TextureData defaultTextureData;
        defaultTextureData.width = 1;
        defaultTextureData.height = 1;
        defaultTextureData.format = vk::Format::eR8G8B8A8Unorm;

        unsigned char whitePixel[4] = {255, 255, 255, 255};
        defaultTextureData.pixels = std::malloc(4);
        std::memcpy(defaultTextureData.pixels, whitePixel, 4);

        defalutTexture.push_back(CreateRHITexture(defaultTextureData));
        std::free(defaultTextureData.pixels);

        CreateChromaticsResource();
        CreateFXAAResource();
    }

    void RenderResource::Quit()
    {
        if (storage.ringBuffer)
        {
            if (storage.mappedMemory)
            {
                vulkanRHI->UnmapMemory(storage.ringBufferMemory);
                storage.mappedMemory = nullptr;
            }
            vulkanRHI->DestroyBuffer(storage.ringBuffer);
            vulkanRHI->FreeMemory(storage.ringBufferMemory);
        }

        for (RHIMesh &mesh : meshPool)
        {
            if (mesh.vertexBuffer)
            {
                vulkanRHI->DestroyBuffer(mesh.vertexBuffer);
                vulkanRHI->FreeMemory(mesh.vertexBufferMemory);
            }

            if (mesh.indexBuffer)
            {
                vulkanRHI->DestroyBuffer(mesh.indexBuffer);
                vulkanRHI->FreeMemory(mesh.indexBufferMemory);
            }
        }

        for (auto &[textureAssetInfo, texture] : texturePool)
        {
            if (texture.imageView)
            {
                vulkanRHI->DestroyImageView(texture.imageView);
            }

            if (texture.image)
            {
                vulkanRHI->DestroyImage(texture.image);
                vulkanRHI->FreeMemory(texture.memory);
            }
        }

        if (chromaticsResource.colorLUT.imageView)
        {
            vulkanRHI->DestroyImageView(chromaticsResource.colorLUT.imageView);
        }

        if (chromaticsResource.colorLUT.image)
        {
            vulkanRHI->DestroyImage(chromaticsResource.colorLUT.image);
            vulkanRHI->FreeMemory(chromaticsResource.colorLUT.memory);
        }

        if (chromaticsResource.colorLUTSampler)
        {
            vulkanRHI->DestroySampler(chromaticsResource.colorLUTSampler);
        }

        if (fxaaResource.FXAASampler)
        {
            vulkanRHI->DestroySampler(fxaaResource.FXAASampler);
        }

        if (sampler)
        {
            vulkanRHI->DestroySampler(sampler);
        }
    }

    void RenderResource::CreateModel(std::string filePath)
    {
        std::vector<MeshData> meshDatas;

        AssetLoader::LoadModel(filePath, meshDatas);

        for (MeshData &meshData : meshDatas)
        {
            meshPool.push_back(CreateRHIMesh(meshData));
        }
    }

    void RenderResource::CreateMaterial(std::string filePath)
    {
        std::unordered_map<TextureAssetInfo, TextureData> textureDatas;
        MaterialData materialData;

        AssetLoader::LoadMaterial(filePath, materialData, textureDatas, shaderModules);

        for (auto &[textureAssetInfo, textureData] : textureDatas)
        {
            if (texturePool.find(textureAssetInfo) != texturePool.end())
            {
                continue;
            }

            texturePool[textureAssetInfo] = CreateRHITexture(textureData);
        }

        materialPool.emplace(materialData.name, CreateRHIMaterial(materialData));
    }

    void RenderResource::CreateStorageBuffer()
    {
        vk::PhysicalDeviceProperties properties = vulkanRHI->GetPhysicalDeviceProperties();
        storage.minUniformBufferOffsetAlignment = static_cast<uint32_t>(properties.limits.minUniformBufferOffsetAlignment);
        storage.minStorageBufferOffsetAlignment = static_cast<uint32_t>(properties.limits.minStorageBufferOffsetAlignment);
        storage.maxStorageBufferRange = properties.limits.maxStorageBufferRange;

        const uint32_t bufferSize = 1024 * 1024 * 128;

        vk::BufferCreateInfo createInfo;
        createInfo.setSize(bufferSize)
            .setUsage(vk::BufferUsageFlagBits::eStorageBuffer)
            .setSharingMode(vk::SharingMode::eExclusive);
        storage.ringBuffer = vulkanRHI->CreateBuffer(createInfo, vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent, storage.ringBufferMemory);

        uint32_t framesInFlight = vulkanRHI->GetFramesInFlightCount();
        storage.ringBufferBegins.resize(framesInFlight);
        storage.ringBufferEnds.resize(framesInFlight);
        storage.ringBufferSizes.resize(framesInFlight);

        for (uint32_t i = 0; i < framesInFlight; i++)
        {
            storage.ringBufferBegins[i] = (bufferSize * i) / framesInFlight;
            storage.ringBufferSizes[i] = (bufferSize * (i + 1)) / framesInFlight - (bufferSize * i) / framesInFlight;
        }

        storage.mappedMemory = vulkanRHI->MapMemory(storage.ringBufferMemory, 0, bufferSize);
    }

    void RenderResource::CreateRenderQueue()
    {
        for (std::vector<uint32_t> &queue : renderQueue)
        {
            queue.clear();
        }

        for (size_t i = 0; i < renderEntities.size(); i++)
        {
            const RenderEntity &renderEntity = renderEntities[i];

            if (renderEntity.meshIndex < 0)
            {
                continue;
            }

            renderQueue[materialPool.at(renderEntity.materialReference).materialLayout.pass].push_back(static_cast<uint32_t>(i));
        }

        for (std::vector<uint32_t> &queue : renderQueue)
        {
            std::stable_sort(queue.begin(), queue.end(),
                             [this](uint32_t left, uint32_t right)
                             {
                                 return renderEntities[left].materialReference < renderEntities[right].materialReference;
                             });
        }
    }

    void RenderResource::ResetRingBufferOffset()
    {
        storage.ringBufferEnds[vulkanRHI->GetCurrentFrameIndex()] = storage.ringBufferBegins[vulkanRHI->GetCurrentFrameIndex()];

        perFrameDynamicOffset = RoundUp(storage.ringBufferEnds[vulkanRHI->GetCurrentFrameIndex()],
                                                 storage.minStorageBufferOffsetAlignment);

        storage.ringBufferEnds[vulkanRHI->GetCurrentFrameIndex()] = perFrameDynamicOffset + sizeof(MeshPerFrameStorageBufferObject);

        (*reinterpret_cast<MeshPerFrameStorageBufferObject *>(
            reinterpret_cast<uintptr_t>(storage.mappedMemory) + perFrameDynamicOffset)) = meshPerFrameStorageBufferObject;
    }

    void RenderResource::ResetRenderTarget()
    {
        currentRenderTarget = eRenderTargetOdd;
    }

    void RenderResource::SwapRenderTarget()
    {
        currentRenderTarget = static_cast<RenderTarget>(currentRenderTarget ^ 1);
    }

    void RenderResource::UpdatePerFramebuffer(std::shared_ptr<RenderScene> renderScene, std::shared_ptr<RenderCamera> camera)
    {
        glm::mat4 viewMatrix = camera->GetViewMatrix();
        glm::mat4 projectMatrix = camera->GetProjectMatrix();
        glm::vec3 cameraPosition = camera->GetPosition();
        glm::vec3 ambientLight = renderScene->ambientLight.irradiance;
        uint32_t pointLightCount = static_cast<uint32_t>(renderScene->pointLightList.lights.size());

        for (uint32_t i = 0; i < pointLightCount; i++)
        {
            glm::vec3 pointLightPositon = renderScene->pointLightList.lights[i].position;
            glm::vec3 pointLightIntensity = renderScene->pointLightList.lights[i].intensity;
            float pointLightRadius = renderScene->pointLightList.lights[i].calculateRadius();

            meshPerFrameStorageBufferObject.pointLights[i].position = pointLightPositon;
            meshPerFrameStorageBufferObject.pointLights[i].radius = pointLightRadius;
            meshPerFrameStorageBufferObject.pointLights[i].intensity = pointLightIntensity;
        }

        glm::mat4 projectViewMatrix = projectMatrix * viewMatrix;

        meshPerFrameStorageBufferObject.projectViewMatrix = projectViewMatrix;
        meshPerFrameStorageBufferObject.inverseProjectViewMatrix = glm::inverse(projectViewMatrix);
        meshPerFrameStorageBufferObject.cameraPosition = cameraPosition;
        meshPerFrameStorageBufferObject.ambientLight = ambientLight;
        meshPerFrameStorageBufferObject.pointLightCount = pointLightCount;
        meshPerFrameStorageBufferObject.directionalLight.direcion = renderScene->directionLight.direction;
        meshPerFrameStorageBufferObject.directionalLight.color = renderScene->directionLight.color;
    }

    void RenderResource::TransitionImageLayout(vk::Image image, vk::ImageLayout oldLayout, vk::ImageLayout newLayout)
    {
        vk::CommandBuffer commandBuffer = vulkanRHI->BeginOneTimeCommandBuffer();

        vk::ImageSubresourceRange range;
        range.setAspectMask(vk::ImageAspectFlagBits::eColor)
            .setBaseArrayLayer(0)
            .setBaseMipLevel(0)
            .setLayerCount(1)
            .setLevelCount(1);
        vk::ImageMemoryBarrier barrier;
        barrier.setImage(image)
            .setOldLayout(oldLayout)
            .setNewLayout(newLayout)
            .setSrcQueueFamilyIndex(VK_QUEUE_FAMILY_IGNORED)
            .setDstQueueFamilyIndex(VK_QUEUE_FAMILY_IGNORED)
            .setSubresourceRange(range);

        vk::PipelineStageFlags srcStage;
        vk::PipelineStageFlags dstStage;

        if (oldLayout == vk::ImageLayout::eUndefined && newLayout == vk::ImageLayout::eTransferDstOptimal)
        {
            barrier.setSrcAccessMask(vk::AccessFlagBits::eNone)
                .setDstAccessMask(vk::AccessFlagBits::eTransferWrite);

            srcStage = vk::PipelineStageFlagBits::eTopOfPipe;
            dstStage = vk::PipelineStageFlagBits::eTransfer;
        }
        else if (oldLayout == vk::ImageLayout::eTransferDstOptimal &&
                 newLayout == vk::ImageLayout::eShaderReadOnlyOptimal)
        {
            barrier.setSrcAccessMask(vk::AccessFlagBits::eTransferWrite)
                .setDstAccessMask(vk::AccessFlagBits::eShaderRead);

            srcStage = vk::PipelineStageFlagBits::eTransfer;
            dstStage = vk::PipelineStageFlagBits::eFragmentShader;
        }
        // for getGuidAndDepthOfMouseClickOnRenderSceneForUI() get depthimage
        else if (oldLayout == vk::ImageLayout::eDepthStencilAttachmentOptimal &&
                 newLayout == vk::ImageLayout::eTransferSrcOptimal)
        {
            barrier.setSrcAccessMask(vk::AccessFlagBits::eDepthStencilAttachmentWrite)
                .setDstAccessMask(vk::AccessFlagBits::eTransferRead);

            srcStage = vk::PipelineStageFlagBits::eEarlyFragmentTests;
            dstStage = vk::PipelineStageFlagBits::eTransfer;
        }
        else if (oldLayout == vk::ImageLayout::eTransferSrcOptimal &&
                 newLayout == vk::ImageLayout::eDepthStencilAttachmentOptimal)
        {
            barrier.setSrcAccessMask(vk::AccessFlagBits::eTransferRead)
                .setDstAccessMask(vk::AccessFlagBits::eDepthStencilAttachmentWrite);

            srcStage = vk::PipelineStageFlagBits::eTransfer;
            dstStage = vk::PipelineStageFlagBits::eEarlyFragmentTests;
        }
        // for generating mipmapped image
        else if (oldLayout == vk::ImageLayout::eTransferDstOptimal &&
                 newLayout == vk::ImageLayout::eTransferSrcOptimal)
        {
            barrier.setSrcAccessMask(vk::AccessFlagBits::eTransferWrite)
                .setDstAccessMask(vk::AccessFlagBits::eTransferRead);

            srcStage = vk::PipelineStageFlagBits::eTransfer;
            dstStage = vk::PipelineStageFlagBits::eTransfer;
        }
        // storage image written by a compute shader, e.g. the 3D colour LUT
        else if (oldLayout == vk::ImageLayout::eUndefined &&
                 newLayout == vk::ImageLayout::eGeneral)
        {
            barrier.setSrcAccessMask(vk::AccessFlagBits::eNone)
                .setDstAccessMask(vk::AccessFlagBits::eShaderWrite);

            srcStage = vk::PipelineStageFlagBits::eTopOfPipe;
            dstStage = vk::PipelineStageFlagBits::eComputeShader;
        }
        // hand a compute written storage image over to the samplers
        else if (oldLayout == vk::ImageLayout::eGeneral &&
                 newLayout == vk::ImageLayout::eShaderReadOnlyOptimal)
        {
            barrier.setSrcAccessMask(vk::AccessFlagBits::eShaderWrite)
                .setDstAccessMask(vk::AccessFlagBits::eShaderRead);

            srcStage = vk::PipelineStageFlagBits::eComputeShader;
            dstStage = vk::PipelineStageFlagBits::eFragmentShader | vk::PipelineStageFlagBits::eComputeShader;
        }
        else
        {
            barrier.setSrcAccessMask(vk::AccessFlagBits::eMemoryWrite)
                .setDstAccessMask(vk::AccessFlagBits::eMemoryRead | vk::AccessFlagBits::eMemoryWrite);

            srcStage = vk::PipelineStageFlagBits::eAllCommands;
            dstStage = vk::PipelineStageFlagBits::eAllCommands;
        }

        vulkanRHI->CommandPipelineBarrier(commandBuffer, srcStage, dstStage, {}, {}, {}, {barrier});

        vulkanRHI->EndOneTimeCommandBuffer(commandBuffer);
    }

    void RenderResource::CreateFrameBufferAttachments()
    {
        framebufferAttachments.resize(eRenderPassAttachmentCount);

        // Color attachment
        {
            for (int i = eRenderPassAttachmentColorOdd; i <= eRenderPassAttachmentColorEven; i++)
            {
                framebufferAttachments[i].format = vk::Format::eR16G16B16A16Sfloat;

                vk::ImageCreateInfo imageCreateInfo;
                imageCreateInfo.setImageType(vk::ImageType::e2D)
                    .setArrayLayers(1)
                    .setMipLevels(1)
                    .setExtent({vulkanRHI->GetSwapchainInfo().extent.width, vulkanRHI->GetSwapchainInfo().extent.height, 1})
                    .setFormat(framebufferAttachments[i].format)
                    .setTiling(vk::ImageTiling::eOptimal)
                    .setInitialLayout(vk::ImageLayout::eUndefined)
                    .setUsage(vk::ImageUsageFlagBits::eColorAttachment |
                              vk::ImageUsageFlagBits::eSampled)
                    .setSamples(vk::SampleCountFlagBits::e1);

                framebufferAttachments[i].image = vulkanRHI->CreateImage(imageCreateInfo, vk::MemoryPropertyFlagBits::eDeviceLocal, framebufferAttachments[i].memory);

                vk::ImageSubresourceRange range;
                range.setAspectMask(vk::ImageAspectFlagBits::eColor)
                    .setBaseArrayLayer(0)
                    .setLayerCount(1)
                    .setLevelCount(1)
                    .setBaseMipLevel(0);

                vk::ImageViewCreateInfo imageViewCreateInfo;
                imageViewCreateInfo.setImage(framebufferAttachments[i].image)
                    .setViewType(vk::ImageViewType::e2D)
                    .setFormat(framebufferAttachments[i].format)
                    .setSubresourceRange(range);

                framebufferAttachments[i].imageView = vulkanRHI->CreateImageView(imageViewCreateInfo);
            }
        }

        // G buffers
        {
            for (int i = eRenderPassAttachmentGBufferA; i <= eRenderPassAttachmentGBufferC; i++)
            {
                framebufferAttachments[i].format = vk::Format::eR8G8B8A8Unorm;

                vk::ImageCreateInfo imageCreateInfo;
                imageCreateInfo.setImageType(vk::ImageType::e2D)
                    .setArrayLayers(1)
                    .setMipLevels(1)
                    .setExtent({vulkanRHI->GetSwapchainInfo().extent.width, vulkanRHI->GetSwapchainInfo().extent.height, 1})
                    .setFormat(framebufferAttachments[i].format)
                    .setTiling(vk::ImageTiling::eOptimal)
                    .setInitialLayout(vk::ImageLayout::eUndefined)
                    .setUsage(vk::ImageUsageFlagBits::eInputAttachment |
                            vk::ImageUsageFlagBits::eColorAttachment |
                            vk::ImageUsageFlagBits::eTransientAttachment)
                    .setSamples(vk::SampleCountFlagBits::e1);

                framebufferAttachments[i].image = vulkanRHI->CreateImage(imageCreateInfo, vk::MemoryPropertyFlagBits::eDeviceLocal, framebufferAttachments[i].memory);

                vk::ImageSubresourceRange range;
                range.setAspectMask(vk::ImageAspectFlagBits::eColor)
                    .setBaseArrayLayer(0)
                    .setLayerCount(1)
                    .setLevelCount(1)
                    .setBaseMipLevel(0);

                vk::ImageViewCreateInfo imageViewCreateInfo;
                imageViewCreateInfo.setImage(framebufferAttachments[i].image)
                    .setViewType(vk::ImageViewType::e2D)
                    .setFormat(framebufferAttachments[i].format)
                    .setSubresourceRange(range);

                framebufferAttachments[i].imageView = vulkanRHI->CreateImageView(imageViewCreateInfo);
            }
        }

        // Transparency accum
        {
            framebufferAttachments[eRenderPassAttachmentTransparencyAccum].format = vk::Format::eR16G16B16A16Sfloat;

            vk::ImageCreateInfo imageCreateInfo;
            imageCreateInfo.setImageType(vk::ImageType::e2D)
                .setArrayLayers(1)
                .setMipLevels(1)
                .setExtent({vulkanRHI->GetSwapchainInfo().extent.width, vulkanRHI->GetSwapchainInfo().extent.height, 1})
                .setFormat(framebufferAttachments[eRenderPassAttachmentTransparencyAccum].format)
                .setTiling(vk::ImageTiling::eOptimal)
                .setInitialLayout(vk::ImageLayout::eUndefined)
                .setUsage(vk::ImageUsageFlagBits::eColorAttachment |
                          vk::ImageUsageFlagBits::eSampled |
                          vk::ImageUsageFlagBits::eInputAttachment)
                .setSamples(vk::SampleCountFlagBits::e1);

            framebufferAttachments[eRenderPassAttachmentTransparencyAccum].image = vulkanRHI->CreateImage(imageCreateInfo, vk::MemoryPropertyFlagBits::eDeviceLocal, framebufferAttachments[eRenderPassAttachmentTransparencyAccum].memory);

            vk::ImageSubresourceRange range;
            range.setAspectMask(vk::ImageAspectFlagBits::eColor)
                .setBaseArrayLayer(0)
                .setLayerCount(1)
                .setLevelCount(1)
                .setBaseMipLevel(0);

            vk::ImageViewCreateInfo imageViewCreateInfo;
            imageViewCreateInfo.setImage(framebufferAttachments[eRenderPassAttachmentTransparencyAccum].image)
                .setViewType(vk::ImageViewType::e2D)
                .setFormat(framebufferAttachments[eRenderPassAttachmentTransparencyAccum].format)
                .setSubresourceRange(range);

            framebufferAttachments[eRenderPassAttachmentTransparencyAccum].imageView = vulkanRHI->CreateImageView(imageViewCreateInfo);
        }

        // Transparency revealage
        {
            framebufferAttachments[eRenderPassAttachmentTransparencyRevealage].format = vk::Format::eR8Unorm;

            vk::ImageCreateInfo imageCreateInfo;
            imageCreateInfo.setImageType(vk::ImageType::e2D)
                .setArrayLayers(1)
                .setMipLevels(1)
                .setExtent({vulkanRHI->GetSwapchainInfo().extent.width, vulkanRHI->GetSwapchainInfo().extent.height, 1})
                .setFormat(framebufferAttachments[eRenderPassAttachmentTransparencyRevealage].format)
                .setTiling(vk::ImageTiling::eOptimal)
                .setInitialLayout(vk::ImageLayout::eUndefined)
                .setUsage(vk::ImageUsageFlagBits::eColorAttachment |
                          vk::ImageUsageFlagBits::eSampled |
                          vk::ImageUsageFlagBits::eInputAttachment)
                .setSamples(vk::SampleCountFlagBits::e1);

            framebufferAttachments[eRenderPassAttachmentTransparencyRevealage].image = vulkanRHI->CreateImage(imageCreateInfo, vk::MemoryPropertyFlagBits::eDeviceLocal, framebufferAttachments[eRenderPassAttachmentTransparencyRevealage].memory);

            vk::ImageSubresourceRange range;
            range.setAspectMask(vk::ImageAspectFlagBits::eColor)
                .setBaseArrayLayer(0)
                .setLayerCount(1)
                .setLevelCount(1)
                .setBaseMipLevel(0);

            vk::ImageViewCreateInfo imageViewCreateInfo;
            imageViewCreateInfo.setImage(framebufferAttachments[eRenderPassAttachmentTransparencyRevealage].image)
                .setViewType(vk::ImageViewType::e2D)
                .setFormat(framebufferAttachments[eRenderPassAttachmentTransparencyRevealage].format)
                .setSubresourceRange(range);

            framebufferAttachments[eRenderPassAttachmentTransparencyRevealage].imageView = vulkanRHI->CreateImageView(imageViewCreateInfo);
        }
    }

    RHIMesh RenderResource::CreateRHIMesh(const MeshData &meshData)
    {
        RHIMesh mesh;

        {
            mesh.vertexCount = static_cast<uint32_t>(meshData.vertices.size());
            vk::DeviceSize meshSize = meshData.vertices.size() * sizeof(MeshVertex);
            vk::Buffer stagingBuffer;
            vk::DeviceMemory stagingBufferMemory;

            vk::BufferCreateInfo createInfo;
            createInfo.setSize(meshSize)
                .setUsage(vk::BufferUsageFlagBits::eTransferSrc)
                .setSharingMode(vk::SharingMode::eExclusive);
            stagingBuffer = vulkanRHI->CreateBuffer(createInfo, vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent, stagingBufferMemory);

            createInfo.setSize(meshSize)
                .setUsage(vk::BufferUsageFlagBits::eTransferDst | vk::BufferUsageFlagBits::eVertexBuffer)
                .setSharingMode(vk::SharingMode::eExclusive);
            mesh.vertexBuffer = vulkanRHI->CreateBuffer(createInfo, vk::MemoryPropertyFlagBits::eDeviceLocal, mesh.vertexBufferMemory);

            void *ptr = vulkanRHI->MapMemory(stagingBufferMemory, 0, meshSize);
            memcpy(ptr, meshData.vertices.data(), meshSize);
            vulkanRHI->UnmapMemory(stagingBufferMemory);

            vk::CommandBuffer commandBuffer = vulkanRHI->BeginOneTimeCommandBuffer();

            vk::BufferCopy region;
            region.setSrcOffset(0)
                .setDstOffset(0)
                .setSize(meshSize);

            vulkanRHI->CommandCopyBuffer(commandBuffer, stagingBuffer, mesh.vertexBuffer, region);

            vulkanRHI->EndOneTimeCommandBuffer(commandBuffer);

            vulkanRHI->DestroyBuffer(stagingBuffer);
            vulkanRHI->FreeMemory(stagingBufferMemory);
        }

        {
            mesh.indexCount = static_cast<uint32_t>(meshData.indices.size());

            if (mesh.indexCount > 0)
            {
                vk::DeviceSize indexSize = meshData.indices.size() * sizeof(uint32_t);

                vk::Buffer stagingBuffer;
                vk::DeviceMemory stagingBufferMemory;

                vk::BufferCreateInfo createInfo;
                createInfo.setSize(indexSize)
                    .setUsage(vk::BufferUsageFlagBits::eTransferSrc)
                    .setSharingMode(vk::SharingMode::eExclusive);
                stagingBuffer = vulkanRHI->CreateBuffer(createInfo, vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent, stagingBufferMemory);

                createInfo.setSize(indexSize)
                    .setUsage(vk::BufferUsageFlagBits::eTransferDst | vk::BufferUsageFlagBits::eIndexBuffer)
                    .setSharingMode(vk::SharingMode::eExclusive);
                mesh.indexBuffer = vulkanRHI->CreateBuffer(createInfo, vk::MemoryPropertyFlagBits::eDeviceLocal, mesh.indexBufferMemory);

                void *ptr = vulkanRHI->MapMemory(stagingBufferMemory, 0, indexSize);
                memcpy(ptr, meshData.indices.data(), indexSize);
                vulkanRHI->UnmapMemory(stagingBufferMemory);

                vk::CommandBuffer commandBuffer = vulkanRHI->BeginOneTimeCommandBuffer();

                vk::BufferCopy region;
                region.setSrcOffset(0)
                    .setDstOffset(0)
                    .setSize(indexSize);

                vulkanRHI->CommandCopyBuffer(commandBuffer, stagingBuffer, mesh.indexBuffer, region);

                vulkanRHI->EndOneTimeCommandBuffer(commandBuffer);

                vulkanRHI->DestroyBuffer(stagingBuffer);
                vulkanRHI->FreeMemory(stagingBufferMemory);
            }
        }

        return mesh;
    }

    RHITexture RenderResource::CreateRHITexture(const TextureData &textureData)
    {
        RHITexture texture;

        vk::DeviceSize textureSize = static_cast<vk::DeviceSize>(textureData.width) *
                                     textureData.height *
                                     FormatBytesPerPixel(textureData.format);

        vk::Buffer stagingBuffer;
        vk::DeviceMemory stagingBufferMemory;

        vk::BufferCreateInfo stagingBufferCreateInfo;
        stagingBufferCreateInfo.setSize(textureSize)
            .setUsage(vk::BufferUsageFlagBits::eTransferSrc)
            .setSharingMode(vk::SharingMode::eExclusive);
        stagingBuffer = vulkanRHI->CreateBuffer(stagingBufferCreateInfo, vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent, stagingBufferMemory);

        void *ptr = vulkanRHI->MapMemory(stagingBufferMemory, 0, textureSize);
        memcpy(ptr, textureData.pixels, textureSize);
        vulkanRHI->UnmapMemory(stagingBufferMemory);

        vk::ImageCreateInfo createInfo;
        createInfo.setImageType(vk::ImageType::e2D)
            .setArrayLayers(1)
            .setMipLevels(1)
            .setExtent({textureData.width, textureData.height, 1})
            .setFormat(textureData.format)
            .setTiling(vk::ImageTiling::eOptimal)
            .setInitialLayout(vk::ImageLayout::eUndefined)
            .setUsage(vk::ImageUsageFlagBits::eTransferDst | vk::ImageUsageFlagBits::eSampled)
            .setSamples(vk::SampleCountFlagBits::e1);

        texture.image = vulkanRHI->CreateImage(createInfo, vk::MemoryPropertyFlagBits::eDeviceLocal, texture.memory);

        vk::ImageSubresourceRange range;
        range.setAspectMask(vk::ImageAspectFlagBits::eColor)
            .setBaseArrayLayer(0)
            .setLayerCount(1)
            .setLevelCount(1)
            .setBaseMipLevel(0);
        vk::ImageViewCreateInfo imageViewCreateInfo;
        imageViewCreateInfo.setImage(texture.image)
            .setViewType(vk::ImageViewType::e2D)
            .setFormat(createInfo.format)
            .setSubresourceRange(range);

        texture.imageView = vulkanRHI->CreateImageView(imageViewCreateInfo);

        TransitionImageLayout(texture.image, vk::ImageLayout::eUndefined, vk::ImageLayout::eTransferDstOptimal);

        vk::CommandBuffer commandBuffer = vulkanRHI->BeginOneTimeCommandBuffer();

        vk::ImageSubresourceLayers layers;
        layers.setAspectMask(vk::ImageAspectFlagBits::eColor)
            .setMipLevel(0)
            .setBaseArrayLayer(0)
            .setLayerCount(1);
        vk::BufferImageCopy region;
        region.setBufferOffset(0)
            .setBufferRowLength(0)
            .setBufferImageHeight(0)
            .setImageOffset({0, 0, 0})
            .setImageExtent({textureData.width, textureData.height, 1})
            .setImageSubresource(layers);

        vulkanRHI->CommandCopyBufferToImage(commandBuffer, stagingBuffer, texture.image, vk::ImageLayout::eTransferDstOptimal, region);

        vulkanRHI->EndOneTimeCommandBuffer(commandBuffer);

        TransitionImageLayout(texture.image, vk::ImageLayout::eTransferDstOptimal, vk::ImageLayout::eShaderReadOnlyOptimal);

        vulkanRHI->DestroyBuffer(stagingBuffer);
        vulkanRHI->FreeMemory(stagingBufferMemory);

        return texture;
    }

    RHIMaterial RenderResource::CreateRHIMaterial(const MaterialData &materialData)
    {
        if (materialLayouts.find(materialData.name) == materialLayouts.end())
        {
            switch (materialData.pass)
            {
            default:
            case ePassDeferredLighting:
                materialLayouts[materialData.name] = CreateDeferredLightingMaterialLayout(materialData);
                break;
            case ePassForwardLighting:
                materialLayouts[materialData.name] = CreateForwardLightingMaterialLayout(materialData);
                break;
            case ePassTransparency:
                materialLayouts[materialData.name] = CreateTransparencyMaterialLayout(materialData);
                break;
            }
        }

        RHIMaterial material(materialLayouts[materialData.name]);

        for (const std::vector<Parameter<TextureInfoData>> &textureSlot : materialData.textures)
        {
            for (const Parameter<TextureInfoData> &texture : textureSlot)
            {
                material.textureReferences.push_back(TextureAssetInfo{texture.value.path, texture.value.colorSpace});
            }
        }

        MaterialUniformBufferObject materialUniformBufferObject;

        for (const std::vector<Parameter<MaterialData::Vector>> &vectorSlot : materialData.vectors)
        {
            for (const Parameter<MaterialData::Vector> &vector : vectorSlot)
            {
                materialUniformBufferObject.uniforms.push_back(vector.value.x);
                materialUniformBufferObject.uniforms.push_back(vector.value.y);
                materialUniformBufferObject.uniforms.push_back(vector.value.z);
                materialUniformBufferObject.uniforms.push_back(vector.value.w);
            }
        }

        for (const std::vector<Parameter<MaterialData::Scalar>> &scalarSlot : materialData.scalars)
        {
            for (const Parameter<MaterialData::Scalar> &scalar : scalarSlot)
            {
                materialUniformBufferObject.uniforms.push_back(scalar.value);
            }
        }

        if (!materialUniformBufferObject.uniforms.empty())
        {
            const vk::DeviceSize uboSize = materialUniformBufferObject.uniforms.size() * sizeof(float);

            vk::BufferCreateInfo createInfo;
            createInfo.setSize(uboSize)
                .setUsage(vk::BufferUsageFlagBits::eUniformBuffer)
                .setSharingMode(vk::SharingMode::eExclusive);
            material.materialUniformBuffer = vulkanRHI->CreateBuffer(createInfo, vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent, material.materialUniformBufferMemory);

            void *ptr = vulkanRHI->MapMemory(material.materialUniformBufferMemory, 0, uboSize);
            memcpy(ptr, materialUniformBufferObject.uniforms.data(), uboSize);
            vulkanRHI->UnmapMemory(material.materialUniformBufferMemory);
        }

        vk::DescriptorSetAllocateInfo allocateInfo;
        allocateInfo.setDescriptorPool(vulkanRHI->GetDescriptorPool())
            .setDescriptorSetCount(1)
            .setSetLayouts(material.materialLayout.descriptorSetLayout);

        material.descriptorSet = vulkanRHI->AllocateDescriptorSets(allocateInfo);

        const uint32_t textureCount = static_cast<uint32_t>(material.textureReferences.size());

        const bool isDeferred = materialData.pass == Pass::ePassDeferredLighting;
        const uint32_t samplerCount = isDeferred ? 5 : textureCount;

        std::vector<vk::DescriptorImageInfo> imageInfos;
        imageInfos.reserve(samplerCount);
        for (uint32_t i = 0; i < samplerCount; i++)
        {
            vk::ImageView imageView = defalutTexture[0].imageView;
            if (i < textureCount && !material.textureReferences[i].path.empty())
            {
                const auto it = texturePool.find(material.textureReferences[i]);
                if (it != texturePool.end())
                {
                    imageView = it->second.imageView;
                }
            }

            imageInfos.push_back(vk::DescriptorImageInfo().setSampler(sampler)
                .setImageView(imageView)
                .setImageLayout(vk::ImageLayout::eShaderReadOnlyOptimal));
        }

        std::vector<vk::WriteDescriptorSet> writes;
        writes.reserve(static_cast<size_t>(samplerCount) + 1);

        for (uint32_t i = 0; i < samplerCount; i++)
        {
            writes.push_back(vk::WriteDescriptorSet().setDescriptorType(vk::DescriptorType::eCombinedImageSampler)
                .setImageInfo(imageInfos[i])
                .setDstSet(material.descriptorSet)
                .setDstBinding(i)
                .setDescriptorCount(1));
        }

        if (!materialUniformBufferObject.uniforms.empty())
        {
            vk::DescriptorBufferInfo bufferInfo;
            bufferInfo.setOffset(0)
                .setRange(vk::WholeSize)
                .setBuffer(material.materialUniformBuffer);

            writes.push_back(vk::WriteDescriptorSet().setDescriptorType(vk::DescriptorType::eUniformBuffer)
                .setBufferInfo(bufferInfo)
                .setDstSet(material.descriptorSet)
                .setDstBinding(samplerCount)
                .setDescriptorCount(1));
        }

        vulkanRHI->UpdateDescriptorSets(writes, {});

        return material;
    }

    void RenderResource::CreateChromaticsResource()
    {
        constexpr uint32_t lutSize = 32;

        vk::ImageCreateInfo imageCreateInfo;
        imageCreateInfo.setImageType(vk::ImageType::e3D)
            .setFormat(vk::Format::eR16G16B16A16Sfloat)
            .setExtent({lutSize, lutSize, lutSize})
            .setMipLevels(1)
            .setArrayLayers(1)
            .setSamples(vk::SampleCountFlagBits::e1)
            .setTiling(vk::ImageTiling::eOptimal)
            .setUsage(vk::ImageUsageFlagBits::eStorage | vk::ImageUsageFlagBits::eSampled)
            .setSharingMode(vk::SharingMode::eExclusive)
            .setInitialLayout(vk::ImageLayout::eUndefined);

        chromaticsResource.colorLUT.image = vulkanRHI->CreateImage(imageCreateInfo, vk::MemoryPropertyFlagBits::eDeviceLocal, chromaticsResource.colorLUT.memory);

        vk::ImageSubresourceRange range;
        range.setAspectMask(vk::ImageAspectFlagBits::eColor)
            .setBaseMipLevel(0)
            .setLevelCount(1)
            .setBaseArrayLayer(0)
            .setLayerCount(1);

        vk::ImageViewCreateInfo viewCreateInfo;
        viewCreateInfo.setImage(chromaticsResource.colorLUT.image)
            .setViewType(vk::ImageViewType::e3D)
            .setFormat(imageCreateInfo.format)
            .setSubresourceRange(range);
        chromaticsResource.colorLUT.imageView = vulkanRHI->CreateImageView(viewCreateInfo);

        TransitionImageLayout(chromaticsResource.colorLUT.image, vk::ImageLayout::eUndefined, vk::ImageLayout::eGeneral);

        vk::SamplerCreateInfo samplerCreateInfo;
        samplerCreateInfo.setMagFilter(vk::Filter::eLinear)
            .setMinFilter(vk::Filter::eLinear)
            .setMipmapMode(vk::SamplerMipmapMode::eNearest)
            .setAddressModeU(vk::SamplerAddressMode::eClampToEdge)
            .setAddressModeV(vk::SamplerAddressMode::eClampToEdge)
            .setAddressModeW(vk::SamplerAddressMode::eClampToEdge)
            .setAnisotropyEnable(false)
            .setCompareEnable(false)
            .setUnnormalizedCoordinates(false);
        chromaticsResource.colorLUTSampler = vulkanRHI->CreateSampler(samplerCreateInfo);
    }

    void RenderResource::CreateFXAAResource()
    {
        vk::SamplerCreateInfo samplerCreateInfo;
        samplerCreateInfo.setMagFilter(vk::Filter::eLinear)
            .setMinFilter(vk::Filter::eLinear)
            .setMipmapMode(vk::SamplerMipmapMode::eNearest)
            .setAddressModeU(vk::SamplerAddressMode::eClampToEdge)
            .setAddressModeV(vk::SamplerAddressMode::eClampToEdge)
            .setAddressModeW(vk::SamplerAddressMode::eClampToEdge)
            .setAnisotropyEnable(false)
            .setCompareEnable(false)
            .setUnnormalizedCoordinates(false);

        fxaaResource.FXAASampler = vulkanRHI->CreateSampler(samplerCreateInfo);
    }

    MaterialLayout RenderResource::CreateDeferredLightingMaterialLayout(const MaterialData& materialData)
    {
        MaterialLayout materialLayout;

        materialLayout.pass = ePassDeferredLighting;
        materialLayout.descriptorSetLayout = globalDescriptorSetLayouts[eGlobalDescriptorSetLayoutPBRMaterial];
        return materialLayout;
    }
    
    MaterialLayout RenderResource::CreateForwardLightingMaterialLayout(const MaterialData& materialData)
    {
        MaterialLayout materialLayout;

        materialLayout.pass = ePassForwardLighting;

        const ShaderModule::Bytes &vertBytes = shaderModules.at(materialData.vertexShaderPath).bytes;
        const ShaderModule::Bytes &fragBytes = shaderModules.at(materialData.fragmentShaderPath).bytes;

        const auto toByteCode = [](const ShaderModule::Bytes &spirv)
        {
            std::vector<unsigned char> byteCode(spirv.size() * sizeof(uint32_t));
            memcpy(byteCode.data(), spirv.data(), byteCode.size());
            return byteCode;
        };

        vk::ShaderModule vertShader = vulkanRHI->CreateShaderModule(toByteCode(vertBytes));
        vk::ShaderModule fragShader = vulkanRHI->CreateShaderModule(toByteCode(fragBytes));

        uint32_t textureCount = 0;
        for (const std::vector<Parameter<TextureInfoData>> &slot : materialData.textures)
        {
            textureCount += static_cast<uint32_t>(slot.size());
        }

        std::vector<vk::DescriptorSetLayoutBinding> meshPerMaterialBindings;
        meshPerMaterialBindings.reserve(static_cast<size_t>(textureCount) + 1);
        for (uint32_t i = 0; i < textureCount; i++)
        {
            meshPerMaterialBindings.push_back(vk::DescriptorSetLayoutBinding()
                                                  .setBinding(i)
                                                  .setDescriptorType(vk::DescriptorType::eCombinedImageSampler)
                                                  .setDescriptorCount(1)
                                                  .setStageFlags(vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment));
        }
        meshPerMaterialBindings.push_back(vk::DescriptorSetLayoutBinding()
                                              .setBinding(textureCount)
                                              .setDescriptorType(vk::DescriptorType::eUniformBuffer)
                                              .setDescriptorCount(1)
                                              .setStageFlags(vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment));

        vk::DescriptorSetLayoutCreateInfo descriptorSetLayoutCreateInfo;
        descriptorSetLayoutCreateInfo.setBindings(meshPerMaterialBindings);
        materialLayout.descriptorSetLayout = vulkanRHI->CreateDescriptorSetLayout(descriptorSetLayoutCreateInfo);

        std::vector<vk::DescriptorSetLayout> pipelineDescriptorSetLayouts = {globalDescriptorSetLayouts[eGlobalDescriptorSetLayoutPerFrame],
                                                                             materialLayout.descriptorSetLayout};
        vk::PipelineLayoutCreateInfo pipelineLayoutCreateInfo;
        pipelineLayoutCreateInfo.setSetLayouts(pipelineDescriptorSetLayouts);
        materialLayout.pipelineLayout = vulkanRHI->CreatePipelineLayout(pipelineLayoutCreateInfo);

        vk::PipelineShaderStageCreateInfo vertShaderStage;
        vertShaderStage.setStage(vk::ShaderStageFlagBits::eVertex)
            .setModule(vertShader)
            .setPName("main");
        vk::PipelineShaderStageCreateInfo fragShaderStage;
        fragShaderStage.setStage(vk::ShaderStageFlagBits::eFragment)
            .setModule(fragShader)
            .setPName("main");
        std::vector<vk::PipelineShaderStageCreateInfo> shaderStages{vertShaderStage, fragShaderStage};

        vk::PipelineVertexInputStateCreateInfo vertexInputState;
        std::vector<vk::VertexInputAttributeDescription> attributeDescriptions = MeshVertex::GetAttributeDescriptions();
        std::vector<vk::VertexInputBindingDescription> bindingDescriptions = MeshVertex::GetBindingDescriptions();
        vertexInputState.setVertexAttributeDescriptions(attributeDescriptions)
            .setVertexBindingDescriptions(bindingDescriptions);

        vk::PrimitiveTopology topology = vk::PrimitiveTopology::eTriangleList;
        switch (materialData.topology)
        {
        case Topology::ePointList:
            topology = vk::PrimitiveTopology::ePointList;
            break;
        case Topology::eLineList:
            topology = vk::PrimitiveTopology::eLineList;
            break;
        case Topology::eLineStrip:
            topology = vk::PrimitiveTopology::eLineStrip;
            break;
        case Topology::eTriangleList:
            topology = vk::PrimitiveTopology::eTriangleList;
            break;
        case Topology::eTriangleStrip:
            topology = vk::PrimitiveTopology::eTriangleStrip;
            break;
        case Topology::ePatchList:
            topology = vk::PrimitiveTopology::ePatchList;
            break;
        default:
            break;
        }
        vk::PipelineInputAssemblyStateCreateInfo inputAssemblyState;
        inputAssemblyState.setPrimitiveRestartEnable(false)
            .setTopology(topology);

        vk::PipelineViewportStateCreateInfo viewportState;
        vk::Viewport viewport = vulkanRHI->GetSwapchainInfo().viewport;
        vk::Rect2D scissor = vulkanRHI->GetSwapchainInfo().scissor;
        viewportState.setViewports(viewport)
            .setScissors(scissor);

        vk::PipelineRasterizationStateCreateInfo rasterizationState;
        rasterizationState.setRasterizerDiscardEnable(false)
            .setCullMode(static_cast<vk::CullModeFlagBits>(static_cast<uint32_t>(materialData.cullMode)))
            .setFrontFace(vk::FrontFace::eCounterClockwise)
            .setPolygonMode(static_cast<vk::PolygonMode>(static_cast<uint32_t>(materialData.polygonMode)))
            .setLineWidth(1.0f);

        vk::PipelineMultisampleStateCreateInfo multisampleState;
        multisampleState.setSampleShadingEnable(false)
            .setRasterizationSamples(vk::SampleCountFlagBits::e1);

        std::vector<vk::PipelineColorBlendAttachmentState> colorBlendAttachmentStates(1);
        colorBlendAttachmentStates[0].setBlendEnable(false).setColorWriteMask(vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG |
                                                                              vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA);

        vk::PipelineColorBlendStateCreateInfo colorBlendState;
        colorBlendState.setLogicOpEnable(false)
            .setAttachments(colorBlendAttachmentStates);

        vk::PipelineDepthStencilStateCreateInfo depthStencilState;
        depthStencilState.setDepthTestEnable(true)
            .setDepthWriteEnable(materialData.depthWrite)
            .setDepthCompareOp(vk::CompareOp::eLess)
            .setDepthBoundsTestEnable(false)
            .setStencilTestEnable(false);

        std::vector<vk::DynamicState> dynamicStates{vk::DynamicState::eViewport, vk::DynamicState::eScissor};
        vk::PipelineDynamicStateCreateInfo dynamicState;
        dynamicState.setDynamicStates(dynamicStates);

        vk::GraphicsPipelineCreateInfo createInfo;
        createInfo.setPVertexInputState(&vertexInputState)
            .setPInputAssemblyState(&inputAssemblyState)
            .setStages(shaderStages)
            .setPViewportState(&viewportState)
            .setPRasterizationState(&rasterizationState)
            .setPMultisampleState(&multisampleState)
            .setPColorBlendState(&colorBlendState)
            .setPDepthStencilState(&depthStencilState)
            .setPDynamicState(&dynamicState)
            .setRenderPass(renderPasses[eRenderPassTypeForwardLighting])
            .setSubpass(0)
            .setLayout(materialLayout.pipelineLayout);

        materialLayout.pipeline = vulkanRHI->CreateGraphicsPipeline(createInfo);

        vulkanRHI->DestroyShaderModule(vertShader);
        vulkanRHI->DestroyShaderModule(fragShader);

        return materialLayout;
    }

    MaterialLayout RenderResource::CreateTransparencyMaterialLayout(const MaterialData& materialData)
    {
        MaterialLayout materialLayout;

        materialLayout.pass = ePassTransparency;

        const ShaderModule::Bytes &vertBytes = shaderModules.at(materialData.vertexShaderPath).bytes;
        const ShaderModule::Bytes &fragBytes = shaderModules.at(materialData.fragmentShaderPath).bytes;

        const auto toByteCode = [](const ShaderModule::Bytes &spirv)
        {
            std::vector<unsigned char> byteCode(spirv.size() * sizeof(uint32_t));
            memcpy(byteCode.data(), spirv.data(), byteCode.size());
            return byteCode;
        };

        vk::ShaderModule vertShader = vulkanRHI->CreateShaderModule(toByteCode(vertBytes));
        vk::ShaderModule fragShader = vulkanRHI->CreateShaderModule(toByteCode(fragBytes));

        uint32_t textureCount = 0;
        for (const std::vector<Parameter<TextureInfoData>> &slot : materialData.textures)
        {
            textureCount += static_cast<uint32_t>(slot.size());
        }

        std::vector<vk::DescriptorSetLayoutBinding> meshPerMaterialBindings;
        meshPerMaterialBindings.reserve(static_cast<size_t>(textureCount) + 1);
        for (uint32_t i = 0; i < textureCount; i++)
        {
            meshPerMaterialBindings.push_back(vk::DescriptorSetLayoutBinding()
                                                  .setBinding(i)
                                                  .setDescriptorType(vk::DescriptorType::eCombinedImageSampler)
                                                  .setDescriptorCount(1)
                                                  .setStageFlags(vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment));
        }
        meshPerMaterialBindings.push_back(vk::DescriptorSetLayoutBinding()
                                              .setBinding(textureCount)
                                              .setDescriptorType(vk::DescriptorType::eUniformBuffer)
                                              .setDescriptorCount(1)
                                              .setStageFlags(vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment));

        vk::DescriptorSetLayoutCreateInfo descriptorSetLayoutCreateInfo;
        descriptorSetLayoutCreateInfo.setBindings(meshPerMaterialBindings);
        materialLayout.descriptorSetLayout = vulkanRHI->CreateDescriptorSetLayout(descriptorSetLayoutCreateInfo);

        std::vector<vk::DescriptorSetLayout> pipelineDescriptorSetLayouts = {globalDescriptorSetLayouts[eGlobalDescriptorSetLayoutPerFrame],
                                                                             materialLayout.descriptorSetLayout};
        vk::PipelineLayoutCreateInfo pipelineLayoutCreateInfo;
        pipelineLayoutCreateInfo.setSetLayouts(pipelineDescriptorSetLayouts);
        materialLayout.pipelineLayout = vulkanRHI->CreatePipelineLayout(pipelineLayoutCreateInfo);

        vk::PipelineShaderStageCreateInfo vertShaderStage;
        vertShaderStage.setStage(vk::ShaderStageFlagBits::eVertex)
            .setModule(vertShader)
            .setPName("main");
        vk::PipelineShaderStageCreateInfo fragShaderStage;
        fragShaderStage.setStage(vk::ShaderStageFlagBits::eFragment)
            .setModule(fragShader)
            .setPName("main");
        std::vector<vk::PipelineShaderStageCreateInfo> shaderStages{vertShaderStage, fragShaderStage};

        vk::PipelineVertexInputStateCreateInfo vertexInputState;
        std::vector<vk::VertexInputAttributeDescription> attributeDescriptions = MeshVertex::GetAttributeDescriptions();
        std::vector<vk::VertexInputBindingDescription> bindingDescriptions = MeshVertex::GetBindingDescriptions();
        vertexInputState.setVertexAttributeDescriptions(attributeDescriptions)
            .setVertexBindingDescriptions(bindingDescriptions);

        vk::PrimitiveTopology topology = vk::PrimitiveTopology::eTriangleList;
        switch (materialData.topology)
        {
        case Topology::ePointList:
            topology = vk::PrimitiveTopology::ePointList;
            break;
        case Topology::eLineList:
            topology = vk::PrimitiveTopology::eLineList;
            break;
        case Topology::eLineStrip:
            topology = vk::PrimitiveTopology::eLineStrip;
            break;
        case Topology::eTriangleList:
            topology = vk::PrimitiveTopology::eTriangleList;
            break;
        case Topology::eTriangleStrip:
            topology = vk::PrimitiveTopology::eTriangleStrip;
            break;
        case Topology::ePatchList:
            topology = vk::PrimitiveTopology::ePatchList;
            break;
        default:
            break;
        }
        vk::PipelineInputAssemblyStateCreateInfo inputAssemblyState;
        inputAssemblyState.setPrimitiveRestartEnable(false)
            .setTopology(topology);

        vk::PipelineViewportStateCreateInfo viewportState;
        vk::Viewport viewport = vulkanRHI->GetSwapchainInfo().viewport;
        vk::Rect2D scissor = vulkanRHI->GetSwapchainInfo().scissor;
        viewportState.setViewports(viewport)
            .setScissors(scissor);

        vk::PipelineRasterizationStateCreateInfo rasterizationState;
        rasterizationState.setRasterizerDiscardEnable(false)
            .setCullMode(static_cast<vk::CullModeFlagBits>(static_cast<uint32_t>(materialData.cullMode)))
            .setFrontFace(vk::FrontFace::eCounterClockwise)
            .setPolygonMode(static_cast<vk::PolygonMode>(static_cast<uint32_t>(materialData.polygonMode)))
            .setLineWidth(1.0f);

        vk::PipelineMultisampleStateCreateInfo multisampleState;
        multisampleState.setSampleShadingEnable(false)
            .setRasterizationSamples(vk::SampleCountFlagBits::e1);

        std::vector<vk::PipelineColorBlendAttachmentState> colorBlendAttachmentStates(2);
        colorBlendAttachmentStates[0].setBlendEnable(true)
            .setSrcColorBlendFactor(vk::BlendFactor::eOne)
            .setDstColorBlendFactor(vk::BlendFactor::eOne)
            .setColorBlendOp(vk::BlendOp::eAdd)
            .setSrcAlphaBlendFactor(vk::BlendFactor::eOne)
            .setDstAlphaBlendFactor(vk::BlendFactor::eOne)
            .setAlphaBlendOp(vk::BlendOp::eAdd)
            .setColorWriteMask(vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG |
                               vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA);
        colorBlendAttachmentStates[1].setBlendEnable(true)
            .setSrcColorBlendFactor(vk::BlendFactor::eZero)
            .setDstColorBlendFactor(vk::BlendFactor::eOneMinusSrcColor)
            .setColorBlendOp(vk::BlendOp::eAdd)
            .setSrcAlphaBlendFactor(vk::BlendFactor::eZero)
            .setDstAlphaBlendFactor(vk::BlendFactor::eOneMinusSrcColor)
            .setAlphaBlendOp(vk::BlendOp::eAdd)
            .setColorWriteMask(vk::ColorComponentFlagBits::eR);

        vk::PipelineColorBlendStateCreateInfo colorBlendState;
        colorBlendState.setLogicOpEnable(false)
            .setAttachments(colorBlendAttachmentStates);

        vk::PipelineDepthStencilStateCreateInfo depthStencilState;
        depthStencilState.setDepthTestEnable(true)
            .setDepthWriteEnable(false)
            .setDepthCompareOp(vk::CompareOp::eLess)
            .setDepthBoundsTestEnable(false)
            .setStencilTestEnable(false);

        std::vector<vk::DynamicState> dynamicStates{vk::DynamicState::eViewport, vk::DynamicState::eScissor};
        vk::PipelineDynamicStateCreateInfo dynamicState;
        dynamicState.setDynamicStates(dynamicStates);

        vk::GraphicsPipelineCreateInfo createInfo;
        createInfo.setPVertexInputState(&vertexInputState)
            .setPInputAssemblyState(&inputAssemblyState)
            .setStages(shaderStages)
            .setPViewportState(&viewportState)
            .setPRasterizationState(&rasterizationState)
            .setPMultisampleState(&multisampleState)
            .setPColorBlendState(&colorBlendState)
            .setPDepthStencilState(&depthStencilState)
            .setPDynamicState(&dynamicState)
            .setRenderPass(renderPasses[eRenderPassTypeTransparency])
            .setSubpass(0)
            .setLayout(materialLayout.pipelineLayout);

        materialLayout.pipeline = vulkanRHI->CreateGraphicsPipeline(createInfo);

        vulkanRHI->DestroyShaderModule(vertShader);
        vulkanRHI->DestroyShaderModule(fragShader);

        return materialLayout;
    }

    void RenderResource::SetupGlobalDescriptorSet()
    {
        vk::DescriptorSetAllocateInfo allocateInfo;
        allocateInfo.setDescriptorPool(vulkanRHI->GetDescriptorPool())
            .setDescriptorSetCount(1)
            .setSetLayouts(globalDescriptorSetLayouts[eGlobalDescriptorSetLayoutPerFrame]);
        globalDescriptorSets[eGlobalDescriptorSetPerFrame] = vulkanRHI->AllocateDescriptorSets(allocateInfo);

        vk::DescriptorBufferInfo bufferInfo;
        bufferInfo.setOffset(0)
            .setRange(sizeof(MeshPerFrameStorageBufferObject))
            .setBuffer(storage.ringBuffer);

        vk::WriteDescriptorSet write;
        write.setDescriptorType(vk::DescriptorType::eStorageBufferDynamic)
            .setBufferInfo(bufferInfo)
            .setDstSet(globalDescriptorSets[eGlobalDescriptorSetPerFrame])
            .setDstBinding(0)
            .setDescriptorCount(1);

        vulkanRHI->UpdateDescriptorSets({write}, {});
    }

    void RenderResource::SetupGlobalDescriptorSetLayout()
    {
        {
            std::vector<vk::DescriptorSetLayoutBinding> perFrameBindings;
            perFrameBindings.resize(1);

            perFrameBindings[0].setBinding(0).setDescriptorType(vk::DescriptorType::eStorageBufferDynamic).setDescriptorCount(1).setStageFlags(vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment);

            vk::DescriptorSetLayoutCreateInfo createInfo;
            createInfo.setBindings(perFrameBindings);

            globalDescriptorSetLayouts[eGlobalDescriptorSetLayoutPerFrame] = vulkanRHI->CreateDescriptorSetLayout(createInfo);
        }

        {
            std::vector<vk::DescriptorSetLayoutBinding> meshPerMaterialBindings;
            meshPerMaterialBindings.resize(6);

            for (uint32_t i = 0; i < 5; i++)
            {
                meshPerMaterialBindings[i].setBinding(i)
                    .setDescriptorType(vk::DescriptorType::eCombinedImageSampler)
                    .setDescriptorCount(1)
                    .setStageFlags(vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment | vk::ShaderStageFlagBits::eCompute);
            }

            meshPerMaterialBindings[5].setBinding(5)
                .setDescriptorType(vk::DescriptorType::eUniformBuffer)
                .setDescriptorCount(1)
                .setStageFlags(vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment);

            vk::DescriptorSetLayoutCreateInfo createInfo;
            createInfo.setBindings(meshPerMaterialBindings);

            globalDescriptorSetLayouts[eGlobalDescriptorSetLayoutPBRMaterial] = vulkanRHI->CreateDescriptorSetLayout(createInfo);
        }
    }
}