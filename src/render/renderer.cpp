#include "impl.h"
#include <algorithm>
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
  const VkPhysicalDeviceLimits& lim = gpu.props.limits;
  const VkSampleCountFlags counts = lim.framebufferColorSampleCounts & lim.framebufferDepthSampleCounts & lim.sampledImageColorSampleCounts & lim.sampledImageDepthSampleCounts;
  for (int s = 1; s <= std::clamp(c.msaa, 1, 8); s *= 2) if (counts & VkSampleCountFlags(s)) samples = VkSampleCountFlagBits(s);
  shadowSize = std::clamp(uint32_t(std::max(c.shadowSize, 256)), 256u, std::min(8192u, lim.maxImageDimension2D));
  maxTexture = int(std::min(2048u, lim.maxImageDimension2D));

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
  if (!makeSampler(VK_FILTER_LINEAR, edge, edge, false, linearClamp) || !makeSampler(VK_FILTER_LINEAR, repeat, edge, false, linearRepeat) || !makeSampler(VK_FILTER_NEAREST, edge, edge, false, nearest)
      || !makeSampler(fp.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT ? VK_FILTER_LINEAR : VK_FILTER_NEAREST, border, border, true, shadowSampler)) return false;

  if (!createLayouts()) return false;
  if (!createPipelines()) { error = "Your graphics driver could not prepare the game's shaders. Update it from your GPU maker's site."; return false; }
  constexpr VkImageUsageFlags dsUsage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
  if (!gpu.createImage({kDepth, shadowSize, shadowSize, 1, 1, VK_SAMPLE_COUNT_1_BIT, dsUsage}, shadowMap)) return false;
  const uint32_t glassSize = std::min(shadowSize, 2048u);
  if (!gpu.createImage({kHdr, glassSize, glassSize, 1, 1, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT}, glassMap)) return false;
  const uint8_t w[4] = {255, 255, 255, 255}, n[4] = {128, 128, 255, 255};
  if (!uploadImage(w, 1, 1, VK_FORMAT_R8G8B8A8_UNORM, 4, false, white) || !uploadImage(n, 1, 1, VK_FORMAT_R8G8B8A8_UNORM, 4, false, flatNormal)) return false;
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
  }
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
  if (gpu.device) {
    vkDeviceWaitIdle(gpu.device);
    for (auto& m : models) destroyModel(*m);
    models.clear();
    destroyTargets();
    for (Frame& f : frames) {
      vkDestroyCommandPool(gpu.device, f.pool, nullptr);
      vkDestroyFence(gpu.device, f.done, nullptr);
      vkDestroySemaphore(gpu.device, f.acquired, nullptr);
      for (Buffer* b : {&f.uniform, &f.instances, &f.joints, &f.particles, &f.decals, &f.trails, &f.ui}) gpu.destroyBuffer(*b);
    }
    for (auto& s : shared) gpu.destroyImage(s.second);
    shared.clear();
    forgetShared();
    for (Image* im : {&shadowMap, &glassMap, &brdfLut, &font, &icons, &white, &flatNormal, &cover, &moss, &mossNormal, &ripple, &env.cube}) gpu.destroyImage(*im);
    for (VkSampler s : {linearClamp, linearRepeat, nearest, shadowSampler}) vkDestroySampler(gpu.device, s, nullptr);
    destroyPipelines();
  }
  gpu.destroy();
}

void Renderer::Impl::destroyTargets() {
  for (Image* im : {&rt.ms, &rt.depthMs, &rt.hdr, &rt.depth, &rt.aoRaw, &rt.ao, &rt.air, &rt.ldr}) gpu.destroyImage(*im);
  for (Image& im : rt.bloom) gpu.destroyImage(im);
  const auto drop = [&](VkDescriptorSet s) { if (s) vkFreeDescriptorSets(gpu.device, gpu.descriptors, 1, &s); };
  for (VkDescriptorSet s : {rt.resolveSet, rt.depthSet, rt.aoSet, rt.airSet, rt.compositeSet, rt.presentSet}) drop(s);
  for (VkDescriptorSet s : rt.downSets) drop(s);
  for (VkDescriptorSet s : rt.upSets) drop(s);
  rt = {};
  drawn = false;
}

