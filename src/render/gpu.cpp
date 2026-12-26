#include "gpu.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <GLFW/glfw3.h>

namespace vor {
namespace {
constexpr const char* kNoVulkan = "Your graphics driver doesn't support Vulkan 1.3. Update it from your GPU maker's site.";

VKAPI_ATTR VkBool32 VKAPI_CALL onMessage(VkDebugUtilsMessageSeverityFlagBitsEXT severity, VkDebugUtilsMessageTypeFlagsEXT types, const VkDebugUtilsMessengerCallbackDataEXT* data, void* user) {
  const bool error = severity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
  if (error && (types & (VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT))) ++*static_cast<int*>(user);
  std::fprintf(stderr, "[vulkan %s] %s\n", error ? "error" : "warning", data->pMessage ? data->pMessage : "");
  return VK_FALSE;
}
bool hasLayer(const char* name) {
  uint32_t n = 0;
  vkEnumerateInstanceLayerProperties(&n, nullptr);
  std::vector<VkLayerProperties> v(n);
  vkEnumerateInstanceLayerProperties(&n, v.data());
  return std::any_of(v.begin(), v.end(), [&](const auto& l) { return !std::strcmp(l.layerName, name); });
}
bool hasInstanceExtension(const char* layer, const char* name) {
  uint32_t n = 0;
  vkEnumerateInstanceExtensionProperties(layer, &n, nullptr);
  std::vector<VkExtensionProperties> v(n);
  vkEnumerateInstanceExtensionProperties(layer, &n, v.data());
  return std::any_of(v.begin(), v.end(), [&](const auto& e) { return !std::strcmp(e.extensionName, name); });
}
bool hasDeviceExtension(VkPhysicalDevice d, const char* name) {
  uint32_t n = 0;
  vkEnumerateDeviceExtensionProperties(d, nullptr, &n, nullptr);
  std::vector<VkExtensionProperties> v(n);
  vkEnumerateDeviceExtensionProperties(d, nullptr, &n, v.data());
  return std::any_of(v.begin(), v.end(), [&](const auto& e) { return !std::strcmp(e.extensionName, name); });
}
}  // namespace

const char* resultName(VkResult r) {
  switch (r) {
    case VK_ERROR_OUT_OF_HOST_MEMORY: return "out of system memory";
    case VK_ERROR_OUT_OF_DEVICE_MEMORY: return "out of graphics memory";
    case VK_ERROR_DEVICE_LOST: return "the graphics driver stopped responding";
    case VK_ERROR_SURFACE_LOST_KHR: return "the window surface was lost";
    case VK_ERROR_INITIALIZATION_FAILED: return "the driver could not start";
    default: return "an unexpected driver error";
  }
}

void barrier(VkCommandBuffer cmd, VkImage image, VkImageAspectFlags aspect, VkImageLayout from, VkImageLayout to, Sync src, Sync dst, uint32_t firstMip, uint32_t mips) {
  VkImageMemoryBarrier2 b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
  b.srcStageMask = src.stage; b.srcAccessMask = src.access; b.dstStageMask = dst.stage; b.dstAccessMask = dst.access;
  b.oldLayout = from; b.newLayout = to;
  b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  b.image = image;
  b.subresourceRange = {aspect, firstMip, mips, 0, VK_REMAINING_ARRAY_LAYERS};
  VkDependencyInfo d{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
  d.imageMemoryBarrierCount = 1; d.pImageMemoryBarriers = &b;
  vkCmdPipelineBarrier2(cmd, &d);
}

bool Gpu::init(GLFWwindow* win, bool validation, bool wantVsync, std::string& error) {
  window = win;
  vsync = wantVsync;
  if (volkInitialize() != VK_SUCCESS || volkGetInstanceVersion() < VK_API_VERSION_1_3) { error = kNoVulkan; return false; }

  std::vector<const char*> layers, extensions;
  if (window) {
    uint32_t n = 0;
    const char** need = glfwGetRequiredInstanceExtensions(&n);
    if (!need) { error = "Your graphics driver can't show Vulkan in a window. Update it from your GPU maker's site."; return false; }
    extensions.assign(need, need + n);
  }
  constexpr const char* kLayer = "VK_LAYER_KHRONOS_validation";
  if (validation && !hasLayer(kLayer)) { std::fprintf(stderr, "The Vulkan validation layer isn't installed; running without it.\n"); validation = false; }
  const bool features = validation && hasInstanceExtension(kLayer, VK_EXT_VALIDATION_FEATURES_EXTENSION_NAME);
  if (validation) { layers.push_back(kLayer); extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME); if (features) extensions.push_back(VK_EXT_VALIDATION_FEATURES_EXTENSION_NAME); }

  VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
  app.pApplicationName = "voracity";
  app.apiVersion = VK_API_VERSION_1_3;
  VkDebugUtilsMessengerCreateInfoEXT dbg{VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT};
  dbg.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
  dbg.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
  dbg.pfnUserCallback = onMessage;
  dbg.pUserData = &errors;
  const VkValidationFeatureEnableEXT enables[] = {VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT};
  VkValidationFeaturesEXT vf{VK_STRUCTURE_TYPE_VALIDATION_FEATURES_EXT};
  vf.enabledValidationFeatureCount = 1; vf.pEnabledValidationFeatures = enables;
  if (features) dbg.pNext = &vf;
  VkInstanceCreateInfo ici{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
  ici.pApplicationInfo = &app;
  ici.enabledLayerCount = uint32_t(layers.size()); ici.ppEnabledLayerNames = layers.data();
  ici.enabledExtensionCount = uint32_t(extensions.size()); ici.ppEnabledExtensionNames = extensions.data();
  if (validation) ici.pNext = &dbg;
  if (vkCreateInstance(&ici, nullptr, &instance) != VK_SUCCESS) { instance = VK_NULL_HANDLE; error = kNoVulkan; return false; }
  volkLoadInstance(instance);
  if (validation) { dbg.pNext = nullptr; vkCreateDebugUtilsMessengerEXT(instance, &dbg, nullptr, &messenger); }
  if (window && glfwCreateWindowSurface(instance, window, nullptr, &surface) != VK_SUCCESS) { surface = VK_NULL_HANDLE; error = "Your graphics driver can't show Vulkan in this window. Update it from your GPU maker's site."; return false; }

  // Pick a device: discrete first, then by memory.
  uint32_t n = 0;
  vkEnumeratePhysicalDevices(instance, &n, nullptr);
  std::vector<VkPhysicalDevice> found(n);
  vkEnumeratePhysicalDevices(instance, &n, found.data());
  double best = -1;
  for (VkPhysicalDevice d : found) {
    VkPhysicalDeviceProperties p;
    vkGetPhysicalDeviceProperties(d, &p);
    if (p.apiVersion < VK_API_VERSION_1_3) continue;
    VkPhysicalDeviceVulkan13Features f13{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
    VkPhysicalDeviceFeatures2 f2{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &f13, {}};
    vkGetPhysicalDeviceFeatures2(d, &f2);
    if (!f13.dynamicRendering || !f13.synchronization2) continue;
    if (surface && !hasDeviceExtension(d, VK_KHR_SWAPCHAIN_EXTENSION_NAME)) continue;
    VkFormatProperties fp;
    vkGetPhysicalDeviceFormatProperties(d, VK_FORMAT_D32_SFLOAT, &fp);
    if (!(fp.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT)) continue;
    uint32_t qn = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(d, &qn, nullptr);
    std::vector<VkQueueFamilyProperties> q(qn);
    vkGetPhysicalDeviceQueueFamilyProperties(d, &qn, q.data());
    int pick = -1;
    for (uint32_t i = 0; i < qn && pick < 0; ++i) {
      VkBool32 present = VK_TRUE;
      if (surface) vkGetPhysicalDeviceSurfaceSupportKHR(d, i, surface, &present);
      if ((q[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) && present) pick = int(i);
    }
    if (pick < 0) continue;
    VkPhysicalDeviceMemoryProperties mem;
    vkGetPhysicalDeviceMemoryProperties(d, &mem);
    VkDeviceSize local = 0;
    for (uint32_t i = 0; i < mem.memoryHeapCount; ++i) if (mem.memoryHeaps[i].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) local = std::max(local, mem.memoryHeaps[i].size);
    const double kind = p.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 4 : p.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? 3 : p.deviceType == VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU ? 2 : 1;
    const double score = kind * 1e6 + double(local >> 20);
    if (score > best) { best = score; physical = d; props = p; family = uint32_t(pick); localMemory = local; anisotropy = f2.features.samplerAnisotropy; depthClamp = f2.features.depthClamp; 
      compressed = f2.features.textureCompressionBC && (p.deviceType != VK_PHYSICAL_DEVICE_TYPE_CPU || std::getenv("VORACITY_COMPRESS"));   // a processor would unpack every pixel on its own
      tick = q[size_t(pick)].timestampValidBits >= 32 ? p.limits.timestampPeriod : 0; }
  }
  if (!physical) { error = kNoVulkan; return false; }

  const float priority = 1;
  VkDeviceQueueCreateInfo qci{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
  qci.queueFamilyIndex = family; qci.queueCount = 1; qci.pQueuePriorities = &priority;
  VkPhysicalDeviceVulkan13Features f13{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
  f13.dynamicRendering = f13.synchronization2 = VK_TRUE;
  VkPhysicalDeviceFeatures2 f2{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &f13, {}};
  f2.features.samplerAnisotropy = anisotropy; f2.features.depthClamp = depthClamp; f2.features.textureCompressionBC = compressed;
  const char* swapExt = VK_KHR_SWAPCHAIN_EXTENSION_NAME;
  VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, &f2};
  dci.queueCreateInfoCount = 1; dci.pQueueCreateInfos = &qci;
  if (surface) { dci.enabledExtensionCount = 1; dci.ppEnabledExtensionNames = &swapExt; }
  VkResult r = vkCreateDevice(physical, &dci, nullptr, &device);
  if (r != VK_SUCCESS) { device = VK_NULL_HANDLE; error = std::string("The graphics card could not be started (") + resultName(r) + "). Update its driver and restart the computer."; return false; }
  volkLoadDevice(device);
  vkGetDeviceQueue(device, family, 0, &queue);

  VmaVulkanFunctions fn{};
  fn.vkGetInstanceProcAddr = vkGetInstanceProcAddr;
  fn.vkGetDeviceProcAddr = vkGetDeviceProcAddr;
  VmaAllocatorCreateInfo aci{};
  aci.instance = instance; aci.physicalDevice = physical; aci.device = device; aci.pVulkanFunctions = &fn; aci.vulkanApiVersion = VK_API_VERSION_1_3;
  VkCommandPoolCreateInfo pci{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
  pci.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT; pci.queueFamilyIndex = family;
  const VkFenceCreateInfo fci{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
  const VkDescriptorPoolSize sizes[] = {{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 8192}, {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 256}, {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 8192 * 5}};
  VkDescriptorPoolCreateInfo dpi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
  dpi.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT; dpi.maxSets = 8192; dpi.poolSizeCount = 3; dpi.pPoolSizes = sizes;
  bool ok = vmaCreateAllocator(&aci, &vma) == VK_SUCCESS && vkCreateCommandPool(device, &pci, nullptr, &oncePool) == VK_SUCCESS
    && vkCreateFence(device, &fci, nullptr, &onceFence) == VK_SUCCESS && vkCreateDescriptorPool(device, &dpi, nullptr, &descriptors) == VK_SUCCESS;
  const VkPipelineCacheCreateInfo pcc{VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO};
  vkCreatePipelineCache(device, &pcc, nullptr, &pipelines);   // only makes a change of quality quicker
  if (ok) {
    VkCommandBufferAllocateInfo cai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    cai.commandPool = oncePool; cai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY; cai.commandBufferCount = 1;
    ok = vkAllocateCommandBuffers(device, &cai, &onceCmd) == VK_SUCCESS;
  }
  if (!ok) error = "The graphics card could not be started (out of memory). Close other programs and try again.";
  return ok;
}

void Gpu::destroy() {
  if (device) {
    vkDeviceWaitIdle(device);
    destroySwapchain();
    for (auto& s : samplers) vkDestroySampler(device, s.second, nullptr);
    samplers.clear();
    collect(true);
    for (auto& s : spare) vkDestroyFence(device, s.second, nullptr);
    spare.clear();
    vkDestroyDescriptorPool(device, descriptors, nullptr);
    vkDestroyPipelineCache(device, pipelines, nullptr);
    vkDestroyFence(device, onceFence, nullptr);
    vkDestroyCommandPool(device, oncePool, nullptr);
    if (vma) vmaDestroyAllocator(vma);
    vkDestroyDevice(device, nullptr);
    device = VK_NULL_HANDLE;
  }
  if (instance) {
    if (surface) vkDestroySurfaceKHR(instance, surface, nullptr);
    if (messenger) vkDestroyDebugUtilsMessengerEXT(instance, messenger, nullptr);
    vkDestroyInstance(instance, nullptr);
    instance = VK_NULL_HANDLE;
  }
}

void Gpu::destroySwapchain() {
  for (auto v : swapViews) vkDestroyImageView(device, v, nullptr);
  for (auto s : swapDone) vkDestroySemaphore(device, s, nullptr);
  swapViews.clear(); swapDone.clear(); swapImages.clear();
  if (swapchain) vkDestroySwapchainKHR(device, swapchain, nullptr);
  swapchain = VK_NULL_HANDLE;
}

bool Gpu::createSwapchain(uint32_t w, uint32_t h, std::string& error) {
  vkDeviceWaitIdle(device);
  VkSurfaceCapabilitiesKHR caps;
  VkResult r = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical, surface, &caps);
  if (r == VK_ERROR_SURFACE_LOST_KHR) {  // e.g. after a driver reset: make a new surface once
    destroySwapchain();
    vkDestroySurfaceKHR(instance, surface, nullptr);
    surface = VK_NULL_HANDLE;
    if (glfwCreateWindowSurface(instance, window, nullptr, &surface) == VK_SUCCESS) r = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical, surface, &caps);
  }
  if (r != VK_SUCCESS) { error = std::string("The game window can't be drawn to (") + resultName(r) + "). Restart the game."; return false; }
  VkExtent2D e = caps.currentExtent;
  if (e.width == UINT32_MAX) e = {std::clamp(w, caps.minImageExtent.width, caps.maxImageExtent.width), std::clamp(h, caps.minImageExtent.height, caps.maxImageExtent.height)};
  if (!e.width || !e.height || !caps.maxImageExtent.width) { destroySwapchain(); swapExtent = {}; return true; }

  uint32_t n = 0;
  vkGetPhysicalDeviceSurfaceFormatsKHR(physical, surface, &n, nullptr);
  std::vector<VkSurfaceFormatKHR> formats(n);
  vkGetPhysicalDeviceSurfaceFormatsKHR(physical, surface, &n, formats.data());
  if (formats.empty()) { error = "Your graphics driver offers no way to show images in this window. Update it from your GPU maker's site."; return false; }
  swapFormat = formats[0];
  int rank = -1;
  for (const auto& f : formats) {
    if (f.colorSpace != VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) continue;
    const int k = f.format == VK_FORMAT_B8G8R8A8_UNORM ? 5 : f.format == VK_FORMAT_R8G8B8A8_UNORM ? 4 : f.format == VK_FORMAT_A8B8G8R8_UNORM_PACK32 ? 3 : f.format == VK_FORMAT_B8G8R8A8_SRGB ? 2 : f.format == VK_FORMAT_R8G8B8A8_SRGB ? 1 : 0;
    if (k > rank) { rank = k; swapFormat = f; }
  }
  vkGetPhysicalDeviceSurfacePresentModesKHR(physical, surface, &n, nullptr);
  std::vector<VkPresentModeKHR> modes(n);
  vkGetPhysicalDeviceSurfacePresentModesKHR(physical, surface, &n, modes.data());
  VkPresentModeKHR mode = VK_PRESENT_MODE_FIFO_KHR;
  if (!vsync) for (VkPresentModeKHR want : {VK_PRESENT_MODE_IMMEDIATE_KHR, VK_PRESENT_MODE_MAILBOX_KHR}) if (std::find(modes.begin(), modes.end(), want) != modes.end()) mode = want;  // mailbox wins

  VkSwapchainCreateInfoKHR ci{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
  ci.surface = surface;
  ci.minImageCount = std::max(caps.minImageCount + 1, 3u);
  if (caps.maxImageCount) ci.minImageCount = std::min(ci.minImageCount, caps.maxImageCount);
  ci.imageFormat = swapFormat.format; ci.imageColorSpace = swapFormat.colorSpace; ci.imageExtent = e; ci.imageArrayLayers = 1;
  ci.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
  ci.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
  ci.preTransform = caps.currentTransform;
  ci.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
  if (!(caps.supportedCompositeAlpha & ci.compositeAlpha)) for (uint32_t bit = 1; bit <= 8; bit <<= 1) if (caps.supportedCompositeAlpha & bit) { ci.compositeAlpha = VkCompositeAlphaFlagBitsKHR(bit); break; }
  ci.presentMode = mode; ci.clipped = VK_TRUE; ci.oldSwapchain = swapchain;
  VkSwapchainKHR fresh = VK_NULL_HANDLE;
  r = vkCreateSwapchainKHR(device, &ci, nullptr, &fresh);
  destroySwapchain();
  if (r != VK_SUCCESS) { error = std::string("The game window can't be drawn to (") + resultName(r) + "). Restart the game."; return false; }
  swapchain = fresh;
  swapExtent = e;
  vkGetSwapchainImagesKHR(device, swapchain, &n, nullptr);
  swapImages.resize(n);
  vkGetSwapchainImagesKHR(device, swapchain, &n, swapImages.data());
  for (VkImage im : swapImages) {
    VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    vi.image = im; vi.viewType = VK_IMAGE_VIEW_TYPE_2D; vi.format = swapFormat.format; vi.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    VkImageView v = VK_NULL_HANDLE;
    const VkSemaphoreCreateInfo si{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    VkSemaphore s = VK_NULL_HANDLE;
    const bool ok = vkCreateImageView(device, &vi, nullptr, &v) == VK_SUCCESS;
    if (v) swapViews.push_back(v);
    const bool ok2 = vkCreateSemaphore(device, &si, nullptr, &s) == VK_SUCCESS;
    if (s) swapDone.push_back(s);
    if (!ok || !ok2) { destroySwapchain(); error = "The graphics card is out of memory. Close other programs and try again."; return false; }
  }
  return true;
}

bool Gpu::swapchainFits() const {
  VkSurfaceCapabilitiesKHR caps;
  if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical, surface, &caps) != VK_SUCCESS) return false;
  return caps.currentExtent.width == UINT32_MAX || (caps.currentExtent.width == swapExtent.width && caps.currentExtent.height == swapExtent.height);
}

bool Gpu::createBuffer(VkDeviceSize size, VkBufferUsageFlags usage, bool host, Buffer& b, bool readBack) {
  VkBufferCreateInfo ci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
  ci.size = std::max<VkDeviceSize>(size, 16); ci.usage = usage;
  VmaAllocationCreateInfo ai{};
  ai.usage = VMA_MEMORY_USAGE_AUTO;
  if (host) {
    ai.flags = VMA_ALLOCATION_CREATE_MAPPED_BIT | (readBack ? VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT : VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT);
    ai.requiredFlags = VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
  }
  VmaAllocationInfo info{};
  if (vmaCreateBuffer(vma, &ci, &ai, &b.buffer, &b.memory, &info) != VK_SUCCESS) { b = {}; return false; }
  b.size = ci.size;
  b.mapped = info.pMappedData;
  return true;
}
void Gpu::destroyBuffer(Buffer& b) { if (b.buffer) vmaDestroyBuffer(vma, b.buffer, b.memory); b = {}; }

VkImageView Gpu::createView(const Image& im, VkImageViewType type, uint32_t mip, uint32_t mips, uint32_t layer, uint32_t layers, VkComponentMapping swizzle) {
  VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
  vi.image = im.image; vi.viewType = type; vi.format = im.format; vi.components = swizzle; vi.subresourceRange = {im.aspect, mip, mips, layer, layers};
  VkImageView v = VK_NULL_HANDLE;
  return vkCreateImageView(device, &vi, nullptr, &v) == VK_SUCCESS ? v : VK_NULL_HANDLE;
}
bool Gpu::createImage(const ImageDesc& d, Image& im) {
  VkImageCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
  ci.flags = d.cube ? VkImageCreateFlags(VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT) : 0;
  ci.imageType = VK_IMAGE_TYPE_2D; ci.format = d.format; ci.extent = {d.width, d.height, 1}; ci.mipLevels = d.mips; ci.arrayLayers = d.layers;
  ci.samples = d.samples; ci.tiling = VK_IMAGE_TILING_OPTIMAL; ci.usage = d.usage;
  VmaAllocationCreateInfo ai{};
  ai.usage = VMA_MEMORY_USAGE_AUTO;
  if (d.usage & (VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT)) ai.flags = VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT;
  im = {};
  if (vmaCreateImage(vma, &ci, &ai, &im.image, &im.memory, nullptr) != VK_SUCCESS) { im = {}; return false; }
  im.format = d.format; im.extent = {d.width, d.height}; im.mips = d.mips;
  im.aspect = d.format == VK_FORMAT_D32_SFLOAT ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT;
  im.view = createView(im, d.cube ? VK_IMAGE_VIEW_TYPE_CUBE : VK_IMAGE_VIEW_TYPE_2D, 0, d.mips, 0, d.layers, d.swizzle);
  if (!im.view) { destroyImage(im); return false; }
  return true;
}
void Gpu::destroyImage(Image& im) {
  if (im.view) vkDestroyImageView(device, im.view, nullptr);
  if (im.image) vmaDestroyImage(vma, im.image, im.memory);
  im = {};
}

VkSampler Gpu::sampler(const SamplerDesc& d) {
  for (const auto& s : samplers) if (s.first == d) return s.second;
  const auto wrap = [](int w) { return w == 33071 ? VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE : w == 33648 ? VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT : VK_SAMPLER_ADDRESS_MODE_REPEAT; };
  VkSamplerCreateInfo ci{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
  ci.magFilter = d.mag == 9728 ? VK_FILTER_NEAREST : VK_FILTER_LINEAR;
  ci.minFilter = d.min == 9728 || d.min == 9984 || d.min == 9986 ? VK_FILTER_NEAREST : VK_FILTER_LINEAR;
  ci.mipmapMode = d.min == 9984 || d.min == 9985 ? VK_SAMPLER_MIPMAP_MODE_NEAREST : VK_SAMPLER_MIPMAP_MODE_LINEAR;
  ci.addressModeU = wrap(d.wrapS); ci.addressModeV = wrap(d.wrapT); ci.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
  ci.maxLod = VK_LOD_CLAMP_NONE;
  if (anisotropy && ci.magFilter == VK_FILTER_LINEAR && ci.minFilter == VK_FILTER_LINEAR) { ci.anisotropyEnable = VK_TRUE; ci.maxAnisotropy = std::min(8.f, props.limits.maxSamplerAnisotropy); }
  VkSampler s = VK_NULL_HANDLE;
  if (vkCreateSampler(device, &ci, nullptr, &s) != VK_SUCCESS) return VK_NULL_HANDLE;
  samplers.emplace_back(d, s);
  return s;
}
bool Gpu::allocateSet(VkDescriptorSetLayout layout, VkDescriptorSet& set) {
  VkDescriptorSetAllocateInfo ai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
  ai.descriptorPool = descriptors; ai.descriptorSetCount = 1; ai.pSetLayouts = &layout;
  return vkAllocateDescriptorSets(device, &ai, &set) == VK_SUCCESS;
}
bool Gpu::once(const std::function<void(VkCommandBuffer)>& record) {
  VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
  bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
  if (vkBeginCommandBuffer(onceCmd, &bi) != VK_SUCCESS) return false;
  record(onceCmd);
  if (vkEndCommandBuffer(onceCmd) != VK_SUCCESS) return false;
  VkCommandBufferSubmitInfo ci{VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO};
  ci.commandBuffer = onceCmd;
  VkSubmitInfo2 si{VK_STRUCTURE_TYPE_SUBMIT_INFO_2};
  si.commandBufferInfoCount = 1; si.pCommandBufferInfos = &ci;
  if (vkQueueSubmit2(queue, 1, &si, onceFence) != VK_SUCCESS) return false;
  const bool ok = vkWaitForFences(device, 1, &onceFence, VK_TRUE, UINT64_MAX) == VK_SUCCESS;
  vkResetFences(device, 1, &onceFence);
  return ok;
}
bool Gpu::later(const std::function<void(VkCommandBuffer)>& record, Buffer& giveBack) {
  if (spare.empty()) {
    VkCommandBufferAllocateInfo cai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    cai.commandPool = oncePool; cai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY; cai.commandBufferCount = 1;
    const VkFenceCreateInfo fci{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    VkCommandBuffer cmd = VK_NULL_HANDLE;
    VkFence fence = VK_NULL_HANDLE;
    if (vkAllocateCommandBuffers(device, &cai, &cmd) != VK_SUCCESS || vkCreateFence(device, &fci, nullptr, &fence) != VK_SUCCESS) return false;
    spare.push_back({cmd, fence});
  }
  const auto [cmd, fence] = spare.back();
  VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
  bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
  if (vkBeginCommandBuffer(cmd, &bi) != VK_SUCCESS) return false;
  record(cmd);
  if (vkEndCommandBuffer(cmd) != VK_SUCCESS) return false;
  VkCommandBufferSubmitInfo ci{VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO};
  ci.commandBuffer = cmd;
  VkSubmitInfo2 si{VK_STRUCTURE_TYPE_SUBMIT_INFO_2};
  si.commandBufferInfoCount = 1; si.pCommandBufferInfos = &ci;
  if (vkQueueSubmit2(queue, 1, &si, fence) != VK_SUCCESS) return false;
  spare.pop_back();
  pending.push_back({cmd, fence, giveBack});
  giveBack = {};
  return true;
}
void Gpu::collect(bool wait) {
  std::erase_if(pending, [&](Pending& p) {
    if (!wait && vkGetFenceStatus(device, p.fence) != VK_SUCCESS) return false;
    vkResetFences(device, 1, &p.fence);
    destroyBuffer(p.buffer);
    spare.push_back({p.cmd, p.fence});
    return true;
  });
}
VkShaderModule Gpu::module(const uint32_t* code, size_t bytes) {
  VkShaderModuleCreateInfo ci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
  ci.codeSize = bytes; ci.pCode = code;
  VkShaderModule m = VK_NULL_HANDLE;
  vkCreateShaderModule(device, &ci, nullptr, &m);
  return m;
}
}  // namespace vor
