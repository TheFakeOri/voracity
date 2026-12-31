#include "impl.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_HDR
#define STBI_NO_STDIO
#include <stb_image.h>
#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include <stb_image_write.h>

namespace vor {
namespace fs = std::filesystem;
namespace {
constexpr const char* kMemory = "The graphics card is out of memory. Close other programs or lower the graphics settings, then try again.";
constexpr const char* kLost = "The graphics driver stopped responding. Restart the game; if it happens again, update the driver from your GPU maker's site.";
constexpr VkShaderStageFlags kPushStages = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
constexpr auto kColor = VK_IMAGE_ASPECT_COLOR_BIT;
constexpr auto kDepthBit = VK_IMAGE_ASPECT_DEPTH_BIT;
constexpr auto kUndefined = VK_IMAGE_LAYOUT_UNDEFINED;
constexpr auto kColorLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
constexpr auto kDepthLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
constexpr auto kDepthReadLayout = VK_IMAGE_LAYOUT_DEPTH_READ_ONLY_OPTIMAL;
constexpr auto kReadLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

VkRenderingAttachmentInfo attach(VkImageView view, VkImageLayout layout, VkAttachmentLoadOp load, VkAttachmentStoreOp store) {
  VkRenderingAttachmentInfo a{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
  a.imageView = view; a.imageLayout = layout; a.loadOp = load; a.storeOp = store;
  return a;
}
void beginPass(VkCommandBuffer cmd, VkExtent2D size, const VkRenderingAttachmentInfo* color, const VkRenderingAttachmentInfo* depth) {
  VkRenderingInfo ri{VK_STRUCTURE_TYPE_RENDERING_INFO};
  ri.renderArea.extent = size; ri.layerCount = 1; ri.colorAttachmentCount = color ? 1 : 0; ri.pColorAttachments = color; ri.pDepthAttachment = depth;
  vkCmdBeginRendering(cmd, &ri);
  const VkViewport vp{0, 0, float(size.width), float(size.height), 0, 1};
  vkCmdSetViewport(cmd, 0, 1, &vp);
  vkCmdSetScissor(cmd, 0, 1, &ri.renderArea);
}
}  // namespace

fs::path Renderer::Impl::assetPath(const std::string& rel) const {
  const fs::path utf = pathFromUtf8(cfg.assetDir) / pathFromUtf8(rel);
  std::error_code ec;
  if (fs::exists(utf, ec)) return utf;
  try { const fs::path native = fs::path(cfg.assetDir) / pathFromUtf8(rel); if (fs::exists(native, ec)) return native; } catch (const std::exception&) {}
  return utf;
}

bool Renderer::Impl::init(const RendererConfig& c, std::string& error) {
  cfg = c;
  if (!gpu.init(c.window, c.validation, c.vsync, error)) return false;
  error = kMemory;
  quality = c.quality;
  applyLevel();
  textureRules.compress = gpu.compressed;
  workers.start(std::clamp(std::thread::hardware_concurrency(), 3u, 10u) - 2);

  const auto makeSampler = [&](VkFilter filter, VkSamplerAddressMode u, VkSamplerAddressMode v, bool compare, VkSampler& out) {
    VkSamplerCreateInfo ci{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    ci.magFilter = ci.minFilter = filter; ci.mipmapMode = filter == VK_FILTER_LINEAR ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST;
    ci.addressModeU = u; ci.addressModeV = ci.addressModeW = v; ci.maxLod = VK_LOD_CLAMP_NONE;
    ci.compareEnable = compare; ci.compareOp = VK_COMPARE_OP_LESS_OR_EQUAL; ci.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;
    return vkCreateSampler(gpu.device, &ci, nullptr, &out) == VK_SUCCESS;
  };
  VkFormatProperties fp;
  vkGetPhysicalDeviceFormatProperties(gpu.physical, kDepth, &fp);
  constexpr auto edge = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE, border = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER, repeat = VK_SAMPLER_ADDRESS_MODE_REPEAT;
  if (!makeSampler(VK_FILTER_LINEAR, edge, edge, false, linearClamp) || !makeSampler(VK_FILTER_LINEAR, repeat, edge, false, linearRepeat) || !makeSampler(VK_FILTER_LINEAR, repeat, repeat, false, linearTile) || !makeSampler(VK_FILTER_NEAREST, edge, edge, false, nearest)
      || !makeSampler(fp.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT ? VK_FILTER_LINEAR : VK_FILTER_NEAREST, border, border, true, shadowSampler)) return false;

  if (!createLayouts()) return false;
  if (!createPipelines()) { error = "Your graphics driver could not prepare the game's shaders. Update it from your GPU maker's site."; return false; }
  if (!createShadowMaps()) return false;
  const uint8_t w[4] = {255, 255, 255, 255}, n[4] = {128, 128, 255, 255};
  if (!uploadImage(w, 1, 1, VK_FORMAT_R8G8B8A8_UNORM, 4, false, white) || !uploadImage(n, 1, 1, VK_FORMAT_R8G8B8A8_UNORM, 4, false, flatNormal)) return false;
  std::vector<uint8_t> dice(256 * 256 * 2);         // see valueNoise in common.glsl
  uint32_t throw_ = 2463534242u;
  for (size_t i = 0; i < dice.size(); i += 2) throw_ ^= throw_ << 13, throw_ ^= throw_ >> 17, throw_ ^= throw_ << 5, dice[i] = uint8_t(throw_ >> 11);
  for (size_t y = 0; y < 256; ++y) for (size_t x = 0; x < 256; ++x) dice[(y * 256 + x) * 2 + 1] = dice[((y + 17) % 256 * 256 + (x + 37) % 256) * 2];
  if (!uploadImage(dice.data(), 256, 256, VK_FORMAT_R8G8_UNORM, 2, false, noise)) return false;
  if (!createFont() || !createBrdf() || !defaultEnvironment()) return false;

  for (Frame& f : frames) {
    VkCommandPoolCreateInfo pi{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    pi.queueFamilyIndex = gpu.family;
    if (vkCreateCommandPool(gpu.device, &pi, nullptr, &f.pool) != VK_SUCCESS) return false;
    VkCommandBufferAllocateInfo ai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    ai.commandPool = f.pool; ai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY; ai.commandBufferCount = 1;
    VkFenceCreateInfo fi{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    fi.flags = VK_FENCE_CREATE_SIGNALED_BIT;
    const VkSemaphoreCreateInfo si{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    if (vkAllocateCommandBuffers(gpu.device, &ai, &f.cmd) != VK_SUCCESS || vkCreateFence(gpu.device, &fi, nullptr, &f.done) != VK_SUCCESS
        || vkCreateSemaphore(gpu.device, &si, nullptr, &f.acquired) != VK_SUCCESS || !gpu.allocateSet(frameLayout, f.set)) return false;
    VkQueryPoolCreateInfo qi{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO};
    qi.queryType = VK_QUERY_TYPE_TIMESTAMP; qi.queryCount = MCount;
    if (gpu.tick > 0 && vkCreateQueryPool(gpu.device, &qi, nullptr, &f.clock) != VK_SUCCESS) f.clock = VK_NULL_HANDLE;
  }
  for (Frame& f : insets) if (!gpu.allocateSet(frameLayout, f.set)) return false;
  for (View& v : doors) for (Frame& f : v.frames) if (!gpu.allocateSet(frameLayout, f.set)) return false;
  width = uint32_t(std::max(c.width, 0));
  height = uint32_t(std::max(c.height, 0));
  if (c.window) {
    std::string why;
    if (width && height && !gpu.createSwapchain(width, height, why)) { error = why; return false; }
    if (gpu.swapchain && !createPresentPipeline()) return false;
    needSwapchain = !gpu.swapchain;
  }
  error.clear();
  return ready = true;
}

void Renderer::Impl::destroy() {
  workers.stop();
  if (gpu.device) {
    vkDeviceWaitIdle(gpu.device);
    for (auto& [rel, l] : loading) if (l->model) destroyModel(*l->model);
    loading.clear();
    for (auto& m : models) destroyModel(*m);
    models.clear();
    destroyTargets();
    for (Frame& f : frames) {
      vkDestroyCommandPool(gpu.device, f.pool, nullptr);
      vkDestroyFence(gpu.device, f.done, nullptr);
      vkDestroyQueryPool(gpu.device, f.clock, nullptr);
      vkDestroySemaphore(gpu.device, f.acquired, nullptr);
    }
    for (auto* list : {frames, insets, doors[0].frames, doors[1].frames, doors[2].frames, doors[3].frames}) for (uint32_t i = 0; i < kFrames; ++i) { Frame& f = list[i]; for (Buffer* b : {&f.uniform, &f.instances, &f.joints, &f.particles, &f.decals, &f.trails, &f.ui, &f.energies}) gpu.destroyBuffer(*b); }
    for (auto& s : shared) gpu.destroyImage(s.second);
    shared.clear();
    forgetShared();
    for (Image* im : {&shadowMap, &stillShadow, &glassMap, &brdfLut, &font, &icons, &white, &flatNormal, &cover, &moss, &mossNormal, &ripple, &noise, &walls, &bays, &rubble, &env.cube}) gpu.destroyImage(*im);
    for (VkSampler s : {linearClamp, linearRepeat, linearTile, nearest, shadowSampler}) vkDestroySampler(gpu.device, s, nullptr);
    destroyPipelines();
  }
  gpu.destroy();
}

const Level& Renderer::Impl::level() const {
  static constexpr Level levels[] = {
    {"low", 1, 1536, 1.0f, .3f, 0, 0, 0, 0, 512, 1024, 1.5f, 3, .7f, 0},
    {"medium", 2, 3072, 2.1f, .5f, 1, 9, 2, 4, 1024, 1024, 1.3f, 1.5f, .3f, 10},
    {"high", 4, 4096, 3.7f, .6f, 2, 14, 3, 5, 2048, 2048, .8f, 1, 0, 18}};
  return levels[std::clamp(int(quality), 0, 2)];
}
// Half the memory traffic, which is what graphics without memory of their own run out of first. High keeps the finer steps.
VkFormat Renderer::Impl::sceneFormat() const { return quality == Quality::High ? kHdr : glowFormat(); }
// The glow around lights is a blur, in which nobody sees fine steps, so it is small on every level.
VkFormat Renderer::Impl::glowFormat() const {
  VkFormatProperties fp;
  vkGetPhysicalDeviceFormatProperties(gpu.physical, kGlow, &fp);
  constexpr VkFormatFeatureFlags kNeed = VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT;
  return (fp.optimalTilingFeatures & kNeed) == kNeed ? kGlow : kHdr;
}
// What the level means on this card. The caller sees to pipelines, shadow maps and targets.
void Renderer::Impl::applyLevel() {
  const Level& l = level();
  const VkPhysicalDeviceLimits& lim = gpu.props.limits;
  const VkSampleCountFlags counts = lim.framebufferColorSampleCounts & lim.framebufferDepthSampleCounts & lim.sampledImageColorSampleCounts & lim.sampledImageDepthSampleCounts;
  samples = VK_SAMPLE_COUNT_1_BIT;
  for (int s = 1; s <= std::clamp(cfg.msaa, 1, l.msaa); s *= 2) if (counts & VkSampleCountFlags(s)) samples = VkSampleCountFlagBits(s);
  shadowSize = std::min({l.shadowSize, uint32_t(std::max(cfg.shadowSize, 512)), lim.maxImageDimension2D});
  const std::lock_guard hold(loadLock);
  textureRules.figures = l.figures; textureRules.things = l.things;
}
bool Renderer::Impl::createShadowMaps() {
  for (Image* im : {&shadowMap, &stillShadow, &glassMap}) gpu.destroyImage(*im);
  stillKey = 0;
  touched.clear();
  constexpr VkImageUsageFlags depth = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
  const uint32_t glass = std::min(shadowSize, 2048u);
  return gpu.createImage({kDepth, shadowSize, shadowSize, 1, 1, VK_SAMPLE_COUNT_1_BIT, depth | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT}, shadowMap)
    && gpu.createImage({kDepth, shadowSize, shadowSize, 1, 1, VK_SAMPLE_COUNT_1_BIT, depth | VK_IMAGE_USAGE_TRANSFER_SRC_BIT}, stillShadow)
    && gpu.createImage({kHdr, glass, glass, 1, 1, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT}, glassMap);
}
void Renderer::Impl::setQuality(Quality q) {
  if (q == quality) return;
  const uint32_t size = shadowSize;
  quality = q;
  applyLevel();
  vkDeviceWaitIdle(gpu.device);
  { destroyPipelinesOnly(); ready = createPipelines() && (!gpu.swapchain || createPresentPipeline()); }
  if (shadowSize != size) ready = ready && createShadowMaps();
  destroyTargets();
  share = slow = quick = late = 0; patience = 240; gpuMs = 0;
}

// How long the parts of the last frame that is done took.
void Renderer::Impl::readClock(Frame& f) {
  if (!f.timed) return;
  f.timed = false;
  uint64_t t[MCount];
  if (vkGetQueryPoolResults(gpu.device, f.clock, 0, MCount, sizeof t, t, 8, VK_QUERY_RESULT_64_BIT) != VK_SUCCESS) return;
  const auto ms = [&](int from, int to) { return t[to] > t[from] ? float(double(t[to] - t[from]) * double(gpu.tick) * 1e-6) : 0.f; };
  for (int i = 1; i < int(MCount); ++i) marks[i] += (ms(i - 1, i) - marks[i]) * .1f;
  const float all = ms(MBegin, MEnd);
  if (gpuMs <= 0) { gpuMs = all; for (int i = 1; i < int(MCount); ++i) marks[i] = ms(i - 1, i); }
  gpuMs += (all - gpuMs) * .1f;
  if (cfg.adaptive && !f.passing) adapt(all);
}
// Fewer pixels when most frames come too late, more again when there is plenty of time. Each change stops the picture for a moment, so they are
// rare, and a step up that had to be taken back is not tried again soon.
void Renderer::Impl::adapt(float ms) {
  constexpr float kLate = 15.5f, kEasy = 9.5f;
  constexpr int kLast = int(std::size(kShares)) - 1;
  if (fixedShare > 0) { slow = quick = 0, late = ms > kLate ? late + 1 : std::max(0, late - 2); return; }      // only a lower quality could help
  slow = std::max(0, slow + (ms > kLate ? 1 : -2));
  quick = ms < kEasy ? quick + 1 : 0;
  const int before = share;
  if (slow > 40 && share < kLast) { share = std::min(kLast, share + (ms > kLate * 1.8f ? 2 : 1)); patience = std::min(patience * 2, 7200); }
  else if (quick > patience && share > 0) --share;
  if (share != before) slow = quick = late = 0;
  else late = share == kLast && ms > kLate ? late + 1 : std::max(0, late - 2);
}

// Billions of simple calculations a second, or 0 if this card has no clock. Lets it work for a moment first, because a card at rest runs slowly.
float Renderer::Impl::probe() {
  if (gpu.tick <= 0) return 0;
  constexpr uint32_t kSide = 512;
  constexpr double kWork = double(kSide) * kSide * 256 * 8;      // see probe.frag
  Image to;
  VkQueryPool clock = VK_NULL_HANDLE;
  VkQueryPoolCreateInfo qi{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO};
  qi.queryType = VK_QUERY_TYPE_TIMESTAMP; qi.queryCount = 2;
  double best = 0;
  if (gpu.createImage({kLdr, kSide, kSide, 1, 1, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT}, to) && vkCreateQueryPool(gpu.device, &qi, nullptr, &clock) == VK_SUCCESS) {
    const auto begun = std::chrono::steady_clock::now();
    for (int i = 0; i < 200 && std::chrono::steady_clock::now() - begun < std::chrono::milliseconds(120); ++i) {
      const bool ok = gpu.once([&](VkCommandBuffer cmd) {
        vkCmdResetQueryPool(cmd, clock, 0, 2);
        barrier(cmd, to.image, kColor, kUndefined, kColorLayout, sync::none, sync::color);
        vkCmdWriteTimestamp2(cmd, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, clock, 0);
        const auto ca = attach(to.view, kColorLayout, VK_ATTACHMENT_LOAD_OP_DONT_CARE, VK_ATTACHMENT_STORE_OP_STORE);
        beginPass(cmd, to.extent, &ca, nullptr);
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipes.probe);
        Push p;
        p.a.x = .5f;
        vkCmdPushConstants(cmd, postLayout, kPushStages, 0, sizeof p, &p);
        for (int k = 0; k < 4; ++k) vkCmdDraw(cmd, 3, 1, 0, 0);
        vkCmdEndRendering(cmd);
        vkCmdWriteTimestamp2(cmd, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, clock, 1);
      });
      uint64_t t[2];
      if (!ok || vkGetQueryPoolResults(gpu.device, clock, 0, 2, sizeof t, t, 8, VK_QUERY_RESULT_64_BIT) != VK_SUCCESS) break;
      if (t[1] > t[0]) best = std::max(best, 4 * kWork / (double(t[1] - t[0]) * double(gpu.tick)));
    }
  }
  vkDestroyQueryPool(gpu.device, clock, nullptr);
  gpu.destroyImage(to);
  return float(best);
}

void Renderer::Impl::destroyTargets(Targets& rt) {
  for (Image* im : {&rt.ms, &rt.depthMs, &rt.hdr, &rt.depth, &rt.aoRaw, &rt.ao, &rt.air, &rt.ldr, &rt.veil}) gpu.destroyImage(*im);
  for (Image& im : rt.bloom) gpu.destroyImage(im);
  const auto drop = [&](VkDescriptorSet s) { if (s) vkFreeDescriptorSets(gpu.device, gpu.descriptors, 1, &s); };
  for (VkDescriptorSet s : {rt.resolveSet, rt.depthSet, rt.aoSet, rt.airSet, rt.compositeSet, rt.presentSet}) drop(s);
  for (VkDescriptorSet s : rt.downSets) drop(s);
  for (VkDescriptorSet s : rt.upSets) drop(s);
  rt = {};
}
void Renderer::Impl::destroyTargets() {
  destroyTargets(rt);
  destroyTargets(insetTargets);
  for (View& v : doors) destroyTargets(v.targets), v.there = false;
  drawn = insetThere = false;
}

bool Renderer::Impl::createTargets(VkExtent2D window, VkExtent2D scene) {
  const uint32_t w = scene.width, h = scene.height;
  vkDeviceWaitIdle(gpu.device);
  if (!insetNow && !doorNow) destroyTargets();
  constexpr VkImageUsageFlags color = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, depth = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
  constexpr auto one = VK_SAMPLE_COUNT_1_BIT;
  const uint32_t hw = std::max(1u, (w + 1) / 2), hh = std::max(1u, (h + 1) / 2);
  bool ok = gpu.createImage({sceneFormat(), w, h, 1, 1, one, color}, rt.hdr) && gpu.createImage({kDepth, w, h, 1, 1, one, depth}, rt.depth)
    && gpu.createImage({kHdr, hw, hh, 1, 1, one, color}, rt.air) && gpu.createImage({kAoFar, hw, hh, 1, 1, one, color}, rt.aoRaw) && gpu.createImage({kAo, w, h, 1, 1, one, color}, rt.ao) && gpu.createImage({kAo, kVeil, kVeil, 1, 1, one, color}, rt.veil)
    && gpu.createImage({kLdr, window.width, window.height, 1, 1, one, color | VK_IMAGE_USAGE_TRANSFER_SRC_BIT}, rt.ldr);
  if (samples != one) ok = ok && gpu.createImage({sceneFormat(), w, h, 1, 1, samples, color}, rt.ms) && gpu.createImage({kDepth, w, h, 1, 1, samples, depth}, rt.depthMs);
  uint32_t bw = hw, bh = hh;
  for (uint32_t i = 0; i < kBloomLevels && ok; ++i) {
    rt.bloom.emplace_back();
    ok = gpu.createImage({glowFormat(), bw, bh, 1, 1, one, color}, rt.bloom.back());
    if (bw < 4 || bh < 4) break;
    bw = std::max(1u, bw / 2); bh = std::max(1u, bh / 2);
  }
  const auto set = [&](VkDescriptorSet& out, std::initializer_list<std::pair<VkImageView, VkSampler>> in, VkImageLayout layout = kReadLayout) {
    if (!ok || !(ok = gpu.allocateSet(postSetLayout, out))) return;
    uint32_t i = 0;
    for (const auto& v : in) {
      const VkDescriptorImageInfo ii{v.second, v.first, layout};
      const VkWriteDescriptorSet wr{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, out, i++, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &ii, nullptr, nullptr};
      vkUpdateDescriptorSets(gpu.device, 1, &wr, 0, nullptr);
    }
  };
  if (samples != one) { set(rt.resolveSet, {{rt.ms.view, nearest}}); set(rt.depthSet, {{rt.depthMs.view, nearest}}, kDepthReadLayout); }
  set(rt.aoSet, {{rt.aoRaw.view, nearest}});
  set(rt.airSet, {{rt.air.view, nearest}, {rt.aoRaw.view, nearest}});
  if (ok) set(rt.compositeSet, {{rt.hdr.view, linearClamp}, {rt.bloom[0].view, linearClamp}});
  set(rt.presentSet, {{rt.ldr.view, linearClamp}});
  rt.downSets.resize(rt.bloom.size());
  rt.upSets.resize(rt.bloom.size());
  for (size_t i = 0; i < rt.bloom.size(); ++i) set(rt.downSets[i], {{i ? rt.bloom[i - 1].view : rt.hdr.view, linearClamp}});
  for (size_t i = 0; i + 1 < rt.bloom.size(); ++i) set(rt.upSets[i], {{rt.bloom[i + 1].view, linearClamp}});
  if (!ok) { destroyTargets(); return false; }      // with it everything goes
  rt.size = scene; rt.window = window;
  return true;
}

// Makes sure a per-frame buffer is large enough. Only called for a frame the GPU has finished with.
bool Renderer::Impl::fit(Buffer& b, VkDeviceSize need, VkBufferUsageFlags usage) {
  if (b.buffer && b.size >= need) return true;
  VkDeviceSize size = std::max<VkDeviceSize>(b.size, 4096);
  while (size < need) size *= 2;
  gpu.destroyBuffer(b);
  return gpu.createBuffer(size, usage, true, b);
}

bool Renderer::Impl::uploadFrame(Frame& f) {
  const auto put = [&](Buffer& b, const auto& v) {
    const size_t bytes = v.size() * sizeof(v[0]);
    if (!fit(b, bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)) return false;
    if (bytes) std::memcpy(b.mapped, v.data(), bytes);
    return true;
  };
  if (!fit(f.uniform, sizeof fd, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)) return false;
  std::memcpy(f.uniform.mapped, &fd, sizeof fd);
  return put(f.instances, recs) && put(f.joints, joints) && put(f.particles, particles) && put(f.decals, decals) && put(f.trails, trailVerts) && put(f.ui, ui) && put(f.energies, energies);
}

void Renderer::Impl::writeFrameSet(Frame& f) {
  VkWriteDescriptorSet w[BCount];
  VkDescriptorBufferInfo bi[BCount];
  VkDescriptorImageInfo ii[BCount];
  const auto buf = [&](uint32_t at, const Buffer& b, VkDescriptorType type) {
    bi[at] = {b.buffer, 0, VK_WHOLE_SIZE};
    w[at] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, f.set, at, 0, 1, type, nullptr, &bi[at], nullptr};
  };
  const auto img = [&](uint32_t at, VkSampler s, VkImageView v, VkImageLayout l) {
    ii[at] = {s, v, l};
    w[at] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, f.set, at, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &ii[at], nullptr, nullptr};
  };
  constexpr auto S = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
  const VkSampler wrap = gpu.sampler({});
  buf(BUniform, f.uniform, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER);
  bi[BUniform].range = sizeof(FrameData);
  buf(BInstances, f.instances, S); buf(BJoints, f.joints, S); buf(BParticles, f.particles, S); buf(BDecals, f.decals, S); buf(BTrails, f.trails, S); buf(BUi, f.ui, S); buf(BEnergies, f.energies, S);
  img(BShadow, shadowSampler, shadowMap.view, kDepthReadLayout);
  img(BEnv, linearClamp, env.cube.view, kReadLayout);
  img(BBrdf, linearClamp, brdfLut.view, kReadLayout);
  img(BAo, nearest, level().aoDirections > 0 ? rt.ao.view : white.view, kReadLayout);
  img(BNoise, linearTile, noise.view, kReadLayout);
  img(BVeil, nearest, fd.veil.z > 0 ? rt.veil.view : white.view, kReadLayout);
  img(BDepth, nearest, rt.depth.view, kDepthReadLayout);
  img(BFont, linearClamp, font.view, kReadLayout);
  img(BIcons, linearClamp, icons.view ? icons.view : white.view, kReadLayout);
  img(BCover, linearClamp, cover.view ? cover.view : white.view, kReadLayout);
  img(BMoss, wrap, moss.view ? moss.view : white.view, kReadLayout);
  img(BMossNormal, wrap, mossNormal.view ? mossNormal.view : flatNormal.view, kReadLayout);
  img(BRipple, wrap, ripple.view ? ripple.view : flatNormal.view, kReadLayout);
  img(BGlass, nearest, glassMap.view, kReadLayout);
  img(BInset, linearClamp, insetThere && !insetNow ? insetTargets.ldr.view : white.view, kReadLayout);
  img(BWalls, linearClamp, walls.view ? walls.view : white.view, kReadLayout);
  img(BBays, linearClamp, bays.view ? bays.view : white.view, kReadLayout);
  img(BRubble, wrap, rubble.view ? rubble.view : white.view, kReadLayout);
  img(BLast, linearClamp, fd.mirror.x > 0 ? rt.hdr.view : white.view, kReadLayout);
  vkUpdateDescriptorSets(gpu.device, BCount, w, 0, nullptr);
}

// pass: 0 shadow, 1 depth, 2 colour, 3 glass seen from the sun. only: -1 everything, 0 static, 1 characters.
void Renderer::Impl::drawMeshes(VkCommandBuffer cmd, const std::vector<Batch>& batches, int pass, int only) {
  VkPipeline boundPipe = VK_NULL_HANDLE;
  VkDescriptorSet boundSet = VK_NULL_HANDLE;
  const GpuModel* boundModel = nullptr;
  int cull = -1, front = -1;
  const bool blended = &batches == &blendBatches;
  for (const Batch& b : batches) {
    if (only >= 0 && int(b.dynamic) != only) continue;
    if (blended && pass == 1 && !b.core) continue;
    const auto& set = pass == 3 ? pipes.glass : pass == 0 ? (b.masked ? pipes.shadowMasked : pipes.shadow) : pass == 1 ? (b.masked ? pipes.depthMasked : pipes.depth)
      : blended ? pipes.blend : b.dynamic ? (b.masked ? pipes.figureEqual : pipes.figure) : b.masked ? pipes.equal : b.plain ? pipes.solid : pipes.blend;
    const VkPipeline pipe = set[b.skinned];
    if (pipe != boundPipe) vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, boundPipe = pipe);
    if (int(b.twoSided) != cull) { cull = b.twoSided; vkCmdSetCullMode(cmd, cull ? VK_CULL_MODE_NONE : VK_CULL_MODE_BACK_BIT); }
    if (int(b.flipped) != front) { front = b.flipped; vkCmdSetFrontFace(cmd, front ? VK_FRONT_FACE_CLOCKWISE : VK_FRONT_FACE_COUNTER_CLOCKWISE); }
    if (b.model != boundModel) {
      boundModel = b.model;
      const VkBuffer vb[3] = {b.model->vertices.buffer, b.model->vertices.buffer, b.model->skin.buffer};
      const VkDeviceSize from[3] = {0, b.model->looksAt, 0};
      vkCmdBindVertexBuffers(cmd, 0, vb[2] ? 3 : 2, vb, from);
      vkCmdBindIndexBuffer(cmd, b.model->indices.buffer, 0, VK_INDEX_TYPE_UINT32);
    }
    const Primitive& p = b.model->data.prims[b.prim];
    if (pass >= 2 || b.masked) {
      const VkDescriptorSet s = b.model->sets[size_t(p.material)];
      if (s != boundSet) vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, meshLayout, 1, 1, &(boundSet = s), 0, nullptr);
    }
    vkCmdDrawIndexed(cmd, b.indices, b.count, b.from, p.vertexOffset, b.first);
  }
}

void Renderer::Impl::record(VkCommandBuffer cmd, Frame& f, uint32_t swapImage) {
  constexpr auto G = VK_PIPELINE_BIND_POINT_GRAPHICS;
  constexpr auto clear = VK_ATTACHMENT_LOAD_OP_CLEAR; constexpr auto load = VK_ATTACHMENT_LOAD_OP_LOAD; constexpr auto fresh = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
  constexpr auto store = VK_ATTACHMENT_STORE_OP_STORE; constexpr auto untouched = VK_ATTACHMENT_STORE_OP_NONE;
  const bool msaa = samples != VK_SAMPLE_COUNT_1_BIT;
  const auto push = [&](const Push& p, VkPipelineLayout l) { vkCmdPushConstants(cmd, l, kPushStages, 0, sizeof p, &p); };
  const auto full = [&](VkPipeline pipe, VkDescriptorSet set) {
    vkCmdBindPipeline(cmd, G, pipe);
    if (set) vkCmdBindDescriptorSets(cmd, G, postLayout, 1, 1, &set, 0, nullptr);
    vkCmdDraw(cmd, 3, 1, 0, 0);
  };
  const auto toColor = [&](const Image& im) { barrier(cmd, im.image, kColor, kUndefined, kColorLayout, {sync::sampled.stage | sync::color.stage, sync::color.access & VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT}, sync::color); };
  const auto toRead = [&](const Image& im) { barrier(cmd, im.image, kColor, kColorLayout, kReadLayout, sync::color, sync::sampled); };
  const auto toDepth = [&](const Image& im) { barrier(cmd, im.image, kDepthBit, kUndefined, kDepthLayout, {sync::depthRead.stage, sync::depth.access & VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT}, sync::depth); };
  const auto toDepthRead = [&](const Image& im) { barrier(cmd, im.image, kDepthBit, kDepthLayout, kDepthReadLayout, sync::depth, sync::depthRead); };
  vkCmdBindDescriptorSets(cmd, G, meshLayout, 0, 1, &f.set, 0, nullptr);

  const bool clocked = f.clock && !insetNow && !doorNow;
  const auto mark = [&](Mark m) { if (clocked) vkCmdWriteTimestamp2(cmd, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, f.clock, m); };
  if (clocked) { vkCmdResetQueryPool(cmd, f.clock, 0, MCount); f.timed = true, f.passing = passing; }
  mark(MBegin);

  // Sun shadows. Those of still things are kept in a map of their own; where something moves, the map in use is mended from it and drawn over.
  constexpr Sync drawnDepth{sync::depth.stage, sync::depth.access};
  Push view;
  view.u.x = 1;
  push(view, meshLayout);
  VkRenderingAttachmentInfo da{};
  if (!stillFresh) {
    barrier(cmd, stillShadow.image, kDepthBit, kUndefined, kDepthLayout, sync::copyRead, sync::depth);
    da = attach(stillShadow.view, kDepthLayout, clear, store);
    da.clearValue.depthStencil = {1, 0};
    beginPass(cmd, stillShadow.extent, nullptr, &da);
    drawMeshes(cmd, stillBatches, 0, -1);
    vkCmdEndRendering(cmd);
    barrier(cmd, stillShadow.image, kDepthBit, kDepthLayout, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, drawnDepth, sync::copyRead);
    toColor(glassMap);
    auto ga = attach(glassMap.view, kColorLayout, clear, store);
    ga.clearValue.color = {{1, 1, 1, 0}};
    beginPass(cmd, glassMap.extent, &ga, nullptr);
    drawMeshes(cmd, glassBatches, 3, -1);
    vkCmdEndRendering(cmd);
    toRead(glassMap);
    touched.assign(1, {{0, 0}, {shadowSize, shadowSize}});
  }
  if (!touched.empty() || !shadowBatches.empty()) {
    barrier(cmd, shadowMap.image, kDepthBit, stillFresh ? kDepthReadLayout : kUndefined, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, {sync::depthRead.stage, 0}, sync::copyWrite);
    // Pieces that meet are joined, so that no texel is written twice.
    for (size_t i = 0; i < touched.size(); ++i) for (size_t k = i + 1; k < touched.size(); ++k) {
      VkRect2D &x = touched[i], &y = touched[k];
      const int32_t l = std::max(x.offset.x, y.offset.x), t = std::max(x.offset.y, y.offset.y), r = std::min(x.offset.x + int32_t(x.extent.width), y.offset.x + int32_t(y.extent.width)), b = std::min(x.offset.y + int32_t(x.extent.height), y.offset.y + int32_t(y.extent.height));
      if (l >= r || t >= b) continue;
      const int32_t x0 = std::min(x.offset.x, y.offset.x), y0 = std::min(x.offset.y, y.offset.y);
      x.extent = {uint32_t(std::max(x.offset.x + int32_t(x.extent.width), y.offset.x + int32_t(y.extent.width)) - x0), uint32_t(std::max(x.offset.y + int32_t(x.extent.height), y.offset.y + int32_t(y.extent.height)) - y0)};
      x.offset = {x0, y0};
      touched.erase(touched.begin() + std::ptrdiff_t(k));
      k = i;                                 // it has grown and may meet others now
    }
    std::vector<VkImageCopy> mend;
    for (const VkRect2D& r : touched) {
      VkImageCopy c{};
      c.srcSubresource = c.dstSubresource = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 0, 1};
      c.srcOffset = c.dstOffset = {r.offset.x, r.offset.y, 0}; c.extent = {r.extent.width, r.extent.height, 1};
      mend.push_back(c);
    }
    if (!mend.empty()) vkCmdCopyImage(cmd, stillShadow.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, shadowMap.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, uint32_t(mend.size()), mend.data());
    barrier(cmd, shadowMap.image, kDepthBit, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, kDepthLayout, sync::copyWrite, sync::depth);
    if (!shadowBatches.empty()) {
      da = attach(shadowMap.view, kDepthLayout, load, store);
      beginPass(cmd, shadowMap.extent, nullptr, &da);
      drawMeshes(cmd, shadowBatches, 0, -1);
      vkCmdEndRendering(cmd);
    }
    toDepthRead(shadowMap);
    touched = moving;
  }
  mark(MShadow);

