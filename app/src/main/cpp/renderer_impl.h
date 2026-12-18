// GUCHEN - internal Vulkan renderer state shared by renderer_core.cpp, renderer_pipelines.cpp
// and renderer.cpp. Not included by platform-independent game code.
#pragma once

#ifndef VK_USE_PLATFORM_ANDROID_KHR
#define VK_USE_PLATFORM_ANDROID_KHR 1
#endif

#include "renderer.h"

#include "game.h"
#include "render_data.h"
#include "ui.h"
#include "world.h"

#include <vulkan/vulkan.h>
#include <android/native_window.h>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace guchen {

struct SceneUniforms {
    float viewProj[16];
    float cameraPos[4];
    float cameraRight[4];
    float cameraUp[4];
    float cameraForward[4];
    float sunDir[4];
    float sunColor[4];
    float fogColor[4];
    float ambient[4];
    float lightPos[6][4];
    float lightColor[6][4];
};
static_assert(sizeof(SceneUniforms) == 384, "Scene uniform block must match std140 layout in shaders");

struct Renderer::Impl {
    // ---- Core Vulkan objects ----------------------------------------------------------------
    VkInstance instance = VK_NULL_HANDLE;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    VkPhysicalDevice physical = VK_NULL_HANDLE;
    VkPhysicalDeviceProperties deviceProps{};
    VkDevice device = VK_NULL_HANDLE;
    VkQueue queue = VK_NULL_HANDLE;
    uint32_t queueFamily = 0;
    VkCommandPool cmdPool = VK_NULL_HANDLE;
    VkCommandBuffer cmd = VK_NULL_HANDLE;
    VkSemaphore semAcquire = VK_NULL_HANDLE;

    // ---- Descriptors -------------------------------------------------------------------------
    VkDescriptorSetLayout setLayout = VK_NULL_HANDLE;
    VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;
    VkDescriptorPool descPool = VK_NULL_HANDLE;
    VkDescriptorSet descSet = VK_NULL_HANDLE;

    // ---- Swapchain ---------------------------------------------------------------------------
    VkSwapchainKHR swapchain = VK_NULL_HANDLE;
    std::vector<VkImage> swapImages;
    std::vector<VkImageView> swapViews;
    std::vector<VkFramebuffer> swapFramebuffers;
    std::vector<VkSemaphore> renderSemaphores;
    VkExtent2D swapExtent{0, 0};
    VkFormat swapFormat = VK_FORMAT_UNDEFINED;
    VkRenderPass swapRenderPass = VK_NULL_HANDLE;
    VkPipeline postPipeline = VK_NULL_HANDLE;
    VkPipeline uiPipeline = VK_NULL_HANDLE;
    bool swapchainReady = false;

    // ---- Offscreen pixel scene target ---------------------------------------------------------
    VkFormat sceneFormat = VK_FORMAT_UNDEFINED;
    VkFormat depthFormat = VK_FORMAT_UNDEFINED;
    VkRenderPass sceneRenderPass = VK_NULL_HANDLE;
    VkPipeline skyPipeline = VK_NULL_HANDLE;
    VkPipeline worldPipeline = VK_NULL_HANDLE;
    VkImage sceneColor = VK_NULL_HANDLE;
    VkDeviceMemory sceneColorMem = VK_NULL_HANDLE;
    VkImageView sceneColorView = VK_NULL_HANDLE;
    VkImage depthImage = VK_NULL_HANDLE;
    VkDeviceMemory depthMem = VK_NULL_HANDLE;
    VkImageView depthView = VK_NULL_HANDLE;
    VkFramebuffer sceneFramebuffer = VK_NULL_HANDLE;
    uint32_t sceneW = 0;
    uint32_t sceneH = 0;
    int sceneQuality = -1;

