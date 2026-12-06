#include "render/compute/ComputePipeline.hpp"

namespace XrayEngine
{
    void ComputePipeline::Initialize(const ComputePipelineInitInfo *initInfo)
    {
        vulkanRHI = initInfo->vulkanRHI;

        ACESPipelineInitInfo acesPipelineInitInfo;
        acesPipelineInitInfo.vulkanRHI = initInfo->vulkanRHI;
        acesPipelineInitInfo.renderResource = initInfo->renderResource;

        acesPipeline = std::make_shared<ACESPipeline>();
        acesPipeline->Initialize(&acesPipelineInitInfo);
    }

    void ComputePipeline::Quit()
    {
        if (acesPipeline)
        {
            acesPipeline->Quit();
            acesPipeline.reset();
        }
    }

    void ComputePipeline::Compute()
    {
        acesPipeline->Dispatch();
    }
}