  // Depth first: the colour pass then shades every pixel once, and occlusion, decals and particles can read it.
  const Image& depthTarget = msaa ? rt.depthMs : rt.depth;
  toDepth(depthTarget);
  da = attach(depthTarget.view, kDepthLayout, clear, store);
  da.clearValue.depthStencil = {1, 0};
  beginPass(cmd, rt.size, nullptr, &da);
  view.u.x = 0;
  push(view, meshLayout);
  drawMeshes(cmd, solidBatches, 1, -1);
  drawMeshes(cmd, blendBatches, 1, -1);
  vkCmdEndRendering(cmd);
  toDepthRead(depthTarget);
  if (msaa) {
    toDepth(rt.depth);
    da = attach(rt.depth.view, kDepthLayout, fresh, store);
    beginPass(cmd, rt.size, nullptr, &da);
    full(pipes.depthResolve, rt.depthSet);
    vkCmdEndRendering(cmd);
    toDepthRead(rt.depth);
  }
  mark(MDepth);

  // Where the fog of war is settled.
  VkRenderingAttachmentInfo ca{};
  if (fd.veil.z > 0) {
    constexpr Sync anyShader{sync::sampled.stage | VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT, sync::sampled.access};      // sparks ask it once a corner
    barrier(cmd, rt.veil.image, kColor, kUndefined, kColorLayout, {anyShader.stage, 0}, sync::color);
    ca = attach(rt.veil.view, kColorLayout, fresh, store);
    beginPass(cmd, rt.veil.extent, &ca, nullptr);
    full(pipes.veil, VK_NULL_HANDLE);
    vkCmdEndRendering(cmd);
    barrier(cmd, rt.veil.image, kColor, kColorLayout, kReadLayout, sync::color, anyShader);
  }

