#include "impl.h"
#include "shatter.h"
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

namespace {
constexpr VkDeviceSize kStep = 16;             // a block of compressed pixels, and any vertex
VkDeviceSize stepped(VkDeviceSize n) { return (n + kStep - 1) / kStep * kStep; }
ImageDesc textureDesc(const ImageData& s) {
  ImageDesc d{s.format == Pixels::Bc7 ? (s.srgb ? VK_FORMAT_BC7_SRGB_BLOCK : VK_FORMAT_BC7_UNORM_BLOCK) : s.format == Pixels::Bc5 ? VK_FORMAT_BC5_UNORM_BLOCK : s.srgb ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM,
    uint32_t(s.width), uint32_t(s.height), uint32_t(s.levels), 1, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT};
  if (s.format == Pixels::Bc5 && s.use == ImageData::Use::Surface) d.swizzle = {VK_COMPONENT_SWIZZLE_ONE, VK_COMPONENT_SWIZZLE_R, VK_COMPONENT_SWIZZLE_G, VK_COMPONENT_SWIZZLE_ONE};
  return d;
}
// Copies every level from the buffer; ends ready for sampling.
void recordLevels(VkCommandBuffer cmd, VkBuffer src, VkDeviceSize offset, Pixels format, const Image& im) {
  constexpr auto color = VK_IMAGE_ASPECT_COLOR_BIT;
  std::vector<VkBufferImageCopy> copies(im.mips);
  for (uint32_t m = 0; m < im.mips; ++m) {
    const uint32_t w = std::max(1u, im.extent.width >> m), h = std::max(1u, im.extent.height >> m);
    copies[m].bufferOffset = offset; copies[m].imageSubresource = {color, m, 0, 1}; copies[m].imageExtent = {w, h, 1};
    offset += levelBytes(format, int(w), int(h));
  }
  barrier(cmd, im.image, color, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, sync::none, sync::copyWrite);
  vkCmdCopyBufferToImage(cmd, src, im.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, uint32_t(copies.size()), copies.data());
  barrier(cmd, im.image, color, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, sync::copyWrite, sync::sampled);
}
}  // namespace

bool Renderer::Impl::uploadTexture(const ImageData& s, Image& to) {
  Buffer staging;
  bool ok = gpu.createBuffer(s.bytes.size(), VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, staging) && gpu.createImage(textureDesc(s), to);
  if (ok) std::memcpy(staging.mapped, s.bytes.data(), s.bytes.size());
  ok = ok && gpu.later([&](VkCommandBuffer cmd) { recordLevels(cmd, staging.buffer, 0, s.format, to); }, staging);
  gpu.destroyBuffer(staging);
  if (!ok) gpu.destroyImage(to);
  else textureBytes += s.bytes.size();
  return ok;
}

