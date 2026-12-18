// GUCHEN - Vulkan renderer resources: HUD atlas upload, descriptor updates, offscreen scene
// target, host-visible vertex buffers, baked world upload and teardown.
#include "renderer_impl.h"

#include <android/log.h>

#include <algorithm>
#include <cstring>

#define GUCHEN_LOG_TAG "GuchenVk"
#define ALOGI(...) __android_log_print(ANDROID_LOG_INFO, GUCHEN_LOG_TAG, __VA_ARGS__)
#define ALOGE(...) __android_log_print(ANDROID_LOG_ERROR, GUCHEN_LOG_TAG, __VA_ARGS__)

namespace guchen {

bool Renderer::Impl::uploadAtlasTexture() {
    std::vector<uint8_t> pixels;
    UiCanvas::buildAtlas(pixels);
    const VkDeviceSize bytes = static_cast<VkDeviceSize>(pixels.size());
    if (!createImage2D(kAtlasWidth, kAtlasHeight, VK_FORMAT_R8G8B8A8_UNORM,
                       VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                       atlasImage, atlasMem, atlasView, VK_IMAGE_ASPECT_COLOR_BIT)) return false;

    VkBuffer staging = VK_NULL_HANDLE;
    VkDeviceMemory stagingMem = VK_NULL_HANDLE;
    void* mapped = nullptr;
    if (!createBuffer(bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                      VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                      staging, stagingMem, &mapped)) return false;
    std::memcpy(mapped, pixels.data(), pixels.size());

    bool ok = beginOneTime();
    if (ok) {
        VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
        b.srcAccessMask = 0;
        b.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        b.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        b.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        b.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        b.image = atlasImage;
        b.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        b.subresourceRange.baseMipLevel = 0;
        b.subresourceRange.levelCount = 1;
        b.subresourceRange.baseArrayLayer = 0;
        b.subresourceRange.layerCount = 1;
        vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                             0, 0, nullptr, 0, nullptr, 1, &b);
        VkBufferImageCopy region{};
        region.bufferOffset = 0;
        region.bufferRowLength = 0;
        region.bufferImageHeight = 0;
        region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        region.imageSubresource.mipLevel = 0;
        region.imageSubresource.baseArrayLayer = 0;
        region.imageSubresource.layerCount = 1;
        region.imageOffset = {0, 0, 0};
        region.imageExtent = {kAtlasWidth, kAtlasHeight, 1};
        vkCmdCopyBufferToImage(cmd, staging, atlasImage, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
        b.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        b.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        b.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        b.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                             0, 0, nullptr, 0, nullptr, 1, &b);
        ok = endOneTimeAndWait();
    }
    destroyBuffer(staging, stagingMem);
    return ok;
}

