#pragma once
// Device, memory, uploads and swapchain. Everything returns VkResult or false with an error sentence.
#include <functional>
#include <initializer_list>
#include <string>
#include <vector>
#include "vma.h"
#include "gltf.h"
struct GLFWwindow;
namespace vor {
constexpr uint32_t kFrames = 2;  // frames in flight

struct Buffer { VkBuffer buffer = VK_NULL_HANDLE; VmaAllocation memory = VK_NULL_HANDLE; VkDeviceSize size = 0; void* mapped = nullptr; };
struct Image { VkImage image = VK_NULL_HANDLE; VmaAllocation memory = VK_NULL_HANDLE; VkImageView view = VK_NULL_HANDLE; VkFormat format{}; VkExtent2D extent{}; uint32_t mips = 1; VkImageAspectFlags aspect = VK_IMAGE_ASPECT_COLOR_BIT; };
struct ImageDesc { VkFormat format{}; uint32_t width = 1, height = 1, mips = 1, layers = 1; VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT; VkImageUsageFlags usage = 0; bool cube = false; VkComponentMapping swizzle{}; };
struct Sync { VkPipelineStageFlags2 stage; VkAccessFlags2 access; };
namespace sync {
constexpr Sync none{VK_PIPELINE_STAGE_2_NONE, 0};
constexpr Sync sampled{VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT};
constexpr Sync color{VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT};
constexpr Sync depth{VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT};
constexpr Sync depthRead{VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_SHADER_SAMPLED_READ_BIT};
constexpr Sync copyRead{VK_PIPELINE_STAGE_2_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_READ_BIT};
constexpr Sync copyWrite{VK_PIPELINE_STAGE_2_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT};
}
void barrier(VkCommandBuffer, VkImage, VkImageAspectFlags, VkImageLayout from, VkImageLayout to, Sync src, Sync dst, uint32_t firstMip = 0, uint32_t mips = VK_REMAINING_MIP_LEVELS);

struct Gpu {
  VkInstance instance = VK_NULL_HANDLE; VkDebugUtilsMessengerEXT messenger = VK_NULL_HANDLE; int errors = 0;
  VkSurfaceKHR surface = VK_NULL_HANDLE; GLFWwindow* window = nullptr;
  VkPhysicalDevice physical = VK_NULL_HANDLE; VkPhysicalDeviceProperties props{}; VkDeviceSize localMemory = 0;
  VkDevice device = VK_NULL_HANDLE; uint32_t family = 0; VkQueue queue = VK_NULL_HANDLE; VmaAllocator vma = VK_NULL_HANDLE;
  bool anisotropy = false, depthClamp = false, compressed = false;   // compressed: BC textures can be used
  VkDescriptorPool descriptors = VK_NULL_HANDLE; VkPipelineCache pipelines = VK_NULL_HANDLE;
  float tick = 0;   // nanoseconds per step of the card's clock, 0 = it can't tell the time
  VkCommandPool oncePool = VK_NULL_HANDLE; VkCommandBuffer onceCmd = VK_NULL_HANDLE; VkFence onceFence = VK_NULL_HANDLE;
  std::vector<std::pair<SamplerDesc, VkSampler>> samplers;

  VkSwapchainKHR swapchain = VK_NULL_HANDLE; VkSurfaceFormatKHR swapFormat{}; VkExtent2D swapExtent{}; bool vsync = true;
  std::vector<VkImage> swapImages; std::vector<VkImageView> swapViews; std::vector<VkSemaphore> swapDone;  // swapDone: one per image, signalled by rendering

  bool init(GLFWwindow*, bool validation, bool vsync, std::string& error);
  void destroy();
  bool createSwapchain(uint32_t w, uint32_t h, std::string& error);  // extent 0 (minimised) succeeds without a swapchain
  void destroySwapchain();
  bool swapchainFits() const;                                         // false when the window has another size by now

  bool createBuffer(VkDeviceSize, VkBufferUsageFlags, bool hostVisible, Buffer&, bool readBack = false);
  void destroyBuffer(Buffer&);
  bool createImage(const ImageDesc&, Image&);
  VkImageView createView(const Image&, VkImageViewType, uint32_t mip, uint32_t mips, uint32_t layer, uint32_t layers, VkComponentMapping = {});
  void destroyImage(Image&);
  VkSampler sampler(const SamplerDesc&);
  bool allocateSet(VkDescriptorSetLayout, VkDescriptorSet&);
  bool once(const std::function<void(VkCommandBuffer)>&);            // records, submits and waits
  // Records and submits without waiting. Whatever is submitted later sees the result; the buffer goes once the card is done with it.
  bool later(const std::function<void(VkCommandBuffer)>&, Buffer& giveBack);
  void collect(bool wait = false);                                   // frees what later() has finished with
  struct Pending { VkCommandBuffer cmd; VkFence fence; Buffer buffer; };
  std::vector<Pending> pending; std::vector<std::pair<VkCommandBuffer, VkFence>> spare;
  VkShaderModule module(const uint32_t* code, size_t bytes);
};
const char* resultName(VkResult);
}
