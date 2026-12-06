#include "render/compute/chromatics/ACESPipeline.hpp"

#include <chromatics_comp.hpp>

namespace XrayEngine
{
    void ACESPipeline::Initialize(const ACESPipelineInitInfo *initInfo)
    {
        vulkanRHI = initInfo->vulkanRHI;
        renderResource = initInfo->renderResource;

        MakeOutputTransformParams();

        SetupDescriptorSetLayout();
        SetupDescriptorSet();
        SetupPipeline();
    }

    void ACESPipeline::Quit()
    {
        vulkanRHI->DestroyPipeline(pipeline);
        vulkanRHI->DestroyPipelineLayout(pipelineLayout);
        vulkanRHI->DestroyDescriptorSetLayout(descriptorSetLayout);

        vulkanRHI->DestroyBuffer(outputTransformParamsBuffer);
        vulkanRHI->FreeMemory(outputTransformParamsBufferMemory);
    }

    void ACESPipeline::Dispatch()
    {
        if (LUTInitialize)
        {
            return;
        }

        const vk::CommandBuffer commandBuffer = vulkanRHI->GetCurrentCommandBuffer();

        vulkanRHI->CommandBindPipeline(commandBuffer, vk::PipelineBindPoint::eCompute, pipeline);

        vulkanRHI->CommandBindDescriptorSet(
            commandBuffer,
            vk::PipelineBindPoint::eCompute,
            pipelineLayout,
            0,
            {descriptorSet},
            {});

        const uint32_t groupCount = (lutSize + lutWorkgroupSize - 1) / lutWorkgroupSize;
        vulkanRHI->CommandDispatch(commandBuffer, groupCount, groupCount, groupCount);

        vk::ImageSubresourceRange range;
        range.setAspectMask(vk::ImageAspectFlagBits::eColor)
            .setBaseMipLevel(0)
            .setLevelCount(1)
            .setBaseArrayLayer(0)
            .setLayerCount(1);

        vk::ImageMemoryBarrier barrier;
        barrier.setImage(renderResource->chromaticsResource.colorLUT.image)
            .setOldLayout(vk::ImageLayout::eGeneral)
            .setNewLayout(vk::ImageLayout::eShaderReadOnlyOptimal)
            .setSrcQueueFamilyIndex(VK_QUEUE_FAMILY_IGNORED)
            .setDstQueueFamilyIndex(VK_QUEUE_FAMILY_IGNORED)
            .setSrcAccessMask(vk::AccessFlagBits::eShaderWrite)
            .setDstAccessMask(vk::AccessFlagBits::eShaderRead)
            .setSubresourceRange(range);

        vulkanRHI->CommandPipelineBarrier(
            commandBuffer,
            vk::PipelineStageFlagBits::eComputeShader,
            vk::PipelineStageFlagBits::eFragmentShader | vk::PipelineStageFlagBits::eComputeShader,
            {},
            {},
            {},
            {barrier});

        LUTInitialize = true;
    }

    void ACESPipeline::SetupPipeline()
    {
        vk::ShaderModule computeShader = vulkanRHI->CreateShaderModule(CHROMATICS_COMP);

        vk::PipelineLayoutCreateInfo layoutCreateInfo;
        layoutCreateInfo.setSetLayouts(descriptorSetLayout);
        pipelineLayout = vulkanRHI->CreatePipelineLayout(layoutCreateInfo);

        vk::PipelineShaderStageCreateInfo stageCreateInfo;
        stageCreateInfo.setStage(vk::ShaderStageFlagBits::eCompute)
            .setModule(computeShader)
            .setPName("main");

        vk::ComputePipelineCreateInfo createInfo;
        createInfo.setStage(stageCreateInfo)
            .setLayout(pipelineLayout);

        pipeline = vulkanRHI->CreateComputePipeline(createInfo);

        vulkanRHI->DestroyShaderModule(computeShader);
    }