bool Renderer::Impl::createTargets(uint32_t w, uint32_t h) {
  vkDeviceWaitIdle(gpu.device);
  destroyTargets();
  constexpr VkImageUsageFlags color = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, depth = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
  constexpr auto one = VK_SAMPLE_COUNT_1_BIT;
  const uint32_t hw = std::max(1u, (w + 1) / 2), hh = std::max(1u, (h + 1) / 2);
  bool ok = gpu.createImage({kHdr, w, h, 1, 1, one, color}, rt.hdr) && gpu.createImage({kDepth, w, h, 1, 1, one, depth}, rt.depth)
    && gpu.createImage({kHdr, hw, hh, 1, 1, one, color}, rt.air) && gpu.createImage({kAo, hw, hh, 1, 1, one, color}, rt.aoRaw) && gpu.createImage({kAo, w, h, 1, 1, one, color}, rt.ao)
    && gpu.createImage({kLdr, w, h, 1, 1, one, color | VK_IMAGE_USAGE_TRANSFER_SRC_BIT}, rt.ldr);
  if (samples != one) ok = ok && gpu.createImage({kHdr, w, h, 1, 1, samples, color}, rt.ms) && gpu.createImage({kDepth, w, h, 1, 1, samples, depth}, rt.depthMs);
  uint32_t bw = hw, bh = hh;
  for (uint32_t i = 0; i < kBloomLevels && ok; ++i) {
    rt.bloom.emplace_back();
    ok = gpu.createImage({kHdr, bw, bh, 1, 1, one, color}, rt.bloom.back());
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
  set(rt.airSet, {{rt.air.view, nearest}});
  if (ok) set(rt.compositeSet, {{rt.hdr.view, linearClamp}, {rt.bloom[0].view, linearClamp}});
  set(rt.presentSet, {{rt.ldr.view, linearClamp}});
  rt.downSets.resize(rt.bloom.size());
  rt.upSets.resize(rt.bloom.size());
  for (size_t i = 0; i < rt.bloom.size(); ++i) set(rt.downSets[i], {{i ? rt.bloom[i - 1].view : rt.hdr.view, linearClamp}});
  for (size_t i = 0; i + 1 < rt.bloom.size(); ++i) set(rt.upSets[i], {{rt.bloom[i + 1].view, linearClamp}});
  if (!ok) { destroyTargets(); return false; }
  rt.size = {w, h};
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
  return put(f.instances, recs) && put(f.joints, joints) && put(f.particles, particles) && put(f.decals, decals) && put(f.trails, trailVerts) && put(f.ui, ui);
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
  buf(BInstances, f.instances, S); buf(BJoints, f.joints, S); buf(BParticles, f.particles, S); buf(BDecals, f.decals, S); buf(BTrails, f.trails, S); buf(BUi, f.ui, S);
  img(BShadow, shadowSampler, shadowMap.view, kDepthReadLayout);
  img(BEnv, linearClamp, env.cube.view, kReadLayout);
  img(BBrdf, linearClamp, brdfLut.view, kReadLayout);
  img(BAo, nearest, rt.ao.view, kReadLayout);
  img(BDepth, nearest, rt.depth.view, kDepthReadLayout);
  img(BFont, linearClamp, font.view, kReadLayout);
  img(BIcons, linearClamp, icons.view ? icons.view : white.view, kReadLayout);
  img(BCover, linearClamp, cover.view ? cover.view : white.view, kReadLayout);
  img(BMoss, wrap, moss.view ? moss.view : white.view, kReadLayout);
  img(BMossNormal, wrap, mossNormal.view ? mossNormal.view : flatNormal.view, kReadLayout);
  img(BRipple, wrap, ripple.view ? ripple.view : flatNormal.view, kReadLayout);
  img(BGlass, nearest, glassMap.view, kReadLayout);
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
    const auto& set = pass == 3 ? pipes.glass : pass == 0 ? (b.masked ? pipes.shadowMasked : pipes.shadow) : pass == 1 ? (b.masked ? pipes.depthMasked : pipes.depth) : blended ? pipes.blend : b.masked ? pipes.equal : pipes.solid;
    const VkPipeline pipe = set[b.skinned];
    if (pipe != boundPipe) vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, boundPipe = pipe);
    if (int(b.twoSided) != cull) { cull = b.twoSided; vkCmdSetCullMode(cmd, cull ? VK_CULL_MODE_NONE : VK_CULL_MODE_BACK_BIT); }
    if (int(b.flipped) != front) { front = b.flipped; vkCmdSetFrontFace(cmd, front ? VK_FRONT_FACE_CLOCKWISE : VK_FRONT_FACE_COUNTER_CLOCKWISE); }
    if (b.model != boundModel) {
      boundModel = b.model;
      const VkBuffer vb[2] = {b.model->vertices.buffer, b.model->skin.buffer};
      const VkDeviceSize zero[2] = {0, 0};
      vkCmdBindVertexBuffers(cmd, 0, vb[1] ? 2 : 1, vb, zero);
      vkCmdBindIndexBuffer(cmd, b.model->indices.buffer, 0, VK_INDEX_TYPE_UINT32);
    }
    const Primitive& p = b.model->data.prims[b.prim];
    if (pass >= 2 || b.masked) {
      const VkDescriptorSet s = b.model->sets[size_t(p.material)];
      if (s != boundSet) vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, meshLayout, 1, 1, &(boundSet = s), 0, nullptr);
    }
    vkCmdDrawIndexed(cmd, p.indexCount, b.count, p.firstIndex, p.vertexOffset, b.first);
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

  // Sun shadows.
  toDepth(shadowMap);
  auto da = attach(shadowMap.view, kDepthLayout, clear, store);
  da.clearValue.depthStencil = {1, 0};
  beginPass(cmd, shadowMap.extent, nullptr, &da);
  Push view;
  view.u.x = 1;
  push(view, meshLayout);
  drawMeshes(cmd, shadowBatches, 0, -1);
  vkCmdEndRendering(cmd);
  toDepthRead(shadowMap);
  toColor(glassMap);
  auto ga = attach(glassMap.view, kColorLayout, clear, store);
  ga.clearValue.color = {{1, 1, 1, 0}};
  beginPass(cmd, glassMap.extent, &ga, nullptr);
  drawMeshes(cmd, glassBatches, 3, -1);
  vkCmdEndRendering(cmd);
  toRead(glassMap);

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

  // Ambient occlusion.
  toColor(rt.aoRaw);
  auto ca = attach(rt.aoRaw.view, kColorLayout, fresh, store);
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

  // What the sun and the lamps do to the air.
  const bool air = fd.air.x > 0 || fd.air.y > 0;
  if (air) {
    toColor(rt.air);
    ca = attach(rt.air.view, kColorLayout, fresh, store);
    beginPass(cmd, rt.air.extent, &ca, nullptr);
    full(pipes.air, VK_NULL_HANDLE);
    vkCmdEndRendering(cmd);
    toRead(rt.air);
  }

  // Lit scene. Decals go between the arena and the characters, so characters always stand on top of them.
  const Image& scene = msaa ? rt.ms : rt.hdr;
  toColor(scene);
  ca = attach(scene.view, kColorLayout, clear, store);
  da = attach(depthTarget.view, kDepthReadLayout, load, untouched);
  beginPass(cmd, rt.size, &ca, &da);
  push(view, meshLayout);
  drawMeshes(cmd, solidBatches, 2, 0);
  vkCmdBindPipeline(cmd, G, pipes.sky);
  vkCmdDraw(cmd, 3, 1, 0, 0);
  if (!decals.empty()) { vkCmdBindPipeline(cmd, G, pipes.decal); vkCmdDraw(cmd, 4, uint32_t(decals.size()), 0, 0); }
  drawMeshes(cmd, solidBatches, 2, 1);
  drawMeshes(cmd, blendBatches, 2, -1);
  vkCmdEndRendering(cmd);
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
  if (!trailVerts.empty()) { vkCmdBindPipeline(cmd, G, pipes.trail); vkCmdDraw(cmd, uint32_t(trailVerts.size()), 1, 0, 0); }
  if (!particles.empty()) { vkCmdBindPipeline(cmd, G, pipes.particle); vkCmdDraw(cmd, 4, uint32_t(particles.size()), 0, 0); }
  vkCmdEndRendering(cmd);
  toRead(rt.hdr);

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

  // Tonemap, then the interface on top.
  barrier(cmd, rt.ldr.image, kColor, kUndefined, kColorLayout, {sync::sampled.stage | sync::color.stage | VK_PIPELINE_STAGE_2_TRANSFER_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT}, sync::color);
  ca = attach(rt.ldr.view, kColorLayout, fresh, store);
  beginPass(cmd, rt.size, &ca, nullptr);
  full(pipes.composite, rt.compositeSet);
  if (!ui.empty()) { vkCmdBindPipeline(cmd, G, pipes.ui); vkCmdDraw(cmd, 4, uint32_t(ui.size()), 0, 0); }
  vkCmdEndRendering(cmd);
  toRead(rt.ldr);
  if (!gpu.swapchain) return;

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