  // Ambient occlusion.
  if (level().aoDirections > 0) {
  toColor(rt.aoRaw);
  ca = attach(rt.aoRaw.view, kColorLayout, fresh, store);
  beginPass(cmd, rt.aoRaw.extent, &ca, nullptr);
  full(pipes.ao, VK_NULL_HANDLE);
  vkCmdEndRendering(cmd);
  toRead(rt.aoRaw);
  toColor(rt.ao);
  ca = attach(rt.ao.view, kColorLayout, fresh, store);
  beginPass(cmd, rt.size, &ca, nullptr);
  full(pipes.aoBlur, rt.aoSet);
  vkCmdEndRendering(cmd);
  toRead(rt.ao);
  }
  mark(MOcclusion);

  // What the sun and the lamps do to the air.
  const bool air = (fd.air.x > 0 || fd.air.y > 0) && level().airSteps > 0;
  if (air) {
    toColor(rt.air);
    ca = attach(rt.air.view, kColorLayout, fresh, store);
    beginPass(cmd, rt.air.extent, &ca, nullptr);
    full(pipes.air, VK_NULL_HANDLE);
    vkCmdEndRendering(cmd);
    toRead(rt.air);
  }
  mark(MAir);

  // Lit scene. Decals go between the arena and the characters, so characters always stand on top of them.
  const Image& scene = msaa ? rt.ms : rt.hdr;
  toColor(scene);
  ca = attach(scene.view, kColorLayout, clear, store);
  da = attach(depthTarget.view, kDepthReadLayout, load, untouched);
  beginPass(cmd, rt.size, &ca, &da);
  push(view, meshLayout);
  drawMeshes(cmd, solidBatches, 2, 0);
  vkCmdBindPipeline(cmd, G, fd.page.x > 0 ? pipes.page : pipes.sky);
  vkCmdDraw(cmd, 3, 1, 0, 0);
  if (!decals.empty()) { vkCmdBindPipeline(cmd, G, pipes.decal); vkCmdDraw(cmd, 4, uint32_t(decals.size()), 0, 0); }
  drawMeshes(cmd, solidBatches, 2, 1);
  drawMeshes(cmd, blendBatches, 2, -1);
  vkCmdEndRendering(cmd);
  mark(MScene);
  if (msaa) {
    toRead(rt.ms);
    toColor(rt.hdr);
    ca = attach(rt.hdr.view, kColorLayout, fresh, store);
    beginPass(cmd, rt.size, &ca, nullptr);
    full(pipes.resolve, rt.resolveSet);
  } else {
    barrier(cmd, rt.hdr.image, kColor, kColorLayout, kColorLayout, sync::color, sync::color);
    ca = attach(rt.hdr.view, kColorLayout, load, store);
    beginPass(cmd, rt.size, &ca, nullptr);
  }
  if (air) full(pipes.airBlend, rt.airSet);
  if (!energies.empty()) vkCmdBindPipeline(cmd, G, pipes.energy);
  for (uint32_t i = 0; i < energies.size(); ++i) {
    const VkDescriptorSet there = energyViews[i] >= 0 ? doors[energyViews[i]].targets.compositeSet : rt.airSet;       // without a view it is not looked at
    vkCmdBindDescriptorSets(cmd, G, postLayout, 1, 1, &there, 0, nullptr);
    vkCmdDraw(cmd, 4, 1, 0, i);
  }
  if (!trailVerts.empty()) { vkCmdBindPipeline(cmd, G, pipes.trail); vkCmdDraw(cmd, uint32_t(trailVerts.size()), 1, 0, 0); }
  if (!particles.empty()) { vkCmdBindPipeline(cmd, G, pipes.particle); vkCmdDraw(cmd, 4, uint32_t(particles.size()), 0, 0); }
  vkCmdEndRendering(cmd);
  toRead(rt.hdr);
  mark(MEffects);
  if (doorNow) return;                       // the picture it is seen in does the rest

