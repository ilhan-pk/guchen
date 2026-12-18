// GUCHEN - Vulkan renderer core: instance, Android surface, device selection, memory helpers
// and device creation. Resource creation lives in renderer_resources.cpp.
#include "renderer_impl.h"

#include <android/log.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>

#define GUCHEN_LOG_TAG "GuchenVk"
#define ALOGI(...) __android_log_print(ANDROID_LOG_INFO, GUCHEN_LOG_TAG, __VA_ARGS__)
#define ALOGW(...) __android_log_print(ANDROID_LOG_WARN, GUCHEN_LOG_TAG, __VA_ARGS__)
#define ALOGE(...) __android_log_print(ANDROID_LOG_ERROR, GUCHEN_LOG_TAG, __VA_ARGS__)

namespace guchen {

namespace {

bool classifyLowEnd(const VkPhysicalDeviceProperties& p, const VkPhysicalDeviceMemoryProperties& mem) {
    if (p.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU) return true;
    if (p.limits.maxImageDimension2D < 4096) return true;
    std::string n(p.deviceName);
    for (char& c : n) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (n.find("swiftshader") != std::string::npos || n.find("llvmpipe") != std::string::npos ||
        n.find("lavapipe") != std::string::npos || n.find("soft") != std::string::npos) return true;
    if (n.find("immortalis") != std::string::npos || n.find("xclipse") != std::string::npos ||
        n.find("radeon") != std::string::npos || n.find("geforce") != std::string::npos) return false;

    auto numberAfter = [&](const char* key) -> int {
        const size_t pos = n.find(key);
        if (pos == std::string::npos) return -1;
        size_t i = pos + std::strlen(key);
        while (i < n.size() && !std::isdigit(static_cast<unsigned char>(n[i]))) ++i;
        if (i >= n.size()) return -1;
        int v = 0;
        while (i < n.size() && std::isdigit(static_cast<unsigned char>(n[i]))) {
            v = v * 10 + (n[i] - '0');
            ++i;
        }
        return v;
    };
    const int adreno = numberAfter("adreno");
    if (adreno >= 0) return adreno < 600;       // Adreno 3xx..5xx are low-end / old mid-range
    const int maliG = numberAfter("mali-g");
    if (maliG >= 0) return maliG < 50;          // Mali-G3x/G4x low; G5x and newer get balanced
    if (n.find("mali") != std::string::npos) return true;  // Mali-4xx, Mali-T, pre-G Mali-6xx/7xx
    if (n.find("powervr") != std::string::npos || n.find("rogue") != std::string::npos ||
        n.find("sgx") != std::string::npos) return true;
    if (n.find("vivante") != std::string::npos) return true;

    uint64_t deviceLocal = 0;
    for (uint32_t i = 0; i < mem.memoryHeapCount; ++i) {
        if (mem.memoryHeaps[i].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) deviceLocal += mem.memoryHeaps[i].size;
    }
    return deviceLocal < (2ull << 30);
}

}  // namespace

// ---------------------------------------------------------------------------------------------
// Memory helpers
// ---------------------------------------------------------------------------------------------

uint32_t Renderer::Impl::findMemType(uint32_t typeBits, VkMemoryPropertyFlags props) const {
    VkPhysicalDeviceMemoryProperties mp{};
    vkGetPhysicalDeviceMemoryProperties(physical, &mp);
    for (uint32_t i = 0; i < mp.memoryTypeCount; ++i) {
        if ((typeBits & (1u << i)) && (mp.memoryTypes[i].propertyFlags & props) == props) return i;
    }
    return 0xFFFFFFFFu;
}

bool Renderer::Impl::createBuffer(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags props,
                                  VkBuffer& outBuffer, VkDeviceMemory& outMem, void** mapped) {
    outBuffer = VK_NULL_HANDLE;
    outMem = VK_NULL_HANDLE;
    if (mapped) *mapped = nullptr;
    if (size == 0) size = 16;
    VkBufferCreateInfo bci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    bci.size = size;
    bci.usage = usage;
    bci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    if (vkCreateBuffer(device, &bci, nullptr, &outBuffer) != VK_SUCCESS) return false;
    VkMemoryRequirements req{};
    vkGetBufferMemoryRequirements(device, outBuffer, &req);
    uint32_t type = findMemType(req.memoryTypeBits, props);
    if (type == 0xFFFFFFFFu) {
        ALOGE("no memory type for buffer props=0x%x", static_cast<unsigned>(props));
        vkDestroyBuffer(device, outBuffer, nullptr);
        outBuffer = VK_NULL_HANDLE;
        return false;
    }
    VkMemoryAllocateInfo mai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    mai.allocationSize = req.size;
    mai.memoryTypeIndex = type;
    if (vkAllocateMemory(device, &mai, nullptr, &outMem) != VK_SUCCESS) {
        vkDestroyBuffer(device, outBuffer, nullptr);
        outBuffer = VK_NULL_HANDLE;
        return false;
    }
    if (vkBindBufferMemory(device, outBuffer, outMem, 0) != VK_SUCCESS) {
        destroyBuffer(outBuffer, outMem);
        return false;
    }
    if (mapped) {
        if (vkMapMemory(device, outMem, 0, VK_WHOLE_SIZE, 0, mapped) != VK_SUCCESS) {
            destroyBuffer(outBuffer, outMem);
            return false;
        }
    }
    return true;
}

void Renderer::Impl::destroyBuffer(VkBuffer& buffer, VkDeviceMemory& mem) {
    if (buffer != VK_NULL_HANDLE) { vkDestroyBuffer(device, buffer, nullptr); buffer = VK_NULL_HANDLE; }
    if (mem != VK_NULL_HANDLE) { vkFreeMemory(device, mem, nullptr); mem = VK_NULL_HANDLE; }
}

bool Renderer::Impl::createDeviceLocalBuffer(const void* data, VkDeviceSize size, VkBufferUsageFlags usage,
                                             VkBuffer& outBuffer, VkDeviceMemory& outMem) {
    outBuffer = VK_NULL_HANDLE;
    outMem = VK_NULL_HANDLE;
    VkBuffer staging = VK_NULL_HANDLE;
    VkDeviceMemory stagingMem = VK_NULL_HANDLE;
    void* mapped = nullptr;
    if (!createBuffer(size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                      VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                      staging, stagingMem, &mapped)) return false;
    std::memcpy(mapped, data, static_cast<size_t>(size));
    if (!createBuffer(size, usage | VK_BUFFER_USAGE_TRANSFER_DST_BIT, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                      outBuffer, outMem, nullptr)) {
        destroyBuffer(staging, stagingMem);
        return false;
    }
    if (!beginOneTime()) { destroyBuffer(staging, stagingMem); destroyBuffer(outBuffer, outMem); return false; }
    VkBufferCopy region{0, 0, size};
    vkCmdCopyBuffer(cmd, staging, outBuffer, 1, &region);
    const bool ok = endOneTimeAndWait();
    destroyBuffer(staging, stagingMem);
    if (!ok) destroyBuffer(outBuffer, outMem);
    return ok;
}

bool Renderer::Impl::createImage2D(uint32_t width, uint32_t height, VkFormat format, VkImageUsageFlags usage,
                                   VkImage& outImage, VkDeviceMemory& outMem, VkImageView& outView,
                                   VkImageAspectFlags aspect) {
    outImage = VK_NULL_HANDLE;
    outMem = VK_NULL_HANDLE;
    outView = VK_NULL_HANDLE;
    VkImageCreateInfo ici{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ici.imageType = VK_IMAGE_TYPE_2D;
    ici.format = format;
    ici.extent = {width, height, 1};
    ici.mipLevels = 1;
    ici.arrayLayers = 1;
    ici.samples = VK_SAMPLE_COUNT_1_BIT;
    ici.tiling = VK_IMAGE_TILING_OPTIMAL;
    ici.usage = usage;
    ici.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    ici.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (vkCreateImage(device, &ici, nullptr, &outImage) != VK_SUCCESS) return false;
    VkMemoryRequirements req{};
    vkGetImageMemoryRequirements(device, outImage, &req);
    uint32_t type = findMemType(req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (type == 0xFFFFFFFFu) type = findMemType(req.memoryTypeBits, 0);
    if (type == 0xFFFFFFFFu) {
        vkDestroyImage(device, outImage, nullptr);
        outImage = VK_NULL_HANDLE;
        return false;
    }
    VkMemoryAllocateInfo mai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    mai.allocationSize = req.size;
    mai.memoryTypeIndex = type;
    if (vkAllocateMemory(device, &mai, nullptr, &outMem) != VK_SUCCESS) {
        vkDestroyImage(device, outImage, nullptr);
        outImage = VK_NULL_HANDLE;
        return false;
    }
    if (vkBindImageMemory(device, outImage, outMem, 0) != VK_SUCCESS) {
        destroyImage(outImage, outMem, outView);
        return false;
    }
    VkImageViewCreateInfo vci{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    vci.image = outImage;
    vci.viewType = VK_IMAGE_VIEW_TYPE_2D;
    vci.format = format;
    vci.components.r = VK_COMPONENT_SWIZZLE_IDENTITY;
    vci.components.g = VK_COMPONENT_SWIZZLE_IDENTITY;
    vci.components.b = VK_COMPONENT_SWIZZLE_IDENTITY;
    vci.components.a = VK_COMPONENT_SWIZZLE_IDENTITY;
    vci.subresourceRange.aspectMask = aspect;
    vci.subresourceRange.baseMipLevel = 0;
    vci.subresourceRange.levelCount = 1;
    vci.subresourceRange.baseArrayLayer = 0;
    vci.subresourceRange.layerCount = 1;
    if (vkCreateImageView(device, &vci, nullptr, &outView) != VK_SUCCESS) {
        destroyImage(outImage, outMem, outView);
        return false;
    }
    return true;
}

void Renderer::Impl::destroyImage(VkImage& image, VkDeviceMemory& mem, VkImageView& view) {
    if (view != VK_NULL_HANDLE) { vkDestroyImageView(device, view, nullptr); view = VK_NULL_HANDLE; }
    if (image != VK_NULL_HANDLE) { vkDestroyImage(device, image, nullptr); image = VK_NULL_HANDLE; }
    if (mem != VK_NULL_HANDLE) { vkFreeMemory(device, mem, nullptr); mem = VK_NULL_HANDLE; }
}

bool Renderer::Impl::createSampler(VkFilter filter, VkSamplerAddressMode address, VkSampler& outSampler) {
    VkSamplerCreateInfo sci{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    sci.magFilter = filter;
    sci.minFilter = filter;
    sci.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    sci.addressModeU = address;
    sci.addressModeV = address;
    sci.addressModeW = address;
    sci.minLod = 0.0f;
    sci.maxLod = 0.0f;
    sci.anisotropyEnable = VK_FALSE;
    sci.compareEnable = VK_FALSE;
    sci.unnormalizedCoordinates = VK_FALSE;
    return vkCreateSampler(device, &sci, nullptr, &outSampler) == VK_SUCCESS;
}

bool Renderer::Impl::beginOneTime() {
    vkResetCommandBuffer(cmd, 0);
    VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    return vkBeginCommandBuffer(cmd, &bi) == VK_SUCCESS;
}

bool Renderer::Impl::endOneTimeAndWait() {
    if (vkEndCommandBuffer(cmd) != VK_SUCCESS) return false;
    VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    si.commandBufferCount = 1;
    si.pCommandBuffers = &cmd;
    if (vkQueueSubmit(queue, 1, &si, VK_NULL_HANDLE) != VK_SUCCESS) return false;
    return vkQueueWaitIdle(queue) == VK_SUCCESS;
}

// ---------------------------------------------------------------------------------------------
// Device creation
// ---------------------------------------------------------------------------------------------

bool Renderer::Impl::createCore(ANativeWindow* window) {
    // ---- Instance ---------------------------------------------------------------------------
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.pApplicationName = "GUCHEN";
    app.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
    app.pEngineName = "guchen";
    app.engineVersion = VK_MAKE_VERSION(1, 0, 0);
    app.apiVersion = VK_API_VERSION_1_0;
    const char* instExts[] = {VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_ANDROID_SURFACE_EXTENSION_NAME};
    VkInstanceCreateInfo ici{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    ici.pApplicationInfo = &app;
    ici.enabledExtensionCount = 2;
    ici.ppEnabledExtensionNames = instExts;
    VkResult res = vkCreateInstance(&ici, nullptr, &instance);
    if (res != VK_SUCCESS) {
        ALOGE("vkCreateInstance failed (%d)", static_cast<int>(res));
        return false;
    }

    // ---- Android surface ---------------------------------------------------------------------
    VkAndroidSurfaceCreateInfoKHR sci{VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR};
    sci.window = window;
    res = vkCreateAndroidSurfaceKHR(instance, &sci, nullptr, &surface);
    if (res != VK_SUCCESS) {
        ALOGE("vkCreateAndroidSurfaceKHR failed (%d)", static_cast<int>(res));
        return false;
    }

    // ---- Physical device ------------------------------------------------------------------------
    uint32_t deviceCount = 0;
    vkEnumeratePhysicalDevices(instance, &deviceCount, nullptr);
    if (deviceCount == 0) {
        ALOGE("no Vulkan physical devices");
        return false;
    }
    std::vector<VkPhysicalDevice> devices(deviceCount);
    vkEnumeratePhysicalDevices(instance, &deviceCount, devices.data());
    VkPhysicalDevice chosen = VK_NULL_HANDLE;
    uint32_t chosenFamily = 0;
    bool chosenIsCpu = true;
    for (VkPhysicalDevice pd : devices) {
        VkPhysicalDeviceProperties props{};
        vkGetPhysicalDeviceProperties(pd, &props);
        uint32_t extCount = 0;
        vkEnumerateDeviceExtensionProperties(pd, nullptr, &extCount, nullptr);
        std::vector<VkExtensionProperties> exts(extCount);
        vkEnumerateDeviceExtensionProperties(pd, nullptr, &extCount, exts.data());
        bool hasSwapchain = false;
        for (const VkExtensionProperties& e : exts) {
            if (std::strcmp(e.extensionName, VK_KHR_SWAPCHAIN_EXTENSION_NAME) == 0) { hasSwapchain = true; break; }
        }
        if (!hasSwapchain) continue;
        uint32_t qCount = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(pd, &qCount, nullptr);
        std::vector<VkQueueFamilyProperties> qProps(qCount);
        vkGetPhysicalDeviceQueueFamilyProperties(pd, &qCount, qProps.data());
        for (uint32_t qi = 0; qi < qCount; ++qi) {
            if ((qProps[qi].queueFlags & VK_QUEUE_GRAPHICS_BIT) == 0) continue;
            VkBool32 present = VK_FALSE;
            if (vkGetPhysicalDeviceSurfaceSupportKHR(pd, qi, surface, &present) != VK_SUCCESS || !present) continue;
            const bool isCpu = (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU);
            if (chosen == VK_NULL_HANDLE || (chosenIsCpu && !isCpu)) {
                chosen = pd;
                chosenFamily = qi;
                chosenIsCpu = isCpu;
                deviceProps = props;
            }
            break;
        }
    }
    if (chosen == VK_NULL_HANDLE) {
        ALOGE("no suitable Vulkan device with graphics + present + swapchain");
        return false;
    }
    physical = chosen;
    queueFamily = chosenFamily;

    VkPhysicalDeviceMemoryProperties memProps{};
    vkGetPhysicalDeviceMemoryProperties(physical, &memProps);
    lowEnd = classifyLowEnd(deviceProps, memProps);
    deviceName = deviceProps.deviceName;
    ALOGI("GPU: %s | API %u.%u.%u | type %d | memory heaps %u | lowEnd=%d",
          deviceProps.deviceName,
          VK_VERSION_MAJOR(deviceProps.apiVersion), VK_VERSION_MINOR(deviceProps.apiVersion),
          VK_VERSION_PATCH(deviceProps.apiVersion), static_cast<int>(deviceProps.deviceType),
          memProps.memoryHeapCount, lowEnd ? 1 : 0);

    // ---- Logical device + queue -----------------------------------------------------------------
    const float priority = 1.0f;
    VkDeviceQueueCreateInfo qci{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    qci.queueFamilyIndex = queueFamily;
    qci.queueCount = 1;
    qci.pQueuePriorities = &priority;
    const char* devExts[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};
    VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    dci.queueCreateInfoCount = 1;
    dci.pQueueCreateInfos = &qci;
    dci.enabledExtensionCount = 1;
    dci.ppEnabledExtensionNames = devExts;
    res = vkCreateDevice(physical, &dci, nullptr, &device);
    if (res != VK_SUCCESS) {
        ALOGE("vkCreateDevice failed (%d)", static_cast<int>(res));
        return false;
    }
    vkGetDeviceQueue(device, queueFamily, 0, &queue);

    // ---- Command pool + buffer + acquire semaphore ------------------------------------------------
    VkCommandPoolCreateInfo cpci{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    cpci.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    cpci.queueFamilyIndex = queueFamily;
    if (vkCreateCommandPool(device, &cpci, nullptr, &cmdPool) != VK_SUCCESS) return false;
    VkCommandBufferAllocateInfo cbai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    cbai.commandPool = cmdPool;
    cbai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    cbai.commandBufferCount = 1;
    if (vkAllocateCommandBuffers(device, &cbai, &cmd) != VK_SUCCESS) return false;

    VkSemaphoreCreateInfo semci{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    if (vkCreateSemaphore(device, &semci, nullptr, &semAcquire) != VK_SUCCESS) return false;

    // ---- Scene UBO ------------------------------------------------------------------------------
    if (!createBuffer(sizeof(SceneUniforms), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                      VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                      ubo, uboMem, &uboPtr)) {
        ALOGE("failed to create UBO");
        return false;
    }

    // ---- Descriptor set layout, pipeline layout, pool, set -----------------------------------------
    VkDescriptorSetLayoutBinding bindings[3]{};
    bindings[0].binding = 0;
    bindings[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    bindings[0].descriptorCount = 1;
    bindings[0].stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
    bindings[1].binding = 1;
    bindings[1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    bindings[1].descriptorCount = 1;
    bindings[1].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    bindings[2].binding = 2;
    bindings[2].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    bindings[2].descriptorCount = 1;
    bindings[2].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    VkDescriptorSetLayoutCreateInfo dlci{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    dlci.bindingCount = 3;
    dlci.pBindings = bindings;
    if (vkCreateDescriptorSetLayout(device, &dlci, nullptr, &setLayout) != VK_SUCCESS) return false;

    VkPipelineLayoutCreateInfo plci{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    plci.setLayoutCount = 1;
    plci.pSetLayouts = &setLayout;
    if (vkCreatePipelineLayout(device, &plci, nullptr, &pipelineLayout) != VK_SUCCESS) return false;

    VkDescriptorPoolSize poolSizes[2]{};
    poolSizes[0].type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    poolSizes[0].descriptorCount = 1;
    poolSizes[1].type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    poolSizes[1].descriptorCount = 2;
    VkDescriptorPoolCreateInfo dpci{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    dpci.maxSets = 1;
    dpci.poolSizeCount = 2;
    dpci.pPoolSizes = poolSizes;
    if (vkCreateDescriptorPool(device, &dpci, nullptr, &descPool) != VK_SUCCESS) return false;
    VkDescriptorSetAllocateInfo dsai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    dsai.descriptorPool = descPool;
    dsai.descriptorSetCount = 1;
    dsai.pSetLayouts = &setLayout;
    if (vkAllocateDescriptorSets(device, &dsai, &descSet) != VK_SUCCESS) return false;

    // ---- Samplers --------------------------------------------------------------------------------
    if (!createSampler(VK_FILTER_NEAREST, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE, sceneSampler)) return false;
    if (!createSampler(VK_FILTER_NEAREST, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE, atlasSampler)) return false;

    // ---- Atlas texture ---------------------------------------------------------------------------
    if (!uploadAtlasTexture()) {
        ALOGE("failed to upload HUD atlas");
        return false;
    }

    // ---- Offscreen render pass + scene pipelines (renderer_pipelines.cpp) -------------------------
    if (!createSceneResources()) {
        ALOGE("failed to create scene pipelines");
        return false;
    }

    // ---- First swapchain (may be deferred if the window has zero size right now) ------------------
    if (!recreateSwapchain()) ALOGW("initial swapchain creation deferred until window is ready");
    return true;
}

}  // namespace guchen