bool Renderer::Impl::draw(const FrameScene& s, std::string& error) {
  if (!width || !height) return true;
  if (gpu.surface && (needSwapchain || !gpu.swapchain)) {
    if (!gpu.createSwapchain(width, height, error)) return false;
    needSwapchain = !gpu.swapchain;
    if (!gpu.swapchain) return true;                        // minimised
    if (!createPresentPipeline()) { error = kMemory; return false; }
  }
  const VkExtent2D want = gpu.surface ? gpu.swapExtent : VkExtent2D{width, height};
  if ((want.width != rt.size.width || want.height != rt.size.height) && !createTargets(want.width, want.height)) { error = kMemory; return false; }

  Frame& f = frames[frameIndex];
  if (vkWaitForFences(gpu.device, 1, &f.done, VK_TRUE, UINT64_MAX) != VK_SUCCESS) { error = kLost; return false; }
  buildScene(s);
  if (iconsChanged && !uploadIcons()) { error = kMemory; return false; }
  if (!uploadFrame(f)) { error = kMemory; return false; }
  writeFrameSet(f);

  uint32_t image = 0;
  if (gpu.surface) {
    const VkResult r = vkAcquireNextImageKHR(gpu.device, gpu.swapchain, 1'000'000'000, f.acquired, VK_NULL_HANDLE, &image);
    if (r == VK_ERROR_OUT_OF_DATE_KHR || r == VK_ERROR_SURFACE_LOST_KHR) { needSwapchain = true; return true; }
    if (r == VK_TIMEOUT || r == VK_NOT_READY) return true;  // hidden window: skip the frame
    // Suboptimal still shows a picture. Some drivers report it for good, so only a real size change counts.
    if (r == VK_SUBOPTIMAL_KHR) needSwapchain = !gpu.swapchainFits();
    else if (r != VK_SUCCESS) { error = kLost; return false; }
  }
  vkResetCommandPool(gpu.device, f.pool, 0);
  VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
  bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
  vkBeginCommandBuffer(f.cmd, &bi);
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
  drawn = true;
  if (gpu.surface) {
    VkPresentInfoKHR pi{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    pi.waitSemaphoreCount = 1; pi.pWaitSemaphores = &gpu.swapDone[image]; pi.swapchainCount = 1; pi.pSwapchains = &gpu.swapchain; pi.pImageIndices = &image;
    const VkResult r = vkQueuePresentKHR(gpu.queue, &pi);
    if (r == VK_ERROR_OUT_OF_DATE_KHR || r == VK_ERROR_SURFACE_LOST_KHR || r == VK_ERROR_FULL_SCREEN_EXCLUSIVE_MODE_LOST_EXT) needSwapchain = true;
    else if (r == VK_SUBOPTIMAL_KHR) needSwapchain = needSwapchain || !gpu.swapchainFits();
    else if (r != VK_SUCCESS) { error = kLost; return false; }
  }
  return true;
}

bool Renderer::Impl::screenshot(const std::string& path) {
  if (!drawn) return false;
  vkDeviceWaitIdle(gpu.device);
  const uint32_t w = rt.size.width, h = rt.size.height;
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
    {
      const std::lock_guard hold(p->fetchedLock);
      if (auto it = p->fetched.find(rel); it != p->fetched.end()) {
        m = std::move(it->second.model);
        error = it->second.error;
        p->fetched.erase(it);
        if (!m) return -1;
      }
    }
    if (!m) {
      m = std::make_unique<GpuModel>();
      if (!loadGltf(p->assetPath(rel), p->maxTexture, m->data, error)) return -1;
    }
    if (!p->uploadModel(*m)) { p->destroyModel(*m); error = "The model " + rel + " doesn't fit in the graphics card's memory. Close other programs and try again."; return -1; }
    p->models.reserve(p->models.size() + 1);
    const ModelId id = ModelId(p->models.size());
    p->byPath.emplace(rel, id);
    p->models.push_back(std::move(m));
    return id;
  } catch (const std::exception&) { if (m) p->destroyModel(*m); error = "The model " + rel + " could not be loaded because memory ran out."; return -1; }
}
void Renderer::fetch(std::vector<std::string> rels) {
  if (!p->ready || rels.empty() || fetching()) return;           // whatever is not fetched simply loads when it is needed
  std::erase_if(rels, [&](const std::string& r) { return p->byPath.count(r) > 0; });
  try {
    p->fetchJob = std::async(std::launch::async, [this, rels = std::move(rels), limit = p->maxTexture] {
      for (const std::string& r : rels) try {
        Impl::Fetched f;
        f.model = std::make_unique<GpuModel>();
        if (!loadGltf(p->assetPath(r), limit, f.model->data, f.error)) f.model.reset();
        const std::lock_guard hold(p->fetchedLock);
        p->fetched.insert_or_assign(r, std::move(f));
      } catch (const std::exception&) {}
    });
  } catch (const std::exception&) {}
}
bool Renderer::fetching() const { return p->fetchJob.valid() && p->fetchJob.wait_for(std::chrono::seconds(0)) != std::future_status::ready; }
bool Renderer::loadCover(const std::string& rel, std::string& error) {
  if (!p->ready) { error = "The graphics system isn't running."; return false; }
  try { return p->loadCover(rel, error); } catch (const std::exception&) { error = "The picture " + rel + " could not be loaded because memory ran out."; return false; }
}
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
bool Renderer::nodeTransform(const Instance& in, int node, glm::mat4& world) const {
  try { return p->nodeWorld(in, node, p->query, world); } catch (const std::exception&) { return false; }
}
void Renderer::resize(int w, int h) {
  p->width = uint32_t(std::max(w, 0));
  p->height = uint32_t(std::max(h, 0));
  if (p->gpu.surface && (p->width != p->gpu.swapExtent.width || p->height != p->gpu.swapExtent.height)) p->needSwapchain = true;
}
bool Renderer::draw(const FrameScene& s, std::string& error) {
  if (!p->ready) { error = "The graphics system isn't running."; return false; }
  try { return p->draw(s, error); } catch (const std::exception&) { error = "The game ran out of memory while drawing."; return false; }
}
bool Renderer::screenshot(const std::string& path) {
  if (!p->ready) return false;
  try { return p->screenshot(path); } catch (const std::exception&) { return false; }
}
glm::vec2 Renderer::textSize(const std::string& s, float size, int face, float tracking) { return Impl::measure(s, size, face, tracking); }
std::string Renderer::deviceName() const { return p->gpu.physical ? p->gpu.props.deviceName : ""; }
int Renderer::validationErrors() const { return p->gpu.errors; }
}  // namespace vor