// The part of an upload that any thread can do: makes the buffers and textures and fills the memory they will be copied from.
bool Renderer::Impl::stageModel(GpuModel& g) {
  ModelData& m = g.data;
  const VkDeviceSize vb = m.vertices.size() * sizeof(Vertex), sb = m.skinVertices.size() * sizeof(SkinVertex), ib = m.indices.size() * 4;
  const VkDeviceSize align = std::max<VkDeviceSize>(gpu.props.limits.minUniformBufferOffsetAlignment, 16);
  g.materialStride = (sizeof(GpuMaterial) + align - 1) / align * align;
  const VkDeviceSize mb = m.materials.size() * g.materialStride;
  VkDeviceSize total = stepped(vb) + stepped(sb) + stepped(ib) + stepped(mb);
  g.imageAt.assign(m.images.size(), 0);
  for (size_t i = 0; i < m.images.size(); ++i) if (m.images[i].shared.empty()) { if (m.images[i].bytes.empty()) return false; g.imageAt[i] = total; total += stepped(m.images[i].bytes.size()); }
  if (!gpu.createBuffer(total, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, g.staging)) return false;
  auto* at = static_cast<unsigned char*>(g.staging.mapped);
  g.looksAt = m.vertices.size() * kPlace;
  for (size_t i = 0; i < m.vertices.size(); ++i) {
    std::memcpy(at + i * kPlace, &m.vertices[i].pos, kPlace);
    std::memcpy(at + g.looksAt + i * kLooks, m.vertices[i].normal, kLooks);
  }
  at += stepped(vb);
  if (sb) std::memcpy(at, m.skinVertices.data(), sb);
  at += stepped(sb);
  std::memcpy(at, m.indices.data(), ib); at += stepped(ib);
  for (size_t i = 0; i < m.materials.size(); ++i) {
    const MaterialData& s = m.materials[i];
    GpuMaterial o{};
    o.base = s.base; o.emissive = glm::vec4(s.emissive, s.normalScale); o.mr = {s.metallic, s.roughness, s.occlusion, s.cutoff};
    o.flags = {uint32_t(s.alpha), s.unlit, s.doubleSided, uint32_t(s.kind)};
    for (int t = 0; t < 5; ++t) { o.tex[t].m = s.tex[size_t(t)].m; o.tex[t].o = glm::vec4(s.tex[size_t(t)].offset, float(s.tex[size_t(t)].uvSet), s.tex[size_t(t)].image >= 0 ? 1.f : 0.f); }
    const TextureRef &metal = s.tex[1], &occlusion = s.tex[3];
    if (occlusion.image >= 0 && occlusion.image == metal.image && occlusion.m == metal.m && occlusion.offset == metal.offset && occlusion.uvSet == metal.uvSet) o.tex[3].o.w = 2;      // one look at the picture is enough for both
    std::memcpy(at + i * g.materialStride, &o, sizeof o);
  }
  constexpr auto dst = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
  if (!gpu.createBuffer(vb, dst | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, false, g.vertices) || (sb && !gpu.createBuffer(sb, dst | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, false, g.skin))
    || !gpu.createBuffer(ib, dst | VK_BUFFER_USAGE_INDEX_BUFFER_BIT, false, g.indices) || !gpu.createBuffer(mb, dst | VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, false, g.materials)) return false;
  g.images.resize(m.images.size());
  for (size_t i = 0; i < m.images.size(); ++i) {
    ImageData& s = m.images[i];
    if (!s.shared.empty()) continue;
    if (!gpu.createImage(textureDesc(s), g.images[i])) return false;
    std::memcpy(static_cast<unsigned char*>(g.staging.mapped) + g.imageAt[i], s.bytes.data(), s.bytes.size());
    textureBytes += s.bytes.size();
    s.bytes = {};
  }
  geometryBytes += vb + sb + ib;
  return true;
}

