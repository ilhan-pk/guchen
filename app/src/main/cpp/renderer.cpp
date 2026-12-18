// GUCHEN - renderer facade and per-frame recording: offscreen pixel scene pass + upscale/HUD pass.
#include "renderer_impl.h"

#include <android/log.h>

#include <algorithm>
#include <cmath>
#include <cstring>

#define GUCHEN_LOG_TAG "GuchenVk"
#define ALOGI(...) __android_log_print(ANDROID_LOG_INFO, GUCHEN_LOG_TAG, __VA_ARGS__)
#define ALOGW(...) __android_log_print(ANDROID_LOG_WARN, GUCHEN_LOG_TAG, __VA_ARGS__)
#define ALOGE(...) __android_log_print(ANDROID_LOG_ERROR, GUCHEN_LOG_TAG, __VA_ARGS__)

namespace guchen {

// ---------------------------------------------------------------------------------------------
// Per-frame uploads
// ---------------------------------------------------------------------------------------------

void Renderer::Impl::uploadUniforms(const FrameData& f, int quality, float aspect, float framebufferHeight) {
    if (!uboPtr) return;
    SceneUniforms u{};
    std::memcpy(u.viewProj, f.viewProj.m, sizeof(u.viewProj));
    u.cameraPos[0] = f.cameraPos.x; u.cameraPos[1] = f.cameraPos.y; u.cameraPos[2] = f.cameraPos.z;
    u.cameraPos[3] = f.time;
    u.cameraRight[0] = f.right.x; u.cameraRight[1] = f.right.y; u.cameraRight[2] = f.right.z;
    u.cameraRight[3] = aspect;
    u.cameraUp[0] = f.up.x; u.cameraUp[1] = f.up.y; u.cameraUp[2] = f.up.z;
    u.cameraUp[3] = framebufferHeight;
    u.cameraForward[0] = f.forward.x; u.cameraForward[1] = f.forward.y; u.cameraForward[2] = f.forward.z;
    u.cameraForward[3] = static_cast<float>(quality);
    u.sunDir[0] = f.sunDir.x; u.sunDir[1] = f.sunDir.y; u.sunDir[2] = f.sunDir.z;
    u.sunDir[3] = f.sunHeight;
    u.sunColor[0] = f.sunColor.x; u.sunColor[1] = f.sunColor.y; u.sunColor[2] = f.sunColor.z;
    u.sunColor[3] = f.sunIntensity;
    u.fogColor[0] = f.fogColor.x; u.fogColor[1] = f.fogColor.y; u.fogColor[2] = f.fogColor.z;
    u.fogColor[3] = f.fogDensity;
    u.ambient[0] = f.ambient.x; u.ambient[1] = f.ambient.y; u.ambient[2] = f.ambient.z;
    u.ambient[3] = f.nightFactor;
    for (int i = 0; i < kMaxLights; ++i) {
        u.lightPos[i][0] = f.lightPos[i].x;
        u.lightPos[i][1] = f.lightPos[i].y;
        u.lightPos[i][2] = f.lightPos[i].z;
        u.lightPos[i][3] = f.lightRadius[i];
        u.lightColor[i][0] = f.lightColor[i].x;
        u.lightColor[i][1] = f.lightColor[i].y;
        u.lightColor[i][2] = f.lightColor[i].z;
        u.lightColor[i][3] = f.lightIntensity[i];
    }
    std::memcpy(uboPtr, &u, sizeof(u));
}

bool Renderer::Impl::uploadDynamic(const std::vector<Vertex>& verts) {
    if (verts.empty()) {
        dynVertCount = 0;
        return true;
    }
    const VkDeviceSize bytes = static_cast<VkDeviceSize>(verts.size() * sizeof(Vertex));
    if (!ensureHostBuffer(dynVB, dynVBMem, dynVBPtr, dynVBCap, bytes)) return false;
    std::memcpy(dynVBPtr, verts.data(), static_cast<size_t>(bytes));
    dynVertCount = static_cast<uint32_t>(verts.size());
    return true;
}

bool Renderer::Impl::uploadUi(const std::vector<UiVertex>& verts) {
    if (verts.empty()) {
        uiVertCount = 0;
        return true;
    }
    const VkDeviceSize bytes = static_cast<VkDeviceSize>(verts.size() * sizeof(UiVertex));
    if (!ensureHostBuffer(uiVB, uiVBMem, uiVBPtr, uiVBCap, bytes)) return false;
    std::memcpy(uiVBPtr, verts.data(), static_cast<size_t>(bytes));
    uiVertCount = static_cast<uint32_t>(verts.size());
    return true;
}

// ---------------------------------------------------------------------------------------------
// Frame recording
// ---------------------------------------------------------------------------------------------

bool Renderer::Impl::renderFrame(Game& game) {
    if (!swapchainReady || swapchain == VK_NULL_HANDLE) return false;

    uint32_t imageIndex = 0;
    VkResult res = vkAcquireNextImageKHR(device, swapchain, UINT64_MAX, semAcquire, VK_NULL_HANDLE, &imageIndex);
    if (res == VK_ERROR_OUT_OF_DATE_KHR) {
        resizePending = true;
        return false;
    }
    if (res != VK_SUCCESS && res != VK_SUBOPTIMAL_KHR) {
        ALOGW("vkAcquireNextImageKHR failed (%d)", static_cast<int>(res));
        resizePending = true;
        return false;
    }
    if (imageIndex >= swapFramebuffers.size() || imageIndex >= renderSemaphores.size()) {
        resizePending = true;
        return false;
    }

    vkResetCommandBuffer(cmd, 0);
    VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    if (vkBeginCommandBuffer(cmd, &bi) != VK_SUCCESS) return false;

    // ---- Pass 1: low-resolution pixel-dream scene into the offscreen target -------------------
    {
        VkClearValue clears[2]{};
        clears[0].color.float32[0] = 0.02f;
        clears[0].color.float32[1] = 0.03f;
        clears[0].color.float32[2] = 0.08f;
        clears[0].color.float32[3] = 1.0f;
        clears[1].depthStencil.depth = 1.0f;
        clears[1].depthStencil.stencil = 0;

        VkRenderPassBeginInfo rpbi{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
        rpbi.renderPass = sceneRenderPass;
        rpbi.framebuffer = sceneFramebuffer;
        rpbi.renderArea.offset = {0, 0};
        rpbi.renderArea.extent = {sceneW, sceneH};
        rpbi.clearValueCount = 2;
        rpbi.pClearValues = clears;
        vkCmdBeginRenderPass(cmd, &rpbi, VK_SUBPASS_CONTENTS_INLINE);

        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelineLayout, 0, 1, &descSet, 0, nullptr);
        VkViewport vp{};
        vp.x = 0.0f;
        vp.y = 0.0f;
        vp.width = static_cast<float>(sceneW);
        vp.height = static_cast<float>(sceneH);
        vp.minDepth = 0.0f;
        vp.maxDepth = 1.0f;
        VkRect2D sc{};
        sc.offset = {0, 0};
        sc.extent = {sceneW, sceneH};
        vkCmdSetViewport(cmd, 0, 1, &vp);
        vkCmdSetScissor(cmd, 0, 1, &sc);

        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, skyPipeline);
        vkCmdDraw(cmd, 3, 1, 0, 0);

        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, worldPipeline);
        const VkDeviceSize offset = 0;
        for (int c = 0; c < kChunkCount; ++c) {
            const uint32_t count = chunkVertCounts[static_cast<size_t>(c)];
            if (count == 0) continue;
            vkCmdBindVertexBuffers(cmd, 0, 1, &chunkBuffers[static_cast<size_t>(c)], &offset);
            vkCmdDraw(cmd, count, 1, 0, 0);
        }
        if (dynVertCount > 0 && dynVB != VK_NULL_HANDLE) {
            vkCmdBindVertexBuffers(cmd, 0, 1, &dynVB, &offset);
            vkCmdDraw(cmd, dynVertCount, 1, 0, 0);
        }
        vkCmdEndRenderPass(cmd);
    }

    // ---- Pass 2: nearest-neighbour upscale + post grade, then crisp HUD -------------------------
    {
        VkClearValue clear{};
        clear.color.float32[0] = 0.0f;
        clear.color.float32[1] = 0.0f;
        clear.color.float32[2] = 0.0f;
        clear.color.float32[3] = 1.0f;

        VkRenderPassBeginInfo rpbi{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
        rpbi.renderPass = swapRenderPass;
        rpbi.framebuffer = swapFramebuffers[imageIndex];
        rpbi.renderArea.offset = {0, 0};
        rpbi.renderArea.extent = swapExtent;
        rpbi.clearValueCount = 1;
        rpbi.pClearValues = &clear;
        vkCmdBeginRenderPass(cmd, &rpbi, VK_SUBPASS_CONTENTS_INLINE);

        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelineLayout, 0, 1, &descSet, 0, nullptr);
        VkViewport vp{};
        vp.x = 0.0f;
        vp.y = 0.0f;
        vp.width = static_cast<float>(swapExtent.width);
        vp.height = static_cast<float>(swapExtent.height);
        vp.minDepth = 0.0f;
        vp.maxDepth = 1.0f;
        VkRect2D sc{};
        sc.offset = {0, 0};
        sc.extent = swapExtent;
        vkCmdSetViewport(cmd, 0, 1, &vp);
        vkCmdSetScissor(cmd, 0, 1, &sc);

        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, postPipeline);
        vkCmdDraw(cmd, 3, 1, 0, 0);

        if (uiVertCount > 0 && uiVB != VK_NULL_HANDLE) {
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, uiPipeline);
            const VkDeviceSize uiOffset = 0;
            vkCmdBindVertexBuffers(cmd, 0, 1, &uiVB, &uiOffset);
            vkCmdDraw(cmd, uiVertCount, 1, 0, 0);
        }
        vkCmdEndRenderPass(cmd);
    }

    if (vkEndCommandBuffer(cmd) != VK_SUCCESS) return false;

    VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    si.waitSemaphoreCount = 1;
    si.pWaitSemaphores = &semAcquire;
    si.pWaitDstStageMask = &waitStage;
    si.commandBufferCount = 1;
    si.pCommandBuffers = &cmd;
    si.signalSemaphoreCount = 1;
    si.pSignalSemaphores = &renderSemaphores[imageIndex];
    res = vkQueueSubmit(queue, 1, &si, VK_NULL_HANDLE);
    if (res != VK_SUCCESS) {
        ALOGE("vkQueueSubmit failed (%d)", static_cast<int>(res));
        return false;
    }

    VkPresentInfoKHR pi{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    pi.waitSemaphoreCount = 1;
    pi.pWaitSemaphores = &renderSemaphores[imageIndex];
    pi.swapchainCount = 1;
    pi.pSwapchains = &swapchain;
    pi.pImageIndices = &imageIndex;
    res = vkQueuePresentKHR(queue, &pi);

    // Simple single-buffered loop: make sure the GPU has finished reading the host buffers.
    vkQueueWaitIdle(queue);
    (void)game;
    // We present with IDENTITY preTransform so the compositor handles rotation; Android then
    // reports VK_SUBOPTIMAL_KHR whenever the display transform changes. That is expected and
    // must NOT trigger a swapchain rebuild every frame. Extent changes arrive as out-of-date
    // results and APP_CMD_WINDOW_RESIZED notifications instead.
    if (res == VK_ERROR_OUT_OF_DATE_KHR) {
        resizePending = true;
    } else if (res == VK_SUBOPTIMAL_KHR) {
        return true;
    } else if (res != VK_SUCCESS) {
        ALOGW("vkQueuePresentKHR failed (%d)", static_cast<int>(res));
        resizePending = true;
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------------------------
// Renderer facade
// ---------------------------------------------------------------------------------------------

Renderer::Renderer() : impl_(new Impl()) {}

Renderer::~Renderer() {
    shutdown();
    delete impl_;
    impl_ = nullptr;
}

bool Renderer::initialize(void* nativeWindow) {
    if (!impl_) return false;
    if (impl_->initialized) return true;
    if (!nativeWindow) return false;
    if (!impl_->createCore(static_cast<ANativeWindow*>(nativeWindow))) {
        impl_->shutdown();
        return false;
    }
    impl_->initialized = true;
    return true;
}

bool Renderer::loadWorld(const World& world) {
    if (!impl_ || !impl_->initialized) return false;
    return impl_->loadWorld(world);
}

void Renderer::notifyResize() {
    if (impl_) impl_->resizePending = true;
}

bool Renderer::render(Game& game) {
    if (!impl_ || !impl_->initialized) return false;
    Impl& d = *impl_;
    if (!d.swapchainReady || d.resizePending) {
        d.resizePending = false;
        if (!d.recreateSwapchain()) return false;
    }
    const uint32_t W = d.swapExtent.width;
    const uint32_t H = d.swapExtent.height;
    if (W == 0 || H == 0) return false;

    game.setScreenSize(static_cast<int>(W), static_cast<int>(H));
    const int quality = game.qualityResolved();
    const float aspect = static_cast<float>(W) / static_cast<float>(H);

    uint32_t sceneH = (quality == kQualityLow) ? 192u : (quality == kQualityDream ? 384u : 288u);
    if (sceneH > H) sceneH = H;
    uint32_t sceneW = static_cast<uint32_t>(std::max(16.0f, std::round(static_cast<float>(sceneH) * aspect)));
    if (sceneW > 2048u) sceneW = 2048u;
    if (d.sceneQuality != quality || d.sceneW != sceneW || d.sceneH != sceneH ||
        d.sceneFramebuffer == VK_NULL_HANDLE) {
        if (!d.createSceneTarget(sceneW, sceneH)) return false;
        d.sceneQuality = quality;
    }

    game.buildFrame(d.frame, aspect);
    game.buildUi(d.uiCanvas);

    d.uploadUniforms(d.frame, quality, aspect, static_cast<float>(H));
    if (d.frame.dynamicVertices) d.uploadDynamic(*d.frame.dynamicVertices);
    d.uploadUi(d.uiCanvas.verts);

    return d.renderFrame(game);
}

void Renderer::shutdown() {
    if (impl_) impl_->shutdown();
}

bool Renderer::ready() const {
    return impl_ && impl_->initialized;
}

bool Renderer::lowEndDevice() const {
    return impl_ && impl_->lowEnd;
}

const char* Renderer::deviceName() const {
    return impl_ ? impl_->deviceName.c_str() : "";
}

}  // namespace guchen
