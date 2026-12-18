// GUCHEN - Vulkan render passes, graphics pipelines and swapchain management.
#include "renderer_impl.h"

#include "shaders_generated.h"

#include <android/log.h>

#include <algorithm>
#include <cstring>

#define GUCHEN_LOG_TAG "GuchenVk"
#define ALOGI(...) __android_log_print(ANDROID_LOG_INFO, GUCHEN_LOG_TAG, __VA_ARGS__)
#define ALOGW(...) __android_log_print(ANDROID_LOG_WARN, GUCHEN_LOG_TAG, __VA_ARGS__)
#define ALOGE(...) __android_log_print(ANDROID_LOG_ERROR, GUCHEN_LOG_TAG, __VA_ARGS__)

namespace guchen {

namespace {

VkPipelineShaderStageCreateInfo makeStage(VkShaderStageFlagBits stage, VkShaderModule module) {
    VkPipelineShaderStageCreateInfo ci{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO};
    ci.stage = stage;
    ci.module = module;
    ci.pName = "main";
    return ci;
}

VkPipelineVertexInputStateCreateInfo emptyVertexInput() {
    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    return vi;
}

VkPipelineInputAssemblyStateCreateInfo triangleList() {
    VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    ia.primitiveRestartEnable = VK_FALSE;
    return ia;
}

VkPipelineViewportStateCreateInfo dynamicViewportState() {
    VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    vp.viewportCount = 1;
    vp.scissorCount = 1;
    return vp;
}

VkPipelineRasterizationStateCreateInfo rasterizer(VkCullModeFlags cull) {
    VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    rs.depthClampEnable = VK_FALSE;
    rs.rasterizerDiscardEnable = VK_FALSE;
    rs.polygonMode = VK_POLYGON_MODE_FILL;
    rs.cullMode = cull;
    rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rs.depthBiasEnable = VK_FALSE;
    rs.lineWidth = 1.0f;
    return rs;
}

VkPipelineMultisampleStateCreateInfo multisample() {
    VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    ms.sampleShadingEnable = VK_FALSE;
    return ms;
}

VkPipelineDepthStencilStateCreateInfo depthState(bool test, bool write, VkCompareOp op) {
    VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    ds.depthTestEnable = test ? VK_TRUE : VK_FALSE;
    ds.depthWriteEnable = write ? VK_TRUE : VK_FALSE;
    ds.depthCompareOp = op;
    ds.depthBoundsTestEnable = VK_FALSE;
    ds.stencilTestEnable = VK_FALSE;
    return ds;
}

VkPipelineColorBlendAttachmentState blendAttachment(bool enable, bool alphaBlend) {
    VkPipelineColorBlendAttachmentState a{};
    a.blendEnable = enable ? VK_TRUE : VK_FALSE;
    a.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
    a.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    a.colorBlendOp = VK_BLEND_OP_ADD;
    if (alphaBlend) {
        a.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        a.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        a.alphaBlendOp = VK_BLEND_OP_ADD;
    } else {
        a.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        a.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
        a.alphaBlendOp = VK_BLEND_OP_ADD;
    }
    a.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT |
                       VK_COLOR_COMPONENT_A_BIT;
    return a;
}

VkPipelineColorBlendStateCreateInfo colorBlend(const VkPipelineColorBlendAttachmentState* att) {
    VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    cb.logicOpEnable = VK_FALSE;
    cb.attachmentCount = 1;
    cb.pAttachments = att;
    return cb;
}

VkPipelineDynamicStateCreateInfo dynamicState(const VkDynamicState* states, uint32_t count) {
    VkPipelineDynamicStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    ds.dynamicStateCount = count;
    ds.pDynamicStates = states;
    return ds;
}

bool supportsFormat(VkPhysicalDevice pd, VkFormat fmt, VkFormatFeatureFlags wanted) {
    VkFormatProperties fp{};
    vkGetPhysicalDeviceFormatProperties(pd, fmt, &fp);
    return (fp.optimalTilingFeatures & wanted) == wanted;
}

}  // namespace

// ---------------------------------------------------------------------------------------------
// Shader modules
// ---------------------------------------------------------------------------------------------

VkShaderModule Renderer::Impl::makeShader(const uint32_t* code, size_t byteSize) {
    VkShaderModuleCreateInfo ci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    ci.codeSize = byteSize;
    ci.pCode = code;
    VkShaderModule module = VK_NULL_HANDLE;
    if (vkCreateShaderModule(device, &ci, nullptr, &module) != VK_SUCCESS) {
        ALOGE("vkCreateShaderModule failed (%zu bytes)", byteSize);
        return VK_NULL_HANDLE;
    }
    return module;
}

// ---------------------------------------------------------------------------------------------
// Render passes
// ---------------------------------------------------------------------------------------------

VkRenderPass Renderer::Impl::createSceneRenderPass() {
    VkAttachmentDescription att[2]{};
    att[0].format = sceneFormat;
    att[0].samples = VK_SAMPLE_COUNT_1_BIT;
    att[0].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    att[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    att[0].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    att[0].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    att[0].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    att[0].finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

    att[1].format = depthFormat;
    att[1].samples = VK_SAMPLE_COUNT_1_BIT;
    att[1].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    att[1].storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    att[1].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    att[1].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    att[1].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    att[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

    VkAttachmentReference colorRef{};
    colorRef.attachment = 0;
    colorRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    VkAttachmentReference depthRef{};
    depthRef.attachment = 1;
    depthRef.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

    VkSubpassDescription sub{};
    sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    sub.colorAttachmentCount = 1;
    sub.pColorAttachments = &colorRef;
    sub.pDepthStencilAttachment = &depthRef;

    VkSubpassDependency deps[2]{};
    deps[0].srcSubpass = VK_SUBPASS_EXTERNAL;
    deps[0].dstSubpass = 0;
    deps[0].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    deps[0].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    deps[0].srcAccessMask = 0;
    deps[0].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    deps[1].srcSubpass = 0;
    deps[1].dstSubpass = VK_SUBPASS_EXTERNAL;
    deps[1].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    deps[1].dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    deps[1].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    deps[1].dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

    VkRenderPassCreateInfo rpci{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    rpci.attachmentCount = 2;
    rpci.pAttachments = att;
    rpci.subpassCount = 1;
    rpci.pSubpasses = &sub;
    rpci.dependencyCount = 2;
    rpci.pDependencies = deps;
    VkRenderPass rp = VK_NULL_HANDLE;
    if (vkCreateRenderPass(device, &rpci, nullptr, &rp) != VK_SUCCESS) {
        ALOGE("scene render pass creation failed");
        return VK_NULL_HANDLE;
    }
    return rp;
}

VkRenderPass Renderer::Impl::createSwapRenderPass() {
    VkAttachmentDescription att{};
    att.format = swapFormat;
    att.samples = VK_SAMPLE_COUNT_1_BIT;
    att.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    att.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    att.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    att.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    att.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    att.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

    VkAttachmentReference colorRef{};
    colorRef.attachment = 0;
    colorRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkSubpassDescription sub{};
    sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    sub.colorAttachmentCount = 1;
    sub.pColorAttachments = &colorRef;

    VkSubpassDependency dep{};
    dep.srcSubpass = VK_SUBPASS_EXTERNAL;
    dep.dstSubpass = 0;
    dep.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dep.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dep.srcAccessMask = 0;
    dep.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

    VkRenderPassCreateInfo rpci{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    rpci.attachmentCount = 1;
    rpci.pAttachments = &att;
    rpci.subpassCount = 1;
    rpci.pSubpasses = &sub;
    rpci.dependencyCount = 1;
    rpci.pDependencies = &dep;
    VkRenderPass rp = VK_NULL_HANDLE;
    if (vkCreateRenderPass(device, &rpci, nullptr, &rp) != VK_SUCCESS) {
        ALOGE("swapchain render pass creation failed");
        return VK_NULL_HANDLE;
    }
    return rp;
}

// ---------------------------------------------------------------------------------------------
// Pipelines
// ---------------------------------------------------------------------------------------------

VkPipeline Renderer::Impl::createSkyPipeline() {
    VkShaderModule vs = makeShader(kSkyVertSpv, kSkyVertSpvSize);
    VkShaderModule fs = makeShader(kSkyFragSpv, kSkyFragSpvSize);
    if (!vs || !fs) {
        if (vs) vkDestroyShaderModule(device, vs, nullptr);
        if (fs) vkDestroyShaderModule(device, fs, nullptr);
        return VK_NULL_HANDLE;
    }
    VkPipelineShaderStageCreateInfo stages[2] = {
        makeStage(VK_SHADER_STAGE_VERTEX_BIT, vs),
        makeStage(VK_SHADER_STAGE_FRAGMENT_BIT, fs),
    };
    VkPipelineVertexInputStateCreateInfo vi = emptyVertexInput();
    VkPipelineInputAssemblyStateCreateInfo ia = triangleList();
    VkPipelineViewportStateCreateInfo vp = dynamicViewportState();
    VkPipelineRasterizationStateCreateInfo rs = rasterizer(VK_CULL_MODE_NONE);
    VkPipelineMultisampleStateCreateInfo ms = multisample();
    VkPipelineDepthStencilStateCreateInfo ds = depthState(false, false, VK_COMPARE_OP_ALWAYS);
    VkPipelineColorBlendAttachmentState cbAtt = blendAttachment(false, false);
    VkPipelineColorBlendStateCreateInfo cb = colorBlend(&cbAtt);
    const VkDynamicState dynStates[2] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dyn = dynamicState(dynStates, 2);

    VkGraphicsPipelineCreateInfo pci{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    pci.stageCount = 2;
    pci.pStages = stages;
    pci.pVertexInputState = &vi;
    pci.pInputAssemblyState = &ia;
    pci.pViewportState = &vp;
    pci.pRasterizationState = &rs;
    pci.pMultisampleState = &ms;
    pci.pDepthStencilState = &ds;
    pci.pColorBlendState = &cb;
    pci.pDynamicState = &dyn;
    pci.layout = pipelineLayout;
    pci.renderPass = sceneRenderPass;
    pci.subpass = 0;
    VkPipeline pipe = VK_NULL_HANDLE;
    const VkResult res = vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &pci, nullptr, &pipe);
    vkDestroyShaderModule(device, vs, nullptr);
    vkDestroyShaderModule(device, fs, nullptr);
    if (res != VK_SUCCESS) {
        ALOGE("sky pipeline creation failed (%d)", static_cast<int>(res));
        return VK_NULL_HANDLE;
    }
    return pipe;
}

VkPipeline Renderer::Impl::createWorldPipeline() {
    VkShaderModule vs = makeShader(kWorldVertSpv, kWorldVertSpvSize);
    VkShaderModule fs = makeShader(kWorldFragSpv, kWorldFragSpvSize);
    if (!vs || !fs) {
        if (vs) vkDestroyShaderModule(device, vs, nullptr);
        if (fs) vkDestroyShaderModule(device, fs, nullptr);
        return VK_NULL_HANDLE;
    }
    VkPipelineShaderStageCreateInfo stages[2] = {
        makeStage(VK_SHADER_STAGE_VERTEX_BIT, vs),
        makeStage(VK_SHADER_STAGE_FRAGMENT_BIT, fs),
    };

    VkVertexInputBindingDescription binding{};
    binding.binding = 0;
    binding.stride = sizeof(Vertex);
    binding.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;

    VkVertexInputAttributeDescription attrs[4]{};
    attrs[0].location = 0;
    attrs[0].binding = 0;
    attrs[0].format = VK_FORMAT_R32G32B32_SFLOAT;
    attrs[0].offset = 0;
    attrs[1].location = 1;
    attrs[1].binding = 0;
    attrs[1].format = VK_FORMAT_R8G8B8A8_SNORM;
    attrs[1].offset = 12;
    attrs[2].location = 2;
    attrs[2].binding = 0;
    attrs[2].format = VK_FORMAT_R8G8B8A8_UNORM;
    attrs[2].offset = 16;
    attrs[3].location = 3;
    attrs[3].binding = 0;
    attrs[3].format = VK_FORMAT_R8_UNORM;
    attrs[3].offset = 20;

    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    vi.vertexBindingDescriptionCount = 1;
    vi.pVertexBindingDescriptions = &binding;
    vi.vertexAttributeDescriptionCount = 4;
    vi.pVertexAttributeDescriptions = attrs;

    VkPipelineInputAssemblyStateCreateInfo ia = triangleList();
    VkPipelineViewportStateCreateInfo vp = dynamicViewportState();
    VkPipelineRasterizationStateCreateInfo rs = rasterizer(VK_CULL_MODE_NONE);
    VkPipelineMultisampleStateCreateInfo ms = multisample();
    VkPipelineDepthStencilStateCreateInfo ds = depthState(true, true, VK_COMPARE_OP_LESS_OR_EQUAL);
    VkPipelineColorBlendAttachmentState cbAtt = blendAttachment(false, false);
    VkPipelineColorBlendStateCreateInfo cb = colorBlend(&cbAtt);
    const VkDynamicState dynStates[2] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dyn = dynamicState(dynStates, 2);

    VkGraphicsPipelineCreateInfo pci{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    pci.stageCount = 2;
    pci.pStages = stages;
    pci.pVertexInputState = &vi;
    pci.pInputAssemblyState = &ia;
    pci.pViewportState = &vp;
    pci.pRasterizationState = &rs;
    pci.pMultisampleState = &ms;
    pci.pDepthStencilState = &ds;
    pci.pColorBlendState = &cb;
    pci.pDynamicState = &dyn;
    pci.layout = pipelineLayout;
    pci.renderPass = sceneRenderPass;
    pci.subpass = 0;
    VkPipeline pipe = VK_NULL_HANDLE;
    const VkResult res = vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &pci, nullptr, &pipe);
    vkDestroyShaderModule(device, vs, nullptr);
    vkDestroyShaderModule(device, fs, nullptr);
    if (res != VK_SUCCESS) {
        ALOGE("world pipeline creation failed (%d)", static_cast<int>(res));
        return VK_NULL_HANDLE;
    }
    return pipe;
}

VkPipeline Renderer::Impl::createPostPipeline() {
    VkShaderModule vs = makeShader(kPostVertSpv, kPostVertSpvSize);
    VkShaderModule fs = makeShader(kPostFragSpv, kPostFragSpvSize);
    if (!vs || !fs) {
        if (vs) vkDestroyShaderModule(device, vs, nullptr);
        if (fs) vkDestroyShaderModule(device, fs, nullptr);
        return VK_NULL_HANDLE;
    }
    VkPipelineShaderStageCreateInfo stages[2] = {
        makeStage(VK_SHADER_STAGE_VERTEX_BIT, vs),
        makeStage(VK_SHADER_STAGE_FRAGMENT_BIT, fs),
    };
    VkPipelineVertexInputStateCreateInfo vi = emptyVertexInput();
    VkPipelineInputAssemblyStateCreateInfo ia = triangleList();
    VkPipelineViewportStateCreateInfo vp = dynamicViewportState();
    VkPipelineRasterizationStateCreateInfo rs = rasterizer(VK_CULL_MODE_NONE);
    VkPipelineMultisampleStateCreateInfo ms = multisample();
    VkPipelineDepthStencilStateCreateInfo ds = depthState(false, false, VK_COMPARE_OP_ALWAYS);
    VkPipelineColorBlendAttachmentState cbAtt = blendAttachment(false, false);
    VkPipelineColorBlendStateCreateInfo cb = colorBlend(&cbAtt);
    const VkDynamicState dynStates[2] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dyn = dynamicState(dynStates, 2);

    VkGraphicsPipelineCreateInfo pci{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    pci.stageCount = 2;
    pci.pStages = stages;
    pci.pVertexInputState = &vi;
    pci.pInputAssemblyState = &ia;
    pci.pViewportState = &vp;
    pci.pRasterizationState = &rs;
    pci.pMultisampleState = &ms;
    pci.pDepthStencilState = &ds;
    pci.pColorBlendState = &cb;
    pci.pDynamicState = &dyn;
    pci.layout = pipelineLayout;
    pci.renderPass = swapRenderPass;
    pci.subpass = 0;
    VkPipeline pipe = VK_NULL_HANDLE;
    const VkResult res = vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &pci, nullptr, &pipe);
    vkDestroyShaderModule(device, vs, nullptr);
    vkDestroyShaderModule(device, fs, nullptr);
    if (res != VK_SUCCESS) {
        ALOGE("post pipeline creation failed (%d)", static_cast<int>(res));
        return VK_NULL_HANDLE;
    }
    return pipe;
}

VkPipeline Renderer::Impl::createUiPipeline() {
    VkShaderModule vs = makeShader(kUiVertSpv, kUiVertSpvSize);
    VkShaderModule fs = makeShader(kUiFragSpv, kUiFragSpvSize);
    if (!vs || !fs) {
        if (vs) vkDestroyShaderModule(device, vs, nullptr);
        if (fs) vkDestroyShaderModule(device, fs, nullptr);
        return VK_NULL_HANDLE;
    }
    VkPipelineShaderStageCreateInfo stages[2] = {
        makeStage(VK_SHADER_STAGE_VERTEX_BIT, vs),
        makeStage(VK_SHADER_STAGE_FRAGMENT_BIT, fs),
    };

    VkVertexInputBindingDescription binding{};
    binding.binding = 0;
    binding.stride = sizeof(UiVertex);
    binding.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;

    VkVertexInputAttributeDescription attrs[3]{};
    attrs[0].location = 0;
    attrs[0].binding = 0;
    attrs[0].format = VK_FORMAT_R32G32_SFLOAT;
    attrs[0].offset = 0;
    attrs[1].location = 1;
    attrs[1].binding = 0;
    attrs[1].format = VK_FORMAT_R32G32_SFLOAT;
    attrs[1].offset = 8;
    attrs[2].location = 2;
    attrs[2].binding = 0;
    attrs[2].format = VK_FORMAT_R32G32B32A32_SFLOAT;
    attrs[2].offset = 16;

    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    vi.vertexBindingDescriptionCount = 1;
    vi.pVertexBindingDescriptions = &binding;
    vi.vertexAttributeDescriptionCount = 3;
    vi.pVertexAttributeDescriptions = attrs;

    VkPipelineInputAssemblyStateCreateInfo ia = triangleList();
    VkPipelineViewportStateCreateInfo vp = dynamicViewportState();
    VkPipelineRasterizationStateCreateInfo rs = rasterizer(VK_CULL_MODE_NONE);
    VkPipelineMultisampleStateCreateInfo ms = multisample();
    VkPipelineDepthStencilStateCreateInfo ds = depthState(false, false, VK_COMPARE_OP_ALWAYS);
    VkPipelineColorBlendAttachmentState cbAtt = blendAttachment(true, true);
    VkPipelineColorBlendStateCreateInfo cb = colorBlend(&cbAtt);
    const VkDynamicState dynStates[2] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dyn = dynamicState(dynStates, 2);

    VkGraphicsPipelineCreateInfo pci{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    pci.stageCount = 2;
    pci.pStages = stages;
    pci.pVertexInputState = &vi;
    pci.pInputAssemblyState = &ia;
    pci.pViewportState = &vp;
    pci.pRasterizationState = &rs;
    pci.pMultisampleState = &ms;
    pci.pDepthStencilState = &ds;
    pci.pColorBlendState = &cb;
    pci.pDynamicState = &dyn;
    pci.layout = pipelineLayout;
    pci.renderPass = swapRenderPass;
    pci.subpass = 0;
    VkPipeline pipe = VK_NULL_HANDLE;
    const VkResult res = vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &pci, nullptr, &pipe);
    vkDestroyShaderModule(device, vs, nullptr);
    vkDestroyShaderModule(device, fs, nullptr);
    if (res != VK_SUCCESS) {
        ALOGE("UI pipeline creation failed (%d)", static_cast<int>(res));
        return VK_NULL_HANDLE;
    }
    return pipe;
}

bool Renderer::Impl::createSwapPipelines() {
    if (swapRenderPass == VK_NULL_HANDLE) return false;
    postPipeline = createPostPipeline();
    uiPipeline = createUiPipeline();
    return postPipeline != VK_NULL_HANDLE && uiPipeline != VK_NULL_HANDLE;
}

bool Renderer::Impl::createSceneResources() {
    // Pick a colour format supported for both colour attachment and sampling.
    const VkFormatFeatureFlags wanted = VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT;
    const VkFormat colorCandidates[] = {VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_B8G8R8A8_UNORM, VK_FORMAT_A8B8G8R8_UNORM_PACK32};
    sceneFormat = VK_FORMAT_UNDEFINED;
    for (VkFormat f : colorCandidates) {
        if (supportsFormat(physical, f, wanted)) { sceneFormat = f; break; }
    }
    if (sceneFormat == VK_FORMAT_UNDEFINED) {
        ALOGE("no supported colour format for offscreen scene target");
        return false;
    }

    const VkFormatFeatureFlags depthWanted = VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT;
    const VkFormat depthCandidates[] = {VK_FORMAT_D24_UNORM_S8_UINT, VK_FORMAT_D32_SFLOAT,
                                        VK_FORMAT_D16_UNORM, VK_FORMAT_D16_UNORM_S8_UINT};
    depthFormat = VK_FORMAT_UNDEFINED;
    for (VkFormat f : depthCandidates) {
        if (supportsFormat(physical, f, depthWanted)) { depthFormat = f; break; }
    }
    if (depthFormat == VK_FORMAT_UNDEFINED) {
        ALOGE("no supported depth format for offscreen scene target");
        return false;
    }

    sceneRenderPass = createSceneRenderPass();
    if (sceneRenderPass == VK_NULL_HANDLE) return false;
    skyPipeline = createSkyPipeline();
    if (skyPipeline == VK_NULL_HANDLE) return false;
    worldPipeline = createWorldPipeline();
    if (worldPipeline == VK_NULL_HANDLE) return false;
    return true;
}

// ---------------------------------------------------------------------------------------------
// Swapchain
// ---------------------------------------------------------------------------------------------

void Renderer::Impl::destroySwapchainResources() {
    swapchainReady = false;
    if (device == VK_NULL_HANDLE) {
        swapImages.clear();
        swapViews.clear();
        swapFramebuffers.clear();
        renderSemaphores.clear();
        swapRenderPass = VK_NULL_HANDLE;
        postPipeline = VK_NULL_HANDLE;
        uiPipeline = VK_NULL_HANDLE;
        swapchain = VK_NULL_HANDLE;
        return;
    }
    for (VkFramebuffer fb : swapFramebuffers) {
        if (fb != VK_NULL_HANDLE) vkDestroyFramebuffer(device, fb, nullptr);
    }
    swapFramebuffers.clear();
    for (VkImageView v : swapViews) {
        if (v != VK_NULL_HANDLE) vkDestroyImageView(device, v, nullptr);
    }
    swapViews.clear();
    swapImages.clear();
    if (postPipeline != VK_NULL_HANDLE) { vkDestroyPipeline(device, postPipeline, nullptr); postPipeline = VK_NULL_HANDLE; }
    if (uiPipeline != VK_NULL_HANDLE) { vkDestroyPipeline(device, uiPipeline, nullptr); uiPipeline = VK_NULL_HANDLE; }
    if (swapRenderPass != VK_NULL_HANDLE) { vkDestroyRenderPass(device, swapRenderPass, nullptr); swapRenderPass = VK_NULL_HANDLE; }
    for (VkSemaphore s : renderSemaphores) {
        if (s != VK_NULL_HANDLE) vkDestroySemaphore(device, s, nullptr);
    }
    renderSemaphores.clear();
    if (swapchain != VK_NULL_HANDLE) {
        vkDestroySwapchainKHR(device, swapchain, nullptr);
        swapchain = VK_NULL_HANDLE;
    }
}

bool Renderer::Impl::recreateSwapchain() {
    if (device == VK_NULL_HANDLE || surface == VK_NULL_HANDLE) return false;
    vkDeviceWaitIdle(device);

    VkSurfaceCapabilitiesKHR caps{};
    VkResult res = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical, surface, &caps);
    if (res != VK_SUCCESS) {
        ALOGW("vkGetPhysicalDeviceSurfaceCapabilitiesKHR failed (%d)", static_cast<int>(res));
        return false;
    }
    if (caps.currentExtent.width == 0 || caps.currentExtent.height == 0) return false;

    uint32_t formatCount = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(physical, surface, &formatCount, nullptr);
    if (formatCount == 0) return false;
    std::vector<VkSurfaceFormatKHR> formats(formatCount);
    vkGetPhysicalDeviceSurfaceFormatsKHR(physical, surface, &formatCount, formats.data());
    VkSurfaceFormatKHR chosen = formats[0];
    bool found = false;
    const VkFormat preferred[] = {VK_FORMAT_B8G8R8A8_UNORM, VK_FORMAT_R8G8B8A8_UNORM,
                                  VK_FORMAT_B8G8R8A8_SRGB, VK_FORMAT_R8G8B8A8_SRGB};
    for (VkFormat want : preferred) {
        for (const VkSurfaceFormatKHR& f : formats) {
            if (f.format == want) {
                chosen = f;
                found = true;
                break;
            }
        }
        if (found) break;
    }

    VkExtent2D extent = caps.currentExtent;
    if (extent.width == 0xFFFFFFFFu || extent.height == 0xFFFFFFFFu) return false;
    extent.width = std::max(caps.minImageExtent.width, std::min(caps.maxImageExtent.width, extent.width));
    extent.height = std::max(caps.minImageExtent.height, std::min(caps.maxImageExtent.height, extent.height));
    if (extent.width == 0 || extent.height == 0) return false;

    uint32_t imageCount = caps.minImageCount + 1;
    if (caps.maxImageCount > 0 && imageCount > caps.maxImageCount) imageCount = caps.maxImageCount;

    destroySwapchainResources();

    VkSwapchainCreateInfoKHR sci{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    sci.surface = surface;
    sci.minImageCount = imageCount;
    sci.imageFormat = chosen.format;
    sci.imageColorSpace = chosen.colorSpace;
    sci.imageExtent = extent;
    sci.imageArrayLayers = 1;
    sci.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    sci.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    // Let the Android compositor handle display rotation. currentExtent is already the logical
    // window size in the current orientation (landscape on a portrait-natural phone), and touch
    // events arrive in that same coordinate space. Claiming pre-rotation with currentTransform
    // without rotating the scene/UI in clip space makes the image appear sideways and misaligns
    // every tap, so request IDENTITY here.
    sci.preTransform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
    sci.compositeAlpha = (caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR)
                             ? VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR
                             : VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
    sci.presentMode = VK_PRESENT_MODE_FIFO_KHR;
    sci.clipped = VK_TRUE;
    sci.oldSwapchain = VK_NULL_HANDLE;

    res = vkCreateSwapchainKHR(device, &sci, nullptr, &swapchain);
    if (res != VK_SUCCESS) {
        ALOGE("vkCreateSwapchainKHR failed (%d)", static_cast<int>(res));
        swapchain = VK_NULL_HANDLE;
        return false;
    }

    uint32_t actualCount = 0;
    vkGetSwapchainImagesKHR(device, swapchain, &actualCount, nullptr);
    if (actualCount == 0) {
        destroySwapchainResources();
        return false;
    }
    swapImages.resize(actualCount);
    vkGetSwapchainImagesKHR(device, swapchain, &actualCount, swapImages.data());
    swapImages.resize(actualCount);

    swapViews.resize(actualCount, VK_NULL_HANDLE);
    swapFramebuffers.resize(actualCount, VK_NULL_HANDLE);
    for (uint32_t i = 0; i < actualCount; ++i) {
        VkImageViewCreateInfo vci{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        vci.image = swapImages[i];
        vci.viewType = VK_IMAGE_VIEW_TYPE_2D;
        vci.format = chosen.format;
        vci.components.r = VK_COMPONENT_SWIZZLE_IDENTITY;
        vci.components.g = VK_COMPONENT_SWIZZLE_IDENTITY;
        vci.components.b = VK_COMPONENT_SWIZZLE_IDENTITY;
        vci.components.a = VK_COMPONENT_SWIZZLE_IDENTITY;
        vci.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        vci.subresourceRange.baseMipLevel = 0;
        vci.subresourceRange.levelCount = 1;
        vci.subresourceRange.baseArrayLayer = 0;
        vci.subresourceRange.layerCount = 1;
        if (vkCreateImageView(device, &vci, nullptr, &swapViews[i]) != VK_SUCCESS) {
            destroySwapchainResources();
            return false;
        }
    }

    renderSemaphores.resize(actualCount, VK_NULL_HANDLE);
    VkSemaphoreCreateInfo semci{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    for (uint32_t i = 0; i < actualCount; ++i) {
        if (vkCreateSemaphore(device, &semci, nullptr, &renderSemaphores[i]) != VK_SUCCESS) {
            destroySwapchainResources();
            return false;
        }
    }

    swapFormat = chosen.format;
    swapExtent = extent;
    swapRenderPass = createSwapRenderPass();
    if (swapRenderPass == VK_NULL_HANDLE) {
        destroySwapchainResources();
        return false;
    }
    if (!createSwapPipelines()) {
        destroySwapchainResources();
        return false;
    }
    for (uint32_t i = 0; i < actualCount; ++i) {
        VkImageView attachments[1] = {swapViews[i]};
        VkFramebufferCreateInfo fbci{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
        fbci.renderPass = swapRenderPass;
        fbci.attachmentCount = 1;
        fbci.pAttachments = attachments;
        fbci.width = extent.width;
        fbci.height = extent.height;
        fbci.layers = 1;
        if (vkCreateFramebuffer(device, &fbci, nullptr, &swapFramebuffers[i]) != VK_SUCCESS) {
            destroySwapchainResources();
            return false;
        }
    }

    swapchainReady = true;
    ALOGI("swapchain: %ux%u format=%d images=%u", extent.width, extent.height,
          static_cast<int>(chosen.format), actualCount);
    return true;
}

}  // namespace guchen