  // Bloom.
  Push p;
  for (size_t i = 0; i < rt.bloom.size(); ++i) {
    const VkExtent2D in = i ? rt.bloom[i - 1].extent : rt.hdr.extent;
    toColor(rt.bloom[i]);
    ca = attach(rt.bloom[i].view, kColorLayout, fresh, store);
    beginPass(cmd, rt.bloom[i].extent, &ca, nullptr);
    p.a = {1.f / float(in.width), 1.f / float(in.height), 0, 0};
    p.u.x = uint32_t(i);
    push(p, postLayout);
    full(pipes.bloomDown, rt.downSets[i]);
    vkCmdEndRendering(cmd);
    toRead(rt.bloom[i]);
  }
  for (size_t i = rt.bloom.size() - 1; i-- > 0;) {
    const VkExtent2D in = rt.bloom[i + 1].extent;
    barrier(cmd, rt.bloom[i].image, kColor, kReadLayout, kColorLayout, sync::sampled, sync::color);
    ca = attach(rt.bloom[i].view, kColorLayout, load, store);
    beginPass(cmd, rt.bloom[i].extent, &ca, nullptr);
    p.a = {1.f / float(in.width), 1.f / float(in.height), .85f, 0};
    push(p, postLayout);
    full(pipes.bloomUp, rt.upSets[i]);
    vkCmdEndRendering(cmd);
    toRead(rt.bloom[i]);
  }
  mark(MBloom);

