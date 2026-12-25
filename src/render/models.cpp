#include "impl.h"
#include <algorithm>
#include <cstring>

namespace vor {
namespace {
uint32_t mipCount(uint32_t w, uint32_t h) { uint32_t n = 1; while (w > 1 || h > 1) { w = std::max(1u, w / 2); h = std::max(1u, h / 2); ++n; } return n; }

// Copies level 0 from a buffer and builds the rest by blitting; ends ready for sampling.
void recordUpload(VkCommandBuffer cmd, VkBuffer src, VkDeviceSize offset, const Image& im) {
  constexpr auto color = VK_IMAGE_ASPECT_COLOR_BIT;
  barrier(cmd, im.image, color, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, sync::none, sync::copyWrite);
  VkBufferImageCopy copy{};
  copy.bufferOffset = offset; copy.imageSubresource = {color, 0, 0, 1}; copy.imageExtent = {im.extent.width, im.extent.height, 1};
  vkCmdCopyBufferToImage(cmd, src, im.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
  int32_t w = int32_t(im.extent.width), h = int32_t(im.extent.height);
  for (uint32_t m = 1; m < im.mips; ++m) {
    barrier(cmd, im.image, color, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, sync::copyWrite, sync::copyRead, m - 1, 1);
    const int32_t nw = std::max(1, w / 2), nh = std::max(1, h / 2);
    VkImageBlit b{};
    b.srcSubresource = {color, m - 1, 0, 1}; b.srcOffsets[1] = {w, h, 1}; b.dstSubresource = {color, m, 0, 1}; b.dstOffsets[1] = {nw, nh, 1};
    vkCmdBlitImage(cmd, im.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, im.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &b, VK_FILTER_LINEAR);
    w = nw; h = nh;
  }
  if (im.mips > 1) barrier(cmd, im.image, color, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, sync::copyRead, sync::sampled, 0, im.mips - 1);
  barrier(cmd, im.image, color, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, sync::copyWrite, sync::sampled, im.mips - 1, 1);
}
constexpr VkImageUsageFlags kTextureUsage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
}  // namespace

bool Renderer::Impl::uploadImage(const void* px, uint32_t w, uint32_t h, VkFormat format, uint32_t pixelBytes, bool mips, Image& im) {
  Buffer staging;
  const VkDeviceSize bytes = VkDeviceSize(w) * h * pixelBytes;
  bool ok = gpu.createBuffer(bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, staging)
    && gpu.createImage({format, w, h, mips ? mipCount(w, h) : 1, 1, VK_SAMPLE_COUNT_1_BIT, kTextureUsage}, im);
  if (ok) {
    std::memcpy(staging.mapped, px, size_t(bytes));
    ok = gpu.once([&](VkCommandBuffer cmd) { recordUpload(cmd, staging.buffer, 0, im); });
  }
  gpu.destroyBuffer(staging);
  return ok;
}

bool Renderer::Impl::uploadModel(GpuModel& g) {
  ModelData& m = g.data;
  const VkDeviceSize vb = m.vertices.size() * sizeof(Vertex), sb = m.skinVertices.size() * sizeof(SkinVertex), ib = m.indices.size() * 4;
  const VkDeviceSize align = std::max<VkDeviceSize>(gpu.props.limits.minUniformBufferOffsetAlignment, 16), stride = (sizeof(GpuMaterial) + align - 1) / align * align;
  const VkDeviceSize mb = m.materials.size() * stride;
  Buffer geo;
  if (!gpu.createBuffer(vb + sb + ib + mb, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, geo)) return false;
  auto* at = static_cast<unsigned char*>(geo.mapped);
  std::memcpy(at, m.vertices.data(), vb);
  if (sb) std::memcpy(at + vb, m.skinVertices.data(), sb);
  std::memcpy(at + vb + sb, m.indices.data(), ib);
  for (size_t i = 0; i < m.materials.size(); ++i) {
    const MaterialData& s = m.materials[i];
    GpuMaterial o{};
    o.base = s.base; o.emissive = glm::vec4(s.emissive, s.normalScale); o.mr = {s.metallic, s.roughness, s.occlusion, s.cutoff};
    o.flags = {uint32_t(s.alpha), s.unlit, s.doubleSided, uint32_t(s.kind)};
    for (int t = 0; t < 5; ++t) { o.tex[t].m = s.tex[size_t(t)].m; o.tex[t].o = glm::vec4(s.tex[size_t(t)].offset, float(s.tex[size_t(t)].uvSet), s.tex[size_t(t)].image >= 0 ? 1.f : 0.f); }
    std::memcpy(at + vb + sb + ib + i * stride, &o, sizeof o);
  }
  constexpr auto dst = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
  bool ok = gpu.createBuffer(vb, dst | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, false, g.vertices) && (!sb || gpu.createBuffer(sb, dst | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, false, g.skin))
    && gpu.createBuffer(ib, dst | VK_BUFFER_USAGE_INDEX_BUFFER_BIT, false, g.indices) && gpu.createBuffer(mb, dst | VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, false, g.materials);
  ok = ok && gpu.once([&](VkCommandBuffer cmd) {
    const auto copy = [&](VkDeviceSize from, VkDeviceSize n, const Buffer& to) { if (!n) return; const VkBufferCopy c{from, 0, n}; vkCmdCopyBuffer(cmd, geo.buffer, to.buffer, 1, &c); };
    copy(0, vb, g.vertices); copy(vb, sb, g.skin); copy(vb + sb, ib, g.indices); copy(vb + sb + ib, mb, g.materials);
    VkMemoryBarrier2 b{VK_STRUCTURE_TYPE_MEMORY_BARRIER_2};
    b.srcStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT; b.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
    b.dstStageMask = VK_PIPELINE_STAGE_2_VERTEX_INPUT_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
    b.dstAccessMask = VK_ACCESS_2_VERTEX_ATTRIBUTE_READ_BIT | VK_ACCESS_2_INDEX_READ_BIT | VK_ACCESS_2_UNIFORM_READ_BIT;
    VkDependencyInfo d{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
    d.memoryBarrierCount = 1; d.pMemoryBarriers = &b;
    vkCmdPipelineBarrier2(cmd, &d);
  });
  gpu.destroyBuffer(geo);
  if (!ok) return false;

  g.images.resize(m.images.size());
  for (size_t i = 0; i < m.images.size(); ++i) {
    ImageData& own = m.images[i];
    if (!own.shared.empty() && shared.count(own.shared)) continue;
    const ImageData& s = own.from ? *own.from : own;
    if (s.rgba.empty()) return false;
    Image& to = own.shared.empty() ? g.images[i] : shared[own.shared];
    if (!uploadImage(s.rgba.data(), uint32_t(s.width), uint32_t(s.height), s.srgb ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM, 4, true, to)) { if (!own.shared.empty()) { gpu.destroyImage(to); shared.erase(own.shared); } return false; }
    if (!own.shared.empty()) sharedUploaded(own.shared);
    textureBytes += VkDeviceSize(s.width) * VkDeviceSize(s.height) * 16 / 3;
    own.rgba = {};
    own.from.reset();
  }
  // When textures take a large share of the card's memory, later models get smaller ones.
  if (textureBytes > gpu.localMemory / 5 * 2) maxTexture = 1024;
  if (textureBytes > gpu.localMemory / 5 * 3) maxTexture = 512;

  g.sets.resize(m.materials.size());
  for (size_t i = 0; i < m.materials.size(); ++i) {
    if (!gpu.allocateSet(materialLayout, g.sets[i])) return false;
    const VkDescriptorBufferInfo bi{g.materials.buffer, i * stride, sizeof(GpuMaterial)};
    VkDescriptorImageInfo ii[5];
    VkWriteDescriptorSet w[6];
    for (uint32_t t = 0; t < 5; ++t) {
      const TextureRef& r = m.materials[i].tex[t];
      ii[t] = {gpu.sampler(r.sampler), r.image >= 0 ? (m.images[size_t(r.image)].shared.empty() ? g.images[size_t(r.image)] : shared.at(m.images[size_t(r.image)].shared)).view : t == 2 ? flatNormal.view : white.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
      w[t + 1] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, g.sets[i], t + 1, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &ii[t], nullptr, nullptr};
    }
    w[0] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, g.sets[i], 0, 0, 1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, nullptr, &bi, nullptr};
    vkUpdateDescriptorSets(gpu.device, 6, w, 0, nullptr);
  }
  m.vertices = {}; m.skinVertices = {}; m.indices = {}; m.images = {};
  g.dynamic = !m.skins.empty();
  return true;
}

// The picture laid over the ground, together with what grows and ripples on it.
bool Renderer::Impl::loadCover(const std::string& rel, std::string& error) {
  const auto load = [&](const std::string& file, bool srgb, bool mips, Image& to) {
    ImageData im;
    if (!loadImageFile(assetPath(file), srgb, im)) { error = "The picture " + file + " could not be read."; return false; }
    Image fresh;
    if (!uploadImage(im.rgba.data(), uint32_t(im.width), uint32_t(im.height), srgb ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM, 4, mips, fresh)) { gpu.destroyImage(fresh); error = "The picture " + file + " doesn't fit in the graphics card's memory."; return false; }
    vkDeviceWaitIdle(gpu.device);
    gpu.destroyImage(to);
    to = fresh;
    return true;
  };
  return load(rel, false, true, cover) && load("models/tex/moss_base.jpg", true, true, moss) && load("models/tex/moss_normal.jpg", false, true, mossNormal) && load("models/tex/ripple.png", false, true, ripple);
}

void Renderer::Impl::destroyModel(GpuModel& g) {
  for (auto& im : g.images) gpu.destroyImage(im);
  for (Buffer* b : {&g.vertices, &g.skin, &g.indices, &g.materials}) gpu.destroyBuffer(*b);
  for (VkDescriptorSet s : g.sets) if (s) vkFreeDescriptorSets(gpu.device, gpu.descriptors, 1, &s);
}
}  // namespace vor