    // ---- Samplers / atlas ---------------------------------------------------------------------
    VkSampler sceneSampler = VK_NULL_HANDLE;
    VkSampler atlasSampler = VK_NULL_HANDLE;
    VkImage atlasImage = VK_NULL_HANDLE;
    VkDeviceMemory atlasMem = VK_NULL_HANDLE;
    VkImageView atlasView = VK_NULL_HANDLE;

    // ---- Buffers ------------------------------------------------------------------------------
    VkBuffer ubo = VK_NULL_HANDLE;
    VkDeviceMemory uboMem = VK_NULL_HANDLE;
    void* uboPtr = nullptr;

    VkBuffer dynVB = VK_NULL_HANDLE;
    VkDeviceMemory dynVBMem = VK_NULL_HANDLE;
    void* dynVBPtr = nullptr;
    VkDeviceSize dynVBCap = 0;
    uint32_t dynVertCount = 0;

    VkBuffer uiVB = VK_NULL_HANDLE;
    VkDeviceMemory uiVBMem = VK_NULL_HANDLE;
    void* uiVBPtr = nullptr;
    VkDeviceSize uiVBCap = 0;
    uint32_t uiVertCount = 0;

    std::array<VkBuffer, kChunkCount> chunkBuffers{};
    std::array<VkDeviceMemory, kChunkCount> chunkMems{};
    std::array<uint32_t, kChunkCount> chunkVertCounts{};

    // ---- Runtime state ------------------------------------------------------------------------
    bool initialized = false;
    bool lowEnd = false;
    bool resizePending = false;
    std::string deviceName;

    UiCanvas uiCanvas;
    FrameData frame;

    // ---- Resource helpers (renderer_core.cpp) --------------------------------------------------
    uint32_t findMemType(uint32_t typeBits, VkMemoryPropertyFlags props) const;
    bool createBuffer(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags props,
                      VkBuffer& outBuffer, VkDeviceMemory& outMem, void** mapped);
    bool createDeviceLocalBuffer(const void* data, VkDeviceSize size, VkBufferUsageFlags usage,
                                 VkBuffer& outBuffer, VkDeviceMemory& outMem);
    bool createImage2D(uint32_t width, uint32_t height, VkFormat format, VkImageUsageFlags usage,
                       VkImage& outImage, VkDeviceMemory& outMem, VkImageView& outView, VkImageAspectFlags aspect);
    bool createSampler(VkFilter filter, VkSamplerAddressMode address, VkSampler& outSampler);
    void destroyBuffer(VkBuffer& buffer, VkDeviceMemory& mem);
    void destroyImage(VkImage& image, VkDeviceMemory& mem, VkImageView& view);
    bool beginOneTime();
    bool endOneTimeAndWait();
    bool createCore(ANativeWindow* window);
    bool createSceneResources();
    bool uploadAtlasTexture();
    bool ensureHostBuffer(VkBuffer& buffer, VkDeviceMemory& mem, void*& ptr, VkDeviceSize& cap, VkDeviceSize needed);
    bool loadWorld(const World& world);
    void updateDescriptorSet();
    bool createSceneTarget(uint32_t width, uint32_t height);
    void destroySceneTarget();
    void destroyWorldBuffers();
    void shutdown();

    // ---- Pipeline / swapchain helpers (renderer_pipelines.cpp) ----------------------------------
    VkShaderModule makeShader(const uint32_t* code, size_t byteSize);
    VkRenderPass createSceneRenderPass();
    VkRenderPass createSwapRenderPass();
    VkPipeline createSkyPipeline();
    VkPipeline createWorldPipeline();
    VkPipeline createPostPipeline();
    VkPipeline createUiPipeline();
    bool recreateSwapchain();
    void destroySwapchainResources();
    bool createSwapPipelines();

    // ---- Frame assembly (renderer.cpp) ----------------------------------------------------------
    void uploadUniforms(const FrameData& f, int quality, float aspect, float framebufferHeight);
    bool uploadDynamic(const std::vector<Vertex>& verts);
    bool uploadUi(const std::vector<UiVertex>& verts);
    bool renderFrame(Game& game);
};

}  // namespace guchen