  // Tonemap, then the interface on top.
  const bool direct = gpu.swapchain && !insetNow && pipes.uiThere;
  if (direct) barrier(cmd, gpu.swapImages[swapImage], kColor, kUndefined, kColorLayout, {sync::color.stage, 0}, sync::color);
  else barrier(cmd, rt.ldr.image, kColor, kUndefined, kColorLayout, {sync::sampled.stage | sync::color.stage | VK_PIPELINE_STAGE_2_TRANSFER_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT}, sync::color);
  ca = attach(direct ? gpu.swapViews[swapImage] : rt.ldr.view, kColorLayout, fresh, store);
  beginPass(cmd, rt.window, &ca, nullptr);
  const bool special = fd.envInfo.w != 0 || fd.lens.x > 0 || fd.page.x > 0 || fd.dark.x > 0 || fd.dark.z > 0 || fd.maw.w > 0 || fd.hearing.x > 0 || fd.mind.x > 0 || fd.mind.z > 0 || fd.mindAt.w > 0;
  full(direct ? pipes.composites[!special] : special ? pipes.composite : pipes.compositePlain, rt.compositeSet);
  if (!ui.empty()) { vkCmdBindPipeline(cmd, G, direct ? pipes.uiThere : pipes.ui); vkCmdDraw(cmd, fd.bent.x > 0 ? 2 * (kBentColumns + 1) : 4, uint32_t(ui.size()), 0, 0); }
  vkCmdEndRendering(cmd);
  if (direct) barrier(cmd, gpu.swapImages[swapImage], kColor, kColorLayout, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, sync::color, {sync::color.stage, 0});
  else toRead(rt.ldr);
  mark(MEnd);
  if (direct) return;
  if (!gpu.swapchain || insetNow) return;