// The rest, on the thread that draws. Doesn't wait for the graphics card.
bool Renderer::Impl::finishModel(GpuModel& g) {
  ModelData& m = g.data;
  for (ImageData& own : m.images) {
    if (own.shared.empty()) continue;
    if (!shared.count(own.shared)) {
      if (!own.from || own.from->bytes.empty() || !uploadTexture(*own.from, shared[own.shared])) { shared.erase(own.shared); return false; }
      sharedUploaded(own.shared);
    }
    own.from.reset();
  }
  const VkDeviceSize vb = m.vertices.size() * sizeof(Vertex), sb = m.skinVertices.size() * sizeof(SkinVertex), ib = m.indices.size() * 4, mb = m.materials.size() * g.materialStride;
  const bool ok = gpu.later([&](VkCommandBuffer cmd) {
    VkDeviceSize at = 0;
    const auto copy = [&](VkDeviceSize n, const Buffer& to) { if (n) { const VkBufferCopy c{at, 0, n}; vkCmdCopyBuffer(cmd, g.staging.buffer, to.buffer, 1, &c); } at += stepped(n); };
    copy(vb, g.vertices); copy(sb, g.skin); copy(ib, g.indices); copy(mb, g.materials);
    VkMemoryBarrier2 b{VK_STRUCTURE_TYPE_MEMORY_BARRIER_2};
    b.srcStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT; b.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
    b.dstStageMask = VK_PIPELINE_STAGE_2_VERTEX_INPUT_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
    b.dstAccessMask = VK_ACCESS_2_VERTEX_ATTRIBUTE_READ_BIT | VK_ACCESS_2_INDEX_READ_BIT | VK_ACCESS_2_UNIFORM_READ_BIT;
    VkDependencyInfo d{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
    d.memoryBarrierCount = 1; d.pMemoryBarriers = &b;
    vkCmdPipelineBarrier2(cmd, &d);
    for (size_t i = 0; i < g.images.size(); ++i) if (g.images[i].image) recordLevels(cmd, g.staging.buffer, g.imageAt[i], m.images[i].format, g.images[i]);
  }, g.staging);
  if (!ok) return false;

  g.sets.resize(m.materials.size());
  for (size_t i = 0; i < m.materials.size(); ++i) {
    if (!gpu.allocateSet(materialLayout, g.sets[i])) return false;
    const VkDescriptorBufferInfo bi{g.materials.buffer, i * g.materialStride, sizeof(GpuMaterial)};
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

// Reads a model on whatever thread this is. Leaves `model` empty if it can't be used.
void Renderer::Impl::readModel(const std::string& rel, Loading& to) {
  try {
    TextureRules rules;
    int breaks = 0;                              // 2 = into small pieces
    { const std::lock_guard hold(loadLock); rules = textureRules; if (const auto it = breakable.find(rel); it != breakable.end()) breaks = it->second ? 2 : 1; }
    // When textures take a large share of the card's memory, later models get smaller ones.
    const VkDeviceSize used = textureBytes;
    if (used > gpu.localMemory / 10 * 4) rules.figures = std::min(rules.figures, 1024), rules.things = std::min(rules.things, 512);
    if (used > gpu.localMemory / 10 * 6) rules.figures = std::min(rules.figures, 512), rules.things = std::min(rules.things, 256);
    auto m = std::make_unique<GpuModel>();
    if (!loadGltf(assetPath(rel), rules, [this](size_t n, const std::function<void(size_t)>& fn) { workers.each(n, fn); }, m->data, to.error)) return;
    m->solids = solidsOf(m->data);
    if (breaks) shatter(m->data, breaks == 2);
    if (!stageModel(*m)) { destroyModel(*m); to.error = "The model " + rel + " doesn't fit in the graphics card's memory. Close other programs and try again."; return; }
    to.model = std::move(m);
  } catch (const std::exception&) { to.error = "The model " + rel + " could not be loaded because memory ran out."; }
}
// Takes the most wanted file that nobody works on yet.
void Renderer::Impl::readNext() {
  std::unique_lock hold(loadLock);
  std::shared_ptr<Loading> best;
  std::string rel;
  for (auto& [name, l] : loading) if (l->state == Loading::Waiting && (!best || l->order < best->order)) best = l, rel = name;
  if (!best) return;
  best->state = Loading::Running;
  hold.unlock();
  readModel(rel, *best);
  hold.lock();
  best->state = Loading::Done;
  hold.unlock();
  loaded.notify_all();
}

// The picture laid over the ground, together with what grows and ripples on it.
bool Renderer::Impl::loadCover(const std::string& rel, std::string& error) {
  const auto load = [&](const std::string& file, bool srgb, Image& to) {
    ImageData im;
    if (!loadImageFile(assetPath(file), srgb, im)) { error = "The picture " + file + " could not be read."; return false; }
    if (&to == &mossNormal) im.use = ImageData::Use::Normal;
    if (&to == &cover) {
      constexpr int kShare = 8;
      coarseSize = {im.width / kShare, im.height / kShare};
      coarse.assign(size_t(coarseSize.x) * size_t(coarseSize.y), {});
      for (int y = 0; y < coarseSize.y; ++y) for (int x = 0; x < coarseSize.x; ++x) {
        glm::uvec4 sum(0);
        for (int v = 1; v < kShare; v += 2) for (int u = 1; u < kShare; u += 2) {
          const unsigned char* px = im.bytes.data() + (size_t(y * kShare + v) * size_t(im.width) + size_t(x * kShare + u)) * 4;
          sum += glm::uvec4(px[0], px[1], px[2], px[3]);
        }
        coarse[size_t(y) * size_t(coarseSize.x) + size_t(x)] = glm::u8vec4(sum / 16u);
      }
    }
    pack(im, gpu.compressed && (&to == &moss || &to == &mossNormal));   // the other two hold numbers, which compressing would blur
    Image fresh;
    if (!uploadTexture(im, fresh)) { error = "The picture " + file + " doesn't fit in the graphics card's memory."; return false; }
    vkDeviceWaitIdle(gpu.device);
    gpu.destroyImage(to);
    to = fresh;
    return true;
  };
  return load(rel, false, cover) && load("models/tex/moss_base.jpg", true, moss) && load("models/tex/moss_normal.jpg", false, mossNormal) && load("models/tex/ripple.png", false, ripple);
}

void Renderer::Impl::patchPage(glm::ivec2 at, glm::ivec2 size, const std::vector<uint8_t>& bytes) {
  if (!walls.image || at.x < 0 || at.y < 0 || size.x <= 0 || size.y <= 0 || at.x + size.x > int(walls.extent.width) || at.y + size.y > int(walls.extent.height) || bytes.size() != size_t(size.x) * size_t(size.y) * 4) return;
  Buffer staging;
  if (gpu.createBuffer(bytes.size(), VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, staging)) {
    std::memcpy(staging.mapped, bytes.data(), bytes.size());
    gpu.later([&](VkCommandBuffer cmd) {
      constexpr auto color = VK_IMAGE_ASPECT_COLOR_BIT;
      barrier(cmd, walls.image, color, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, sync::sampled, sync::copyWrite);
      VkBufferImageCopy copy{};
      copy.imageSubresource = {color, 0, 0, 1}, copy.imageOffset = {at.x, at.y, 0}, copy.imageExtent = {uint32_t(size.x), uint32_t(size.y), 1};
      vkCmdCopyBufferToImage(cmd, staging.buffer, walls.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
      barrier(cmd, walls.image, color, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, sync::copyWrite, sync::sampled);
    }, staging);
  }
  gpu.destroyBuffer(staging);
}

bool Renderer::Impl::loadPage(const Page& p, std::string& error) {
  if (p.width <= 0 || p.height <= 0 || p.walls.size() != size_t(p.width) * size_t(p.height) * 4) { error = "The plan of the walls is incomplete."; return false; }
  Image plan, back, stone;
  const auto load = [&](const std::string& file, Image& to) {
    ImageData im;
    if (!loadImageFile(assetPath(file), true, im)) { error = "The picture " + file + " could not be read."; return false; }
    pack(im, gpu.compressed);
    if (!uploadTexture(im, to)) { error = "The picture " + file + " doesn't fit in the graphics card's memory."; return false; }
    return true;
  };
  if (!load(p.bays, back) || !load(p.rubble, stone) || !uploadImage(p.walls.data(), uint32_t(p.width), uint32_t(p.height), VK_FORMAT_R8G8B8A8_UNORM, 4, false, plan)) {
    if (error.empty()) error = "The plan of the walls doesn't fit in the graphics card's memory.";
    for (Image* im : {&plan, &back, &stone}) gpu.destroyImage(*im);
    return false;
  }
  vkDeviceWaitIdle(gpu.device);
  for (Image* im : {&walls, &bays, &rubble}) gpu.destroyImage(*im);
  walls = plan, bays = back, rubble = stone;
  page = {1, .5f / p.half.x, .5f / p.half.y, p.reach};
  return true;
}

void Renderer::Impl::destroyModel(GpuModel& g) {
  for (auto& im : g.images) gpu.destroyImage(im);
  for (Buffer* b : {&g.vertices, &g.skin, &g.indices, &g.materials, &g.staging}) gpu.destroyBuffer(*b);
  for (VkDescriptorSet s : g.sets) if (s) vkFreeDescriptorSets(gpu.device, gpu.descriptors, 1, &s);
}
}  // namespace vor