    void ACESPipeline::SetupDescriptorSetLayout()
    {
        std::vector<vk::DescriptorSetLayoutBinding> bindings(5);

        // 0 - the 32^3 colour lookup table, written by the compute shader
        bindings[0].setBinding(0)
            .setDescriptorType(vk::DescriptorType::eStorageImage)
            .setDescriptorCount(1)
            .setStageFlags(vk::ShaderStageFlagBits::eCompute);

        // 1..3 - the precomputed reach / cusp / gamma hue tables
        for (uint32_t binding = 1; binding <= 3; ++binding)
        {
            bindings[binding].setBinding(binding)
                .setDescriptorType(vk::DescriptorType::eCombinedImageSampler)
                .setDescriptorCount(1)
                .setStageFlags(vk::ShaderStageFlagBits::eCompute);
        }

        // 4 - output transform parameters
        bindings[4].setBinding(4)
            .setDescriptorType(vk::DescriptorType::eUniformBuffer)
            .setDescriptorCount(1)
            .setStageFlags(vk::ShaderStageFlagBits::eCompute);

        vk::DescriptorSetLayoutCreateInfo createInfo;
        createInfo.setBindings(bindings);

        descriptorSetLayout = vulkanRHI->CreateDescriptorSetLayout(createInfo);
    }

    void ACESPipeline::SetupDescriptorSet()
    {
        vk::DescriptorSetAllocateInfo allocateInfo;
        allocateInfo.setDescriptorPool(vulkanRHI->GetDescriptorPool())
            .setDescriptorSetCount(1)
            .setSetLayouts(descriptorSetLayout);
        descriptorSet = vulkanRHI->AllocateDescriptorSets(allocateInfo);

        // The parameters never change after this point, so a plain host visible
        // buffer is enough - no ring buffer slot needed.
        vk::BufferCreateInfo bufferCreateInfo;
        bufferCreateInfo.setSize(sizeof(OutputTransformParamsObject))
            .setUsage(vk::BufferUsageFlagBits::eUniformBuffer)
            .setSharingMode(vk::SharingMode::eExclusive);
        outputTransformParamsBuffer = vulkanRHI->CreateBuffer(
            bufferCreateInfo,
            vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent,
            outputTransformParamsBufferMemory);

        void *mapped = vulkanRHI->MapMemory(outputTransformParamsBufferMemory, 0, sizeof(OutputTransformParamsObject));
        std::memcpy(mapped, &outputTransformParamsObject, sizeof(OutputTransformParamsObject));
        vulkanRHI->UnmapMemory(outputTransformParamsBufferMemory);

        vk::DescriptorImageInfo lutImageInfo;
        lutImageInfo.setImageView(renderResource->chromaticsResource.colorLUT.imageView)
            .setImageLayout(vk::ImageLayout::eGeneral);

        vk::DescriptorImageInfo reachTableInfo;
        reachTableInfo.setSampler(renderResource->sampler)
            .setImageView(reachMTable.imageView)
            .setImageLayout(vk::ImageLayout::eShaderReadOnlyOptimal);

        vk::DescriptorImageInfo cuspTableInfo;
        cuspTableInfo.setSampler(renderResource->sampler)
            .setImageView(gamutCuspTable.imageView)
            .setImageLayout(vk::ImageLayout::eShaderReadOnlyOptimal);

        vk::DescriptorImageInfo gammaTableInfo;
        gammaTableInfo.setSampler(renderResource->sampler)
            .setImageView(upperHullGammaTable.imageView)
            .setImageLayout(vk::ImageLayout::eShaderReadOnlyOptimal);

        vk::DescriptorBufferInfo paramsBufferInfo;
        paramsBufferInfo.setBuffer(outputTransformParamsBuffer)
            .setOffset(0)
            .setRange(sizeof(OutputTransformParamsObject));

        std::vector<vk::WriteDescriptorSet> writes(5);

        writes[0].setDstSet(descriptorSet)
            .setDstBinding(0)
            .setDescriptorCount(1)
            .setDescriptorType(vk::DescriptorType::eStorageImage)
            .setImageInfo(lutImageInfo);

        writes[1].setDstSet(descriptorSet)
            .setDstBinding(1)
            .setDescriptorCount(1)
            .setDescriptorType(vk::DescriptorType::eCombinedImageSampler)
            .setImageInfo(reachTableInfo);

        writes[2].setDstSet(descriptorSet)
            .setDstBinding(2)
            .setDescriptorCount(1)
            .setDescriptorType(vk::DescriptorType::eCombinedImageSampler)
            .setImageInfo(cuspTableInfo);

        writes[3].setDstSet(descriptorSet)
            .setDstBinding(3)
            .setDescriptorCount(1)
            .setDescriptorType(vk::DescriptorType::eCombinedImageSampler)
            .setImageInfo(gammaTableInfo);

        writes[4].setDstSet(descriptorSet)
            .setDstBinding(4)
            .setDescriptorCount(1)
            .setDescriptorType(vk::DescriptorType::eUniformBuffer)
            .setBufferInfo(paramsBufferInfo);

        vulkanRHI->UpdateDescriptorSets(writes, {});
    }