  const VkImage out = gpu.swapImages[swapImage];
  barrier(cmd, out, kColor, kUndefined, kColorLayout, {sync::color.stage, 0}, sync::color);
  ca = attach(gpu.swapViews[swapImage], kColorLayout, fresh, store);
  beginPass(cmd, gpu.swapExtent, &ca, nullptr);
  p = {};
  p.u.x = gpu.swapFormat.format == VK_FORMAT_B8G8R8A8_SRGB || gpu.swapFormat.format == VK_FORMAT_R8G8B8A8_SRGB || gpu.swapFormat.format == VK_FORMAT_A8B8G8R8_SRGB_PACK32;
  push(p, postLayout);
  full(pipes.present, rt.presentSet);
  vkCmdEndRendering(cmd);
  barrier(cmd, out, kColor, kColorLayout, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, sync::color, {sync::color.stage, 0});
}

// Puts the second picture together and records it, before anything of the first one is.
bool Renderer::Impl::drawInset(const FrameScene& s, Frame& f, Frame& own) {
  // What the scene keeps from one frame to the next belongs to the first picture.
  const float radius = shadowRadius;
  const auto key = stillKey; const auto view = stillView; const bool moves = glassMoves;
  std::vector<VkRect2D> spoiled;
  std::swap(rt, insetTargets), std::swap(touched, spoiled);
  insetNow = true;
  bool ok = rt.size.width || createTargets(kInsetSize, kInsetSize);
  if (ok) {
    buildScene(s);
    fd.sunColor.w = 0, fd.detail = {0, 5, 1, 4};
    shadowBatches.clear(), stillFresh = true, moving.clear();
    ok = uploadFrame(own);
    if (ok) writeFrameSet(own), record(f.cmd, own, 0);
  }
  insetNow = false;
  std::swap(rt, insetTargets), std::swap(touched, spoiled);
  shadowRadius = radius, stillKey = key, stillView = view, glassMoves = moves;
  if (ok) insetThere = true;
  return ok;
}

bool Renderer::Impl::drawDoor(const FrameScene& s, Frame& f, View& v) {
  const float radius = shadowRadius;
  const auto key = stillKey; const auto view = stillView; const bool moves = glassMoves;
  std::vector<VkRect2D> spoiled;
  std::swap(rt, v.targets), std::swap(touched, spoiled);
  doorNow = true;
  const bool ok = rt.size.width || createTargets({16, 16}, kDoorSize);
  bool done = ok;
  if (ok) {
    buildScene(s);
    fd.detail = {std::min(fd.detail.x, 1.f), 5, 1, 4};
    shadowBatches.clear(), stillFresh = true, moving.clear(), ui.clear();
    Frame& own = v.frames[frameIndex];
    done = uploadFrame(own);
    if (done) writeFrameSet(own), record(f.cmd, own, 0), v.through = fd.vp[0];
  }
  doorNow = false;
  std::swap(rt, v.targets), std::swap(touched, spoiled);
  shadowRadius = radius, stillKey = key, stillView = view, glassMoves = moves;
  return v.there = done;
}