void Renderer::Impl::updateDescriptorSet() {
    if (descSet == VK_NULL_HANDLE || sceneColorView == VK_NULL_HANDLE || atlasView == VK_NULL_HANDLE) return;
    VkDescriptorBufferInfo bufInfo{};
    bufInfo.buffer = ubo;
    bufInfo.offset = 0;
    bufInfo.range = sizeof(SceneUniforms);
    VkDescriptorImageInfo sceneInfo{};
    sceneInfo.sampler = sceneSampler;
    sceneInfo.imageView = sceneColorView;
    sceneInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    VkDescriptorImageInfo atlasInfo{};
    atlasInfo.sampler = atlasSampler;
    atlasInfo.imageView = atlasView;
    atlasInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

    VkWriteDescriptorSet writes[3]{};
    writes[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    writes[0].dstSet = descSet;
    writes[0].dstBinding = 0;
    writes[0].descriptorCount = 1;
    writes[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    writes[0].pBufferInfo = &bufInfo;
    writes[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    writes[1].dstSet = descSet;
    writes[1].dstBinding = 1;
    writes[1].descriptorCount = 1;
    writes[1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    writes[1].pImageInfo = &sceneInfo;
    writes[2].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    writes[2].dstSet = descSet;
    writes[2].dstBinding = 2;
    writes[2].descriptorCount = 1;
    writes[2].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    writes[2].pImageInfo = &atlasInfo;
    vkUpdateDescriptorSets(device, 3, writes, 0, nullptr);
}

void Renderer::Impl::destroySceneTarget() {
    if (device == VK_NULL_HANDLE) return;
    if (sceneFramebuffer != VK_NULL_HANDLE) {
        vkDestroyFramebuffer(device, sceneFramebuffer, nullptr);
        sceneFramebuffer = VK_NULL_HANDLE;
    }
    destroyImage(sceneColor, sceneColorMem, sceneColorView);
    destroyImage(depthImage, depthMem, depthView);
    sceneW = 0;
    sceneH = 0;
    sceneQuality = -1;
}

bool Renderer::Impl::createSceneTarget(uint32_t width, uint32_t height) {
    if (sceneRenderPass == VK_NULL_HANDLE) return false;
    if (device != VK_NULL_HANDLE) vkDeviceWaitIdle(device);
    destroySceneTarget();
    if (width < 16) width = 16;
    if (height < 16) height = 16;

    const VkImageUsageFlags sceneUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    if (!createImage2D(width, height, sceneFormat, sceneUsage, sceneColor, sceneColorMem, sceneColorView,
                       VK_IMAGE_ASPECT_COLOR_BIT)) {
        ALOGE("scene colour image creation failed");
        return false;
    }
    const bool hasStencil = (depthFormat == VK_FORMAT_D24_UNORM_S8_UINT || depthFormat == VK_FORMAT_D32_SFLOAT_S8_UINT);
    const VkImageAspectFlags depthAspect = hasStencil ? (VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT)
                                                      : VK_IMAGE_ASPECT_DEPTH_BIT;
    if (!createImage2D(width, height, depthFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
                       depthImage, depthMem, depthView, depthAspect)) {
        ALOGE("scene depth image creation failed");
        destroySceneTarget();
        return false;
    }
    VkImageView attachments[2] = {sceneColorView, depthView};
    VkFramebufferCreateInfo fbci{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
    fbci.renderPass = sceneRenderPass;
    fbci.attachmentCount = 2;
    fbci.pAttachments = attachments;
    fbci.width = width;
    fbci.height = height;
    fbci.layers = 1;
    if (vkCreateFramebuffer(device, &fbci, nullptr, &sceneFramebuffer) != VK_SUCCESS) {
        ALOGE("scene framebuffer creation failed");
        destroySceneTarget();
        return false;
    }
    sceneW = width;
    sceneH = height;
    updateDescriptorSet();
    ALOGI("offscreen pixel scene target: %ux%u (%s)", width, height, sceneFormat == VK_FORMAT_R8G8B8A8_UNORM ? "RGBA8" : "BGRA8");
    return true;
}

bool Renderer::Impl::ensureHostBuffer(VkBuffer& buffer, VkDeviceMemory& mem, void*& ptr, VkDeviceSize& cap,
                                      VkDeviceSize needed) {
    if (buffer != VK_NULL_HANDLE && needed <= cap) return true;
    if (device != VK_NULL_HANDLE) vkDeviceWaitIdle(device);
    destroyBuffer(buffer, mem);
    ptr = nullptr;
    cap = 0;
    VkDeviceSize newCap = std::max<VkDeviceSize>(needed * 2, 64 * 1024);
    if (!createBuffer(newCap, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                      VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                      buffer, mem, &ptr)) {
        ALOGE("host vertex buffer allocation failed (%llu bytes)", static_cast<unsigned long long>(newCap));
        return false;
    }
    cap = newCap;
    return true;
}

void Renderer::Impl::destroyWorldBuffers() {
    for (int c = 0; c < kChunkCount; ++c) {
        destroyBuffer(chunkBuffers[static_cast<size_t>(c)], chunkMems[static_cast<size_t>(c)]);
        chunkVertCounts[static_cast<size_t>(c)] = 0;
    }
}

bool Renderer::Impl::loadWorld(const World& world) {
    if (device == VK_NULL_HANDLE) return false;
    vkDeviceWaitIdle(device);
    destroyWorldBuffers();
    size_t totalVerts = 0;
    for (int c = 0; c < kChunkCount; ++c) {
        const auto& verts = world.chunks[static_cast<size_t>(c)].vertices;
        chunkVertCounts[static_cast<size_t>(c)] = static_cast<uint32_t>(verts.size());
        totalVerts += verts.size();
        if (verts.empty()) continue;
        const VkDeviceSize bytes = static_cast<VkDeviceSize>(verts.size() * sizeof(Vertex));
        if (!createDeviceLocalBuffer(verts.data(), bytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                                     chunkBuffers[static_cast<size_t>(c)], chunkMems[static_cast<size_t>(c)])) {
            ALOGE("chunk %d vertex buffer upload failed", c);
            return false;
        }
    }
    ALOGI("world uploaded: %zu vertices, %zu triangles across %d chunks", totalVerts, totalVerts / 3, kChunkCount);
    return true;
}

void Renderer::Impl::shutdown() {
    if (device != VK_NULL_HANDLE) vkDeviceWaitIdle(device);
    destroySwapchainResources();
    if (device != VK_NULL_HANDLE) {
        destroySceneTarget();
        if (skyPipeline != VK_NULL_HANDLE) { vkDestroyPipeline(device, skyPipeline, nullptr); skyPipeline = VK_NULL_HANDLE; }
        if (worldPipeline != VK_NULL_HANDLE) { vkDestroyPipeline(device, worldPipeline, nullptr); worldPipeline = VK_NULL_HANDLE; }
        if (sceneRenderPass != VK_NULL_HANDLE) { vkDestroyRenderPass(device, sceneRenderPass, nullptr); sceneRenderPass = VK_NULL_HANDLE; }

        destroyWorldBuffers();
        destroyBuffer(dynVB, dynVBMem); dynVBPtr = nullptr; dynVBCap = 0; dynVertCount = 0;
        destroyBuffer(uiVB, uiVBMem); uiVBPtr = nullptr; uiVBCap = 0; uiVertCount = 0;
        destroyBuffer(ubo, uboMem); uboPtr = nullptr;
        destroyImage(atlasImage, atlasMem, atlasView);

        if (sceneSampler != VK_NULL_HANDLE) { vkDestroySampler(device, sceneSampler, nullptr); sceneSampler = VK_NULL_HANDLE; }
        if (atlasSampler != VK_NULL_HANDLE) { vkDestroySampler(device, atlasSampler, nullptr); atlasSampler = VK_NULL_HANDLE; }
        if (descPool != VK_NULL_HANDLE) { vkDestroyDescriptorPool(device, descPool, nullptr); descPool = VK_NULL_HANDLE; }
        if (pipelineLayout != VK_NULL_HANDLE) { vkDestroyPipelineLayout(device, pipelineLayout, nullptr); pipelineLayout = VK_NULL_HANDLE; }
        if (setLayout != VK_NULL_HANDLE) { vkDestroyDescriptorSetLayout(device, setLayout, nullptr); setLayout = VK_NULL_HANDLE; }
        if (semAcquire != VK_NULL_HANDLE) { vkDestroySemaphore(device, semAcquire, nullptr); semAcquire = VK_NULL_HANDLE; }
        if (cmdPool != VK_NULL_HANDLE) { vkDestroyCommandPool(device, cmdPool, nullptr); cmdPool = VK_NULL_HANDLE; }
        cmd = VK_NULL_HANDLE;

        vkDestroyDevice(device, nullptr);
        device = VK_NULL_HANDLE;
    }
    if (surface != VK_NULL_HANDLE) {
        vkDestroySurfaceKHR(instance, surface, nullptr);
        surface = VK_NULL_HANDLE;
    }
    if (instance != VK_NULL_HANDLE) {
        vkDestroyInstance(instance, nullptr);
        instance = VK_NULL_HANDLE;
    }
    physical = VK_NULL_HANDLE;
    queue = VK_NULL_HANDLE;
    initialized = false;
}

}  // namespace guchen