    void ACESPipeline::MakeOutputTransformParams()
    {
        const glm::vec3 XYZ_wReach = mul(AP1ToXYZMat, glm::vec3(referenceLuminance));
        const glm::vec3 XYZ_wLimit = mul(sRGBToXYZMat, glm::vec3(referenceLuminance));
        const float limitJMax = ACESTransform::YToJ(peakLuminance);
        std::vector<glm::vec3> gamutCuspTableData;

        MakeReachMTable(XYZ_wReach, limitJMax);
        MakeUniformHueGamutTable(XYZ_wReach, XYZ_wLimit, limitJMax, gamutCuspTableData);
        MakeUpperHullGammaTable(XYZ_wLimit, limitJMax, gamutCuspTableData);

        for (int c = 0; c != 3; ++c)
        {
            outputTransformParamsObject.LIMIT_RGB_TO_XYZ[c] = glm::vec4(sRGBToXYZMat[c], 0.0f);
            outputTransformParamsObject.LIMIT_XYZ_TO_RGB[c] = glm::vec4(XYZToSRGBMat[c], 0.0f);
        }
        outputTransformParamsObject.peakLuminance = peakLuminance;
    }

    void ACESPipeline::MakeReachMTable(const glm::vec3 &XYZ_w, float limitJMax)
    {
        std::vector<float> reachMTableData(paddedTableSize, 0.0f);

        for (int i = 0; i != tableSize; ++i)
        {
            const float hue = i * (hueLimit / tableSize);

            const auto outside = [&](float M) -> bool
            {
                const glm::vec3 rgb = ACESTransform::JMhToRGB(
                    glm::vec3(limitJMax, M, hue), XYZ_w, XYZToAP1Mat);

                return rgb.x < 0.0f || rgb.y < 0.0f || rgb.z < 0.0f;
            };

            constexpr float searchRange = 50.0f;
            constexpr float searchMaximum = 1300.0f;

            // Expand until the boundary is bracketed.
            float low = 0.0f;
            float high = searchRange;
            while (!outside(high) && high < searchMaximum)
            {
                low = high;
                high += searchRange;
            }

            // Refine. The upper bound is kept so the table stays conservative.
            while (high - low > 1e-2f)
            {
                const float mid = 0.5f * (low + high);
                if (outside(mid))
                {
                    high = mid;
                }
                else
                {
                    low = mid;
                }
            }

            reachMTableData[baseIndex + i] = high;
        }

        // Wrap around entries.
        reachMTableData[0] = reachMTableData[tableSize];
        reachMTableData[paddedTableSize - 1] = reachMTableData[baseIndex];

        TextureData textureData;
        textureData.width = static_cast<uint32_t>(paddedTableSize);
        textureData.height = 1;
        textureData.format = vk::Format::eR32Sfloat;
        textureData.pixels = reachMTableData.data();

        reachMTable = renderResource->CreateRHITexture(textureData);
    }