bool Renderer::Impl::draw(const FrameScene& s, std::string& error, const FrameScene* inset, const std::vector<FrameScene>* views) {
  if (!width || !height) return true;
  if (gpu.surface && (needSwapchain || !gpu.swapchain)) {
    if (!gpu.createSwapchain(width, height, error)) return false;
    needSwapchain = !gpu.swapchain;
    if (!gpu.swapchain) return true;                        // minimised
    if (!createPresentPipeline()) { error = kMemory; return false; }
  }
  const VkExtent2D want = gpu.surface ? gpu.swapExtent : VkExtent2D{width, height};
  // The scene may be smaller than the window; the interface never is.
  const auto fit = [&](float millions) { return std::min(1.f, std::sqrt(millions * 1e6f / (float(want.width) * float(want.height)))); };
  const float most = fixedShare > 0 ? std::min(fixedShare, 1.f) : std::max(fit(level().pixels) * kShares[share], fit(level().least));      // below that it only gets ugly
  const auto part = [&](uint32_t n) { return most > .97f ? n : std::max(16u, uint32_t(float(n) * most / 2 + .5f) * 2); };
  const VkExtent2D scene{std::min(part(want.width), want.width), std::min(part(want.height), want.height)};
  if ((want.width != rt.window.width || want.height != rt.window.height || scene.width != rt.size.width || scene.height != rt.size.height) && !createTargets(want, scene)) { error = kMemory; return false; }

  Frame& f = frames[frameIndex];
  const auto clock = [] { return std::chrono::steady_clock::now(); };
  const auto passed = [&](std::chrono::steady_clock::time_point from) { return std::chrono::duration<float, std::milli>(clock() - from).count(); };
  auto from = clock();
  waited = 0;
  if (vkWaitForFences(gpu.device, 1, &f.done, VK_TRUE, UINT64_MAX) != VK_SUCCESS) { error = kLost; return false; }
  waited += passed(from);
  gpu.collect();
  readClock(f);
  const auto begun = std::chrono::steady_clock::now();
  if (iconsChanged && !uploadIcons()) { error = kMemory; return false; }
  vkResetCommandPool(gpu.device, f.pool, 0);
  VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
  bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
  vkBeginCommandBuffer(f.cmd, &bi);
  if (inset && drawn && !drawInset(*inset, f, insets[frameIndex])) { error = kMemory; return false; }     // not in the very first frame: the shadow maps are not there yet
  for (View& v : doors) v.there = false;
  if (views && drawn) for (size_t i = 0; i < std::min(views->size(), size_t(kViews)); ++i) if (!drawDoor((*views)[i], f, doors[i])) { error = kMemory; return false; }
  buildScene(s);
  lastShade = {fd.vp[1], fd.shadowMat, fd.sunDir.w, fd.sunColor.w};
  buildMs += (std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - begun).count() - buildMs) * .1f;
  if (!uploadFrame(f)) { error = kMemory; return false; }
  writeFrameSet(f);

  uint32_t image = 0;
  if (gpu.surface) {
    from = clock();
    const VkResult r = vkAcquireNextImageKHR(gpu.device, gpu.swapchain, 1'000'000'000, f.acquired, VK_NULL_HANDLE, &image);
    waited += passed(from);
    if (r == VK_ERROR_OUT_OF_DATE_KHR || r == VK_ERROR_SURFACE_LOST_KHR) { needSwapchain = true; return true; }
    if (r == VK_TIMEOUT || r == VK_NOT_READY) return true;  // hidden window: skip the frame
    // Suboptimal still shows a picture. Some drivers report it for good, so only a real size change counts.
    if (r == VK_SUBOPTIMAL_KHR) needSwapchain = !gpu.swapchainFits();
    else if (r != VK_SUCCESS) { error = kLost; return false; }
  }
  record(f.cmd, f, image);
  if (vkEndCommandBuffer(f.cmd) != VK_SUCCESS) { error = kMemory; return false; }

  VkSemaphoreSubmitInfo wait{VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO}, signal{VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO};
  wait.semaphore = f.acquired; wait.stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
  VkCommandBufferSubmitInfo ci{VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO};
  ci.commandBuffer = f.cmd;
  VkSubmitInfo2 si{VK_STRUCTURE_TYPE_SUBMIT_INFO_2};
  si.commandBufferInfoCount = 1; si.pCommandBufferInfos = &ci;
  if (gpu.surface) {
    signal.semaphore = gpu.swapDone[image]; signal.stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
    si.waitSemaphoreInfoCount = 1; si.pWaitSemaphoreInfos = &wait; si.signalSemaphoreInfoCount = 1; si.pSignalSemaphoreInfos = &signal;
  }
  vkResetFences(gpu.device, 1, &f.done);
  if (vkQueueSubmit2(gpu.queue, 1, &si, f.done) != VK_SUCCESS) { error = kLost; ready = false; return false; }
  frameIndex = (frameIndex + 1) % kFrames;
  rt.lastVp = fd.vp[0], rt.last = true;
  drawn = true;
  if (gpu.surface) {
    VkPresentInfoKHR pi{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    pi.waitSemaphoreCount = 1; pi.pWaitSemaphores = &gpu.swapDone[image]; pi.swapchainCount = 1; pi.pSwapchains = &gpu.swapchain; pi.pImageIndices = &image;
    from = clock();
    const VkResult r = vkQueuePresentKHR(gpu.queue, &pi);
    waited += passed(from);
    if (r == VK_ERROR_OUT_OF_DATE_KHR || r == VK_ERROR_SURFACE_LOST_KHR || r == VK_ERROR_FULL_SCREEN_EXCLUSIVE_MODE_LOST_EXT) needSwapchain = true;
    else if (r == VK_SUBOPTIMAL_KHR) needSwapchain = needSwapchain || !gpu.swapchainFits();
    else if (r != VK_SUCCESS) { error = kLost; return false; }
  }
  return true;
}

bool Renderer::Impl::screenshot(const std::string& path) {
  if (!drawn || pipes.uiThere) return false;
  vkDeviceWaitIdle(gpu.device);
  const uint32_t w = rt.window.width, h = rt.window.height;
  Buffer back;
  if (!gpu.createBuffer(VkDeviceSize(w) * h * 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT, true, back, true)) return false;
  bool ok = gpu.once([&](VkCommandBuffer cmd) {
    barrier(cmd, rt.ldr.image, kColor, kReadLayout, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, sync::sampled, sync::copyRead);
    VkBufferImageCopy c{};
    c.imageSubresource = {kColor, 0, 0, 1}; c.imageExtent = {w, h, 1};
    vkCmdCopyImageToBuffer(cmd, rt.ldr.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, back.buffer, 1, &c);
    barrier(cmd, rt.ldr.image, kColor, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, kReadLayout, sync::copyRead, sync::sampled);
    VkMemoryBarrier2 m{VK_STRUCTURE_TYPE_MEMORY_BARRIER_2};
    m.srcStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT; m.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT; m.dstStageMask = VK_PIPELINE_STAGE_2_HOST_BIT; m.dstAccessMask = VK_ACCESS_2_HOST_READ_BIT;
    VkDependencyInfo d{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
    d.memoryBarrierCount = 1; d.pMemoryBarriers = &m;
    vkCmdPipelineBarrier2(cmd, &d);
  });
  if (ok) {
    std::ofstream out(pathFromUtf8(path), std::ios::binary);
    ok = out.good() && stbi_write_png_to_func([](void* u, void* data, int n) { static_cast<std::ofstream*>(u)->write(static_cast<const char*>(data), n); }, &out, int(w), int(h), 4, back.mapped, int(w) * 4) != 0;
    out.flush();
    ok = ok && out.good();
  }
  gpu.destroyBuffer(back);
  return ok;
}

// Public interface. Nothing thrown inside may cross it.
Renderer::Renderer() : p(std::make_unique<Impl>()) {}
Renderer::~Renderer() { if (p) p->destroy(); }
bool Renderer::init(const RendererConfig& c, std::string& error) {
  try { return p->init(c, error); } catch (const std::exception&) { error = "The graphics system could not start because memory ran out. Close other programs and try again."; return false; }
}
int Renderer::loadPicture(const std::string& rel, std::string& error, int cellsWide, int cellsHigh) {
  if (!p->ready) { error = "The graphics system isn't running."; return -1; }
  return p->addPicture(rel, uint32_t(std::max(cellsWide, 1)), uint32_t(std::max(cellsHigh, 1)), error);
}
ModelId Renderer::loadModel(const std::string& rel, std::string& error) {
  if (!p->ready) { error = "The graphics system isn't running."; return -1; }
  if (const auto it = p->byPath.find(rel); it != p->byPath.end()) return it->second;
  std::unique_ptr<GpuModel> m;
  try {
    std::shared_ptr<Impl::Loading> l;
    {
      std::unique_lock hold(p->loadLock);
      if (const auto it = p->loading.find(rel); it != p->loading.end()) {
        l = it->second;
        if (l->state == Impl::Loading::Running) p->loaded.wait(hold, [&] { return l->state == Impl::Loading::Done; });
        p->loading.erase(it);
      }
    }
    if (!l || l->state == Impl::Loading::Waiting) l = std::make_shared<Impl::Loading>(), p->readModel(rel, *l);   // nobody has begun: quicker to do it here
    m = std::move(l->model);
    if (!m) { error = l->error; return -1; }
    if (!p->finishModel(*m)) { p->gpu.collect(true); p->destroyModel(*m); error = "The model " + rel + " doesn't fit in the graphics card's memory. Close other programs and try again."; return -1; }
    p->models.reserve(p->models.size() + 1);
    const ModelId id = ModelId(p->models.size());
    p->byPath.emplace(rel, id);
    p->models.push_back(std::move(m));
    return id;
  } catch (const std::exception&) { if (m) p->gpu.collect(true), p->destroyModel(*m); error = "The model " + rel + " could not be loaded because memory ran out."; return -1; }
}
void Renderer::fetch(const std::vector<std::string>& rels, bool first) {
  if (!p->ready) return;
  size_t added = 0;
  try {
    const std::lock_guard hold(p->loadLock);
    long order = first ? -(p->orders += long(rels.size())) - 1 : p->orders;
    for (const std::string& r : rels) {
      if (p->byPath.count(r)) continue;
      auto& l = p->loading[r];
      if (!l) l = std::make_shared<Impl::Loading>(), l->order = order++, ++added;
      else if (first) l->order = order++;
    }
    if (!first) p->orders = order;
  } catch (const std::exception&) {}
  for (size_t i = 0; i < added; ++i) try { p->workers.post([impl = p.get()] { impl->readNext(); }); } catch (const std::exception&) {}
}
bool Renderer::fetched(const std::string& rel) const {
  const std::lock_guard hold(p->loadLock);
  const auto it = p->loading.find(rel);
  return it == p->loading.end() || it->second->state == Impl::Loading::Done;
}
bool Renderer::loadCover(const std::string& rel, std::string& error) {
  if (!p->ready) { error = "The graphics system isn't running."; return false; }
  try { return p->loadCover(rel, error); } catch (const std::exception&) { error = "The picture " + rel + " could not be loaded because memory ran out."; return false; }
}
glm::vec4 Renderer::coverAt(glm::vec2 pos, glm::vec2 half) const {
  const glm::ivec2 size = p->coarseSize;
  if (size.x < 1 || size.y < 1 || !(half.x > 0) || !(half.y > 0)) return {0, 0, 0, 1};
  const glm::vec2 at = (pos / half * .5f + .5f) * glm::vec2(size);
  if (!(at.x >= 0) || !(at.y >= 0) || at.x >= float(size.x) || at.y >= float(size.y)) return {0, 0, 0, 1};
  return glm::vec4(p->coarse[size_t(int(at.y)) * size_t(size.x) + size_t(int(at.x))]) / 255.f;
}
bool Renderer::loadPage(const Page& page, std::string& error) {
  if (!p->ready) { error = "The graphics system isn't running."; return false; }
  try { return p->loadPage(page, error); } catch (const std::exception&) { error = "The pictures of the flat world could not be loaded because memory ran out."; return false; }
}
void Renderer::patchPage(glm::ivec2 at, glm::ivec2 size, const std::vector<uint8_t>& walls) { if (p->ready) try { p->patchPage(at, size, walls); } catch (const std::exception&) {} }
bool Renderer::loadEnvironment(const std::string& rel, std::string& error) {
  if (!p->ready) { error = "The graphics system isn't running."; return false; }
  try {
    std::vector<unsigned char> bytes;
    if (!readFile(p->assetPath(rel), bytes)) { error = "The sky file " + rel + " could not be opened."; return false; }
    int w = 0, h = 0, comp = 0;
    float* px = stbi_loadf_from_memory(bytes.data(), int(bytes.size()), &w, &h, &comp, 4);
    if (!px || w < 4 || h < 2) { stbi_image_free(px); error = "The sky file " + rel + " is damaged or isn't an .hdr image."; return false; }
    std::vector<glm::vec4> v(size_t(w) * size_t(h));
    std::memcpy(static_cast<void*>(v.data()), px, v.size() * sizeof(glm::vec4));
    stbi_image_free(px);
    if (!p->buildEnvironment(std::move(v), w, h)) { error = kMemory; return false; }
    return true;
  } catch (const std::exception&) { error = "The sky file " + rel + " could not be loaded because memory ran out."; return false; }
}
void Renderer::setScenery(const std::vector<Instance>& all) { if (p->ready) try { p->setScenery(all); } catch (const std::exception&) {} }
void Renderer::setBreakable(const std::map<std::string, bool>& models) { const std::lock_guard hold(p->loadLock); p->breakable = models; }
const ModelInfo& Renderer::info(ModelId id) const {
  static const ModelInfo none;
  return id >= 0 && size_t(id) < p->models.size() ? p->models[size_t(id)]->data.info : none;
}
int Renderer::node(ModelId id, const std::string& name) const {
  if (id < 0 || size_t(id) >= p->models.size()) return -1;
  const auto& nodes = p->models[size_t(id)]->data.nodes;
  for (size_t i = 0; i < nodes.size(); ++i) if (nodes[i].name == name) return int(i);
  return -1;
}
std::vector<Renderer::NodeInfo> Renderer::nodes(ModelId id) const {
  std::vector<NodeInfo> all;
  if (id < 0 || size_t(id) >= p->models.size()) return all;
  const ModelData& m = p->models[size_t(id)]->data;
  for (size_t i = 0; i < m.nodes.size(); ++i) all.push_back({m.nodes[i].name, m.nodes[i].parent, glm::vec3(m.restGlobals[i][3])});
  return all;
}
bool Renderer::nodeTransform(const Instance& in, int node, glm::mat4& world) const {
  try { return p->nodeWorld(in, node, p->query, world); } catch (const std::exception&) { return false; }
}
void Renderer::resize(int w, int h) {
  p->width = uint32_t(std::max(w, 0));
  p->height = uint32_t(std::max(h, 0));
  if (p->gpu.surface && (p->width != p->gpu.swapExtent.width || p->height != p->gpu.swapExtent.height)) p->needSwapchain = true;
}
// The same eye, moved as far as the other end is away, and turned to it. What is behind the doorway there then lines up with the edges of the one here.
Camera Renderer::lookThrough(const Camera& from, const Energy& d) {
  Camera c = from;
  const glm::vec3 middle = d.pos + glm::vec3(0, d.half.y * .9f, 0);
  c.eye = from.eye + d.beyond, c.target = middle + d.beyond;
  const float away = std::max(glm::distance(from.eye, middle), .6f);
  c.fovY = glm::clamp(2 * std::atan(std::max(d.half.x, d.half.y) * 1.04f * d.wide / away), .05f, 1.5f);
  return c;
}
bool Renderer::draw(const FrameScene& s, std::string& error, const FrameScene* inset, const std::vector<FrameScene>* views) {
  if (!p->ready) { error = "The graphics system isn't running."; return false; }
  try { return p->draw(s, error, inset, views); } catch (const std::exception&) { error = "The game ran out of memory while drawing."; return false; }
}
bool Renderer::screenshot(const std::string& path) {
  if (!p->ready) return false;
  try { return p->screenshot(path); } catch (const std::exception&) { return false; }
}
glm::vec2 Renderer::textSize(const std::string& s, float size, int face, float tracking) { return Impl::measure(s, size, face, tracking); }
void Renderer::setQuality(Quality q) { if (p->ready) p->setQuality(q); }
Quality Renderer::quality() const { return p->quality; }
void Renderer::setVsync(bool on) {
  if (!p->ready || p->gpu.vsync == on) return;
  p->cfg.vsync = p->gpu.vsync = on;
  if (p->gpu.surface) p->needSwapchain = true;
}
void Renderer::setScale(float share) {
  share = share > 0 ? glm::clamp(share, .25f, 1.f) : 0.f;
  if (p->fixedShare == share) return;
  p->fixedShare = share, p->share = p->slow = p->quick = p->late = 0;
}
Quality Renderer::suggested() {
  const auto& g = p->gpu;
  const bool own = g.props.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU;
  if (!own && g.props.deviceType != VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU) return Quality::Low;
  if (p->strength < 0) p->strength = p->probe();
  if (p->strength == 0) return own ? Quality::Medium : Quality::Low;      // it can't be measured
  if (own && p->strength > 4500 && g.localMemory > (VkDeviceSize(11) << 29)) return Quality::High;      // 5.5 GB
  return p->strength > 1300 ? Quality::Medium : Quality::Low;
}
bool Renderer::struggling() const { return p->late > 180; }
float Renderer::cardTime() const { return p->gpuMs; }
float Renderer::waited() const { return p->waited; }
std::string Renderer::report() const {
  char line[256];
  const auto& r = p->rt;
  std::snprintf(line, sizeof line, "Picture %u x %u, shown at %u x %u, quality %s\n", r.size.width, r.size.height, r.window.width, r.window.height, p->level().name);
  std::string all = line;
  if (p->gpuMs > 0) {
    const float* m = p->marks;
    std::snprintf(line, sizeof line, "Shadows %.1f, depth %.1f, creases %.1f, air %.1f, scene %.1f, effects %.1f, bloom %.1f, finish %.1f\n",
      double(m[MShadow]), double(m[MDepth]), double(m[MOcclusion]), double(m[MAir]), double(m[MScene]), double(m[MEffects]), double(m[MBloom]), double(m[MEnd]));
    all += line;
  }
  std::snprintf(line, sizeof line, "%.2f million triangles, %u draws, scene list %.1f ms, textures %.0f MB, shapes %.0f MB", double(p->triangles) * 1e-6, p->drawn_, double(p->buildMs), double(p->textureBytes.load()) / 1048576.0, double(p->geometryBytes.load()) / 1048576.0);
  all += line;
  if (p->strength > 0) std::snprintf(line, sizeof line, ", card strength %.0f", double(p->strength)), all += line;
  return all;
}
std::string Renderer::deviceName() const { return p->gpu.physical ? p->gpu.props.deviceName : ""; }
int Renderer::validationErrors() const { return p->gpu.errors; }
}  // namespace vor