    void ACESPipeline::MakeUniformHueGamutTable(const glm::vec3 &XYZ_wReach, const glm::vec3 &XYZ_wLimit, float limitJMax, std::vector<glm::vec3> &gamutCuspTableData)
    {
        using CornerArray = std::array<glm::vec3, cuspCornerCount>;
        using CycleArray = std::array<glm::vec3, paddedCuspCornerCount>;

        // Corner values of the unit cube, generated in the order R Y G C B M so
        // that the hues rotate monotonically around the cube.
        const auto unitCubeCorner = [](uint32_t corner) -> glm::vec3
        {
            return glm::vec3(
                ((corner + 1) % cuspCornerCount) < 3 ? 1.0f : 0.0f,
                ((corner + 5) % cuspCornerCount) < 3 ? 1.0f : 0.0f,
                ((corner + 3) % cuspCornerCount) < 3 ? 1.0f : 0.0f);
        };

        // --- 1. corners of the reach (AP1) hull at J = limitJMax ------------
        CornerArray reachCorners{};
        for (uint32_t corner = 0; corner != cuspCornerCount; ++corner)
        {
            const glm::vec3 direction = unitCubeCorner(corner);

            // Scale the unit corner until its lightness reaches limitJMax.
            float low = 0.0f;
            float high = 1.0f;
            while (ACESTransform::RGBToJMh(high * direction, XYZ_wReach, AP1ToXYZMat).x < limitJMax &&
                   high < 1.0e4f)
            {
                high *= 2.0f;
            }

            while (high - low > 1.0e-4f)
            {
                const float mid = 0.5f * (low + high);
                if (ACESTransform::RGBToJMh(mid * direction, XYZ_wReach, AP1ToXYZMat).x < limitJMax)
                {
                    low = mid;
                }
                else
                {
                    high = mid;
                }
            }

            reachCorners[corner] = ACESTransform::RGBToJMh(high * direction, XYZ_wReach, AP1ToXYZMat);
        }

        // --- 2. corners of the limiting gamut cube --------------------------
        CornerArray limitRGB{};
        CornerArray limitJMh{};
        for (uint32_t corner = 0; corner != cuspCornerCount; ++corner)
        {
            limitRGB[corner] = (peakLuminance / referenceLuminance) * unitCubeCorner(corner);
            limitJMh[corner] = ACESTransform::RGBToJMh(limitRGB[corner], XYZ_wLimit, sRGBToXYZMat);
        }

        // --- 3. rotate both corner rings so the smallest hue comes first ----
        const auto smallestHueIndex = [](const CornerArray &corners) -> uint32_t
        {
            uint32_t result = 0;
            for (uint32_t i = 1; i != cuspCornerCount; ++i)
            {
                if (corners[i].z < corners[result].z)
                {
                    result = i;
                }
            }
            return result;
        };

        const auto rotateToCycle = [](uint32_t first,
                                      const CornerArray &source,
                                      CycleArray &destination,
                                      bool wrapHue)
        {
            for (uint32_t i = 0; i != cuspCornerCount; ++i)
            {
                destination[i + 1] = source[(i + first) % cuspCornerCount];
            }

            // Duplicate the ends so lookups never need a special case at 0/360.
            destination[0] = destination[cuspCornerCount];
            destination[paddedCuspCornerCount - 1] = destination[1];

            if (wrapHue)
            {
                // Push the duplicated entries outside [0, hueLimit) so the hue
                // values stay monotonic across the wrap around.
                destination[0].z -= hueLimit;
                destination[paddedCuspCornerCount - 1].z += hueLimit;
            }
        };

        CycleArray reachCycle{};
        rotateToCycle(smallestHueIndex(reachCorners), reachCorners, reachCycle, true);

        CycleArray limitRGBCycle{};
        CycleArray limitJMhCycle{};
        rotateToCycle(smallestHueIndex(limitJMh), limitRGB, limitRGBCycle, false);
        rotateToCycle(smallestHueIndex(limitJMh), limitJMh, limitJMhCycle, true);

        // --- 4. merge the corner hues into one sorted, de-duplicated list ---
        std::vector<float> cornerHues;
        cornerHues.reserve(maxSortedCornerCount);

        {
            uint32_t reachIdx = 1;
            uint32_t limitIdx = 1;

            while (reachIdx <= cuspCornerCount || limitIdx <= cuspCornerCount)
            {
                const bool hasReach = reachIdx <= cuspCornerCount;
                const bool hasLimit = limitIdx <= cuspCornerCount;

                const float reachHue = hasReach ? reachCycle[reachIdx].z
                                                : std::numeric_limits<float>::max();
                const float limitHue = hasLimit ? limitJMhCycle[limitIdx].z
                                                : std::numeric_limits<float>::max();

                if (hasReach && hasLimit && std::abs(reachHue - limitHue) < 1.0e-5f)
                {
                    cornerHues.push_back(reachHue);
                    ++reachIdx;
                    ++limitIdx;
                }
                else if (reachHue < limitHue)
                {
                    cornerHues.push_back(reachHue);
                    ++reachIdx;
                }
                else
                {
                    cornerHues.push_back(limitHue);
                    ++limitIdx;
                }
            }
        }

        // --- 5. build the 360 entry hue table -------------------------------
        // As uniform as possible, but every corner hue is pinned to the index
        // it would nominally occupy so the cusps are never interpolated across.
        const float idealSpacing = static_cast<float>(tableSize) / hueLimit;

        std::vector<uint32_t> nominalIndices(cornerHues.size(), 0);
        uint32_t minIndex = (cornerHues.front() == 0.0f) ? 0u : 1u;
        uint32_t lastIndex = 0;
        bool hasLastIndex = false;

        for (size_t k = 0; k != cornerHues.size(); ++k)
        {
            uint32_t index = static_cast<uint32_t>(std::lround(cornerHues[k] * idealSpacing));
            index = std::clamp(index, minIndex, tableSize - 1);

            if (hasLastIndex && lastIndex == index)
            {
                // Two corners landed on the same slot. Pull the previous entry
                // down if there is room, otherwise push this one up.
                if (k > 1 && nominalIndices[k - 2] != nominalIndices[k - 1] - 1)
                {
                    --nominalIndices[k - 1];
                }
                else
                {
                    ++index;
                }
            }

            nominalIndices[k] = std::min(index, tableSize - 1);
            minIndex = nominalIndices[k];
            lastIndex = minIndex;
            hasLastIndex = true;
        }

        std::vector<float> hueTable(paddedTableSize, 0.0f);

        const auto fillInterval = [&hueTable](uint32_t samples,
                                              float lower,
                                              float upper,
                                              uint32_t base)
        {
            if (samples == 0)
            {
                return;
            }

            const float delta = (upper - lower) / static_cast<float>(samples);
            for (uint32_t i = 0; i != samples; ++i)
            {
                hueTable[base + i] = lower + static_cast<float>(i) * delta;
            }
        };

        uint32_t totalSamples = 0;

        fillInterval(nominalIndices.front(), 0.0f, cornerHues.front(), totalSamples + 1);
        totalSamples += nominalIndices.front();

        for (size_t k = 1; k != cornerHues.size(); ++k)
        {
            const uint32_t samples = nominalIndices[k] - nominalIndices[k - 1];
            fillInterval(samples, cornerHues[k - 1], cornerHues[k], totalSamples + 1);
            totalSamples += samples;
        }

        fillInterval(tableSize - totalSamples, cornerHues.back(), hueLimit, totalSamples + 1);

        hueTable[0] = hueTable[tableSize] - hueLimit;
        hueTable[paddedTableSize - 1] = hueTable[1] + hueLimit;

        // --- 6. sample the limiting gamut cusp for every hue ----------------
        const auto findCuspForHue = [&](float hue) -> glm::vec3
        {
            uint32_t upperCorner = 1;
            for (uint32_t i = upperCorner; i != paddedCuspCornerCount; ++i)
            {
                if (limitJMhCycle[i].z > hue)
                {
                    upperCorner = i;
                    break;
                }
            }
            const uint32_t lowerCorner = upperCorner - 1;

            if (limitJMhCycle[lowerCorner].z == hue)
            {
                return glm::vec3(limitJMhCycle[lowerCorner].x, limitJMhCycle[lowerCorner].y, hue);
            }

            // Every point along the RGB cube edge between the two corners is a
            // valid cusp, so binary search the parameter until the hue matches.
            const glm::vec3 lowerRGB = limitRGBCycle[lowerCorner];
            const glm::vec3 upperRGB = limitRGBCycle[upperCorner];

            float lowerT = 0.0f;
            float upperT = 1.0f;

            while (upperT - lowerT > 1.0e-7f)
            {
                const float t = 0.5f * (lowerT + upperT);
                const glm::vec3 jmh = ACESTransform::RGBToJMh(
                    lerp(lowerRGB, upperRGB, t), XYZ_wLimit, sRGBToXYZMat);

                if (jmh.z < limitJMhCycle[lowerCorner].z)
                {
                    upperT = t;
                }
                else if (jmh.z >= limitJMhCycle[upperCorner].z)
                {
                    lowerT = t;
                }
                else if (jmh.z > hue)
                {
                    upperT = t;
                }
                else
                {
                    lowerT = t;
                }
            }

            const glm::vec3 jmh = ACESTransform::RGBToJMh(
                lerp(lowerRGB, upperRGB, 0.5f * (lowerT + upperT)), XYZ_wLimit, sRGBToXYZMat);

            // The shader inflates M by (1 + smoothM * smoothCusps) itself, so
            // the raw cusp is stored here.
            return glm::vec3(jmh.x, jmh.y, hue);
        };

        gamutCuspTableData.assign(paddedTableSize, glm::vec3(0.0f));

        for (uint32_t i = 0; i != tableSize; ++i)
        {
            gamutCuspTableData[baseIndex + i] = findCuspForHue(hueTable[baseIndex + i]);
        }

        // Wrap around entries.
        gamutCuspTableData[0] = gamutCuspTableData[tableSize];
        gamutCuspTableData[0].z = hueTable[0];

        gamutCuspTableData[paddedTableSize - 1] = gamutCuspTableData[baseIndex];
        gamutCuspTableData[paddedTableSize - 1].z = hueTable[paddedTableSize - 1];

        // --- 7. upload as a 3 wide, paddedTableSize tall scalar texture -----
        // Three columns: J, M and hue, one scalar per texel (the shader reads
        // column 0/1/2 via texelFetch(...).r). A single channel float format is
        // used because R32G32B32_SFLOAT is not guaranteed to support sampling,
        // linear filtering or transfer destinations.
        std::vector<float> pixels(static_cast<size_t>(paddedTableSize) * 3, 0.0f);
        for (uint32_t i = 0; i != paddedTableSize; ++i)
        {
            pixels[i * 3 + 0] = gamutCuspTableData[i].x;
            pixels[i * 3 + 1] = gamutCuspTableData[i].y;
            pixels[i * 3 + 2] = gamutCuspTableData[i].z;
        }

        TextureData textureData;
        textureData.width = 3;
        textureData.height = paddedTableSize;
        textureData.format = vk::Format::eR32Sfloat;
        textureData.pixels = pixels.data();

        gamutCuspTable = renderResource->CreateRHITexture(textureData);
    }

    void ACESPipeline::MakeUpperHullGammaTable(const glm::vec3 &XYZ_wLimit, float limitJMax, std::vector<glm::vec3> &gamutCuspTableData)
    {
        const float luminanceLimit = peakLuminance / referenceLuminance;

        // Tone scale derived parameters, mirroring ACESTonescale.comp.
        constexpr float normalisedWhite = 100.0f;
        constexpr float anchorOutput = 10.013f;   // c_d
        constexpr float greyShift = 0.14f;        // w_g

        const float logPeak = std::log10(peakLuminance / normalisedWhite);
        const float peakInOctaves = std::log(peakLuminance / normalisedWhite) / std::log(2.0f);
        const float anchor = anchorOutput / normalisedWhite * (1.0f + peakInOctaves * greyShift);
        const float midJ = ACESTransform::YToJ(anchor * 100.0f);

        // Gamut mapping constants, mirroring ACESOutputTransform.comp.
        constexpr float smoothCusps = 0.12f;
        constexpr float smoothM = 0.27f;
        constexpr float cuspMidBlend = 1.3f;
        constexpr float focusGainBlend = 0.3f;
        constexpr float focusAdjustGain = 0.55f;
        constexpr float focusDistance = 1.35f;
        constexpr float focusDistanceScaling = 1.75f;

        constexpr float gammaMinimum = 0.0f;
        constexpr float gammaMaximum = 5.0f;
        constexpr float gammaSearchStep = 0.4f;
        constexpr float gammaAccuracy = 1.0e-5f;

        constexpr int testCount = 5;
        constexpr float testPositions[testCount] = {0.01f, 0.1f, 0.5f, 0.8f, 0.99f};

        const float focusDist = focusDistance + focusDistance * focusDistanceScaling * logPeak;
        const float lowerHullGamma = 1.14f + 0.07f * logPeak;
        const float smoothing = std::max(0.000001f, smoothCusps);

        const auto solveJIntersect = [](float J, float M, float focusJ, float maxJ, float slopeGain) -> float
        {
            const float a = M / (focusJ * slopeGain);
            const float b = (J < focusJ)
                                ? 1.0f - M / slopeGain
                                : -(1.0f + M / slopeGain + maxJ * M / (focusJ * slopeGain));
            const float c = (J < focusJ)
                                ? -J
                                : maxJ * M / slopeGain + J;

            const float root = std::sqrt(b * b - 4.0f * a * c);

            return (J < focusJ) ? 2.0f * c / (-b - root) : 2.0f * c / (-b + root);
        };

        const auto compressionSlope = [](float intersectJ, float focusJ, float maxJ, float slopeGain) -> float
        {
            return (intersectJ < focusJ)
                       ? intersectJ * (intersectJ - focusJ) / (focusJ * slopeGain)
                       : (maxJ - intersectJ) * (intersectJ - focusJ) / (focusJ * slopeGain);
        };

        const auto getFocusGain = [&](float J, float cuspJ) -> float
        {
            const float threshold = lerp(cuspJ, limitJMax, focusGainBlend);
            if (J > threshold)
            {
                // Approximate inverse required above the threshold.
                const float gain = (limitJMax - threshold) / std::max(0.0001f, limitJMax - J);
                return std::pow(std::log10(gain), 1.0f / focusAdjustGain) + 1.0f;
            }

            return 1.0f;
        };

        const auto boundaryM = [&](const glm::vec2 &cusp,
                                   float gammaTop,
                                   float jIntersectSource,
                                   float slope,
                                   float jIntersectCusp) -> float
        {
            const float lower = jIntersectCusp *
                                std::pow(jIntersectSource / jIntersectCusp, 1.0f / lowerHullGamma) /
                                (cusp.x / cusp.y - slope);

            const float upper = cusp.y * (limitJMax - jIntersectCusp) *
                                std::pow((limitJMax - jIntersectSource) / (limitJMax - jIntersectCusp),
                                         1.0f / gammaTop) /
                                (slope * cusp.y + limitJMax - cusp.x);

            return cusp.y * smin(lower / cusp.y, upper / cusp.y, smoothing);
        };

        std::vector<float> gammaTable(paddedTableSize, 0.0f);

        for (uint32_t i = 0; i != tableSize; ++i)
        {
            const glm::vec3 cuspEntry = gamutCuspTableData[baseIndex + i];
            const float hue = cuspEntry.z;

            const float cuspJ = cuspEntry.x;
            const float cuspM = cuspEntry.y * (1.0f + smoothM * smoothing);

            const float focusJ = lerp(cuspJ, midJ, std::min(1.0f, cuspMidBlend - cuspJ / limitJMax));

            float jIntersectSource[testCount];
            float slopes[testCount];
            float jIntersectCusp[testCount];

            for (int k = 0; k != testCount; ++k)
            {
                const float testJ = lerp(cuspJ, limitJMax, testPositions[k]);
                const float slopeGain = limitJMax * focusDist * getFocusGain(testJ, cuspJ);

                jIntersectSource[k] = solveJIntersect(testJ, cuspM, focusJ, limitJMax, slopeGain);
                slopes[k] = compressionSlope(jIntersectSource[k], focusJ, limitJMax, slopeGain);
                jIntersectCusp[k] = solveJIntersect(cuspJ, cuspM, focusJ, limitJMax, slopeGain);
            }

            const glm::vec2 cusp{cuspJ, cuspM};

            const auto fits = [&](float gamma) -> bool
            {
                for (int k = 0; k != testCount; ++k)
                {
                    const float m = boundaryM(cusp, gamma, jIntersectSource[k], slopes[k], jIntersectCusp[k]);
                    const float j = jIntersectSource[k] + slopes[k] * m;

                    const glm::vec3 rgb = ACESTransform::JMhToRGB(glm::vec3(j, m, hue), XYZ_wLimit, XYZToSRGBMat);

                    if (rgb.x <= luminanceLimit && rgb.y <= luminanceLimit && rgb.z <= luminanceLimit)
                    {
                        return false;
                    }
                }

                return true;
            };

            float low = gammaMinimum;
            float high = low + gammaSearchStep;

            while (!fits(high) && high < gammaMaximum)
            {
                low = high;
                high += gammaSearchStep;
            }

            // Refine.
            while (high - low > gammaAccuracy)
            {
                const float mid = 0.5f * (low + high);
                if (fits(mid))
                {
                    high = mid;
                }
                else
                {
                    low = mid;
                }
            }

            gammaTable[baseIndex + i] = high;
        }

        gammaTable[0] = gammaTable[tableSize];
        gammaTable[paddedTableSize - 1] = gammaTable[baseIndex];

        TextureData textureData;
        textureData.width = paddedTableSize;
        textureData.height = 1;
        textureData.format = vk::Format::eR32Sfloat;
        textureData.pixels = gammaTable.data();

        upperHullGammaTable = renderResource->CreateRHITexture(textureData);
    }
}