#include "impl.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/packing.hpp>

namespace vor {
namespace {
void begin(VkCommandBuffer cmd, VkImageView view, uint32_t size) {
  VkRenderingAttachmentInfo a{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
  a.imageView = view; a.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL; a.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE; a.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
  VkRenderingInfo ri{VK_STRUCTURE_TYPE_RENDERING_INFO};
  ri.renderArea.extent = {size, size}; ri.layerCount = 1; ri.colorAttachmentCount = 1; ri.pColorAttachments = &a;
  vkCmdBeginRendering(cmd, &ri);
  const VkViewport vp{0, 0, float(size), float(size), 0, 1};
  vkCmdSetViewport(cmd, 0, 1, &vp);
  vkCmdSetScissor(cmd, 0, 1, &ri.renderArea);
}
}  // namespace

bool Renderer::Impl::createBrdf() {
  constexpr uint32_t n = 128;
  if (!gpu.createImage({VK_FORMAT_R16G16_SFLOAT, n, n, 1, 1, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT}, brdfLut)) return false;
  return gpu.once([&](VkCommandBuffer cmd) {
    barrier(cmd, brdfLut.image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, sync::none, sync::color);
    begin(cmd, brdfLut.view, n);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipes.brdf);
    vkCmdDraw(cmd, 3, 1, 0, 0);
    vkCmdEndRendering(cmd);
    barrier(cmd, brdfLut.image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, sync::color, sync::sampled);
  });
}

bool Renderer::Impl::buildEnvironment(std::vector<glm::vec4> px, int w, int h) {
  while (w > 2048 && !(w & 1) && !(h & 1)) {
    std::vector<glm::vec4> half(size_t(w / 2) * size_t(h / 2));
    for (int y = 0; y < h / 2; ++y) for (int x = 0; x < w / 2; ++x) {
      const size_t a = (size_t(y) * 2 * size_t(w)) + size_t(x) * 2;
      half[size_t(y) * size_t(w / 2) + size_t(x)] = (px[a] + px[a + 1] + px[a + size_t(w)] + px[a + size_t(w) + 1]) * .25f;
    }
    px.swap(half); w /= 2; h /= 2;
  }
  // Diffuse light: nine spherical-harmonic coefficients. The sun is lit separately, so extreme values are capped.
  Environment3d fresh;
  glm::dvec3 c[9]{};
  double total = 0;
  for (int y = 0; y < h; ++y) {
    const double th = glm::pi<double>() * (y + .5) / h, st = std::sin(th), dy = std::cos(th);
    for (int x = 0; x < w; ++x) {
      const double ph = glm::two_pi<double>() * ((x + .5) / w - .5), dx = st * std::cos(ph), dz = st * std::sin(ph);
      const glm::dvec3 v = glm::dvec3(glm::clamp(glm::vec3(px[size_t(y) * size_t(w) + size_t(x)]), 0.f, 40.f)) * st;
      total += st;
      const double b[9] = {.282095, .488603 * dy, .488603 * dz, .488603 * dx, 1.092548 * dx * dy, 1.092548 * dy * dz, .315392 * (3 * dz * dz - 1), 1.092548 * dx * dz, .546274 * (dx * dx - dy * dy)};
      for (int i = 0; i < 9; ++i) c[i] += v * b[i];
    }
  }
  for (int i = 0; i < 9; ++i) {
    // Solid-angle normalisation, cosine lobe over pi, and the basis constant so the shader only multiplies by the polynomial. Band 2 is eased to avoid ringing.
    const double band = i == 0 ? 1. : i < 4 ? 2. / 3 : .25 * .85;
    const double k[9] = {.282095, .488603, .488603, .488603, 1.092548, 1.092548, .315392, 1.092548, .546274};
    fresh.sh[i] = glm::vec4(glm::vec3(c[i] * (4 * glm::pi<double>() / total * band * k[i])), 0);
  }

  std::vector<uint64_t> half(px.size());
  for (size_t i = 0; i < px.size(); ++i) half[i] = glm::packHalf4x16(glm::vec4(glm::clamp(glm::vec3(px[i]), 0.f, 60000.f), 1));
  Image equirect;
  constexpr uint32_t size = 256, mips = 7;
  bool ok = uploadImage(half.data(), uint32_t(w), uint32_t(h), kHdr, 8, true, equirect)
    && gpu.createImage({kHdr, size, size, mips, 6, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, true}, fresh.cube);
  VkDescriptorSet set = VK_NULL_HANDLE;
  std::vector<VkImageView> views;
  ok = ok && gpu.allocateSet(postSetLayout, set);
  if (ok) {
    const VkDescriptorImageInfo ii{linearRepeat, equirect.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    const VkWriteDescriptorSet wr{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set, 0, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &ii, nullptr, nullptr};
    vkUpdateDescriptorSets(gpu.device, 1, &wr, 0, nullptr);
    for (uint32_t m = 0; m < mips && ok; ++m) for (uint32_t f = 0; f < 6 && ok; ++f) {
      const VkImageView v = gpu.createView(fresh.cube, VK_IMAGE_VIEW_TYPE_2D, m, 1, f, 1);
      if (v) views.push_back(v); else ok = false;
    }
  }
  ok = ok && gpu.once([&](VkCommandBuffer cmd) {
    barrier(cmd, fresh.cube.image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, sync::none, sync::color);
    for (uint32_t m = 0; m < mips; ++m) for (uint32_t f = 0; f < 6; ++f) {
      begin(cmd, views[m * 6 + f], size >> m);
      vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipes.prefilter);
      vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, postLayout, 1, 1, &set, 0, nullptr);
      Push p;
      p.a = {float(m) / float(mips - 1), float(size >> m), 0, 0};
      p.u.x = f;
      vkCmdPushConstants(cmd, postLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof p, &p);
      vkCmdDraw(cmd, 3, 1, 0, 0);
      vkCmdEndRendering(cmd);
    }
    barrier(cmd, fresh.cube.image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, sync::color, sync::sampled);
  });
  for (VkImageView v : views) vkDestroyImageView(gpu.device, v, nullptr);
  if (set) vkFreeDescriptorSets(gpu.device, gpu.descriptors, 1, &set);
  gpu.destroyImage(equirect);
  if (!ok) { gpu.destroyImage(fresh.cube); return false; }
  vkDeviceWaitIdle(gpu.device);
  gpu.destroyImage(env.cube);
  env = fresh;
  return true;
}

// A dusk sky with a few soft panels, so that metal has something to reflect even without an .hdr file.
bool Renderer::Impl::defaultEnvironment() {
  constexpr int w = 512, h = 256;
  std::vector<glm::vec4> px(size_t(w) * h);
  const glm::vec3 sun = glm::normalize(glm::vec3(.45f, .75f, .35f)), cool = glm::normalize(glm::vec3(-.8f, .45f, -.3f)), back = glm::normalize(glm::vec3(.2f, .35f, -.9f));
  for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
    const float th = glm::pi<float>() * (float(y) + .5f) / h, ph = glm::two_pi<float>() * ((float(x) + .5f) / w - .5f);
    const glm::vec3 d(std::sin(th) * std::cos(ph), std::cos(th), std::sin(th) * std::sin(ph));
    glm::vec3 c = d.y > 0 ? glm::mix(glm::vec3(.62f, .52f, .50f), glm::vec3(.20f, .27f, .42f), std::pow(d.y, .55f)) : glm::mix(glm::vec3(.30f, .26f, .24f), glm::vec3(.09f, .08f, .08f), std::pow(-d.y, .4f));
    const auto lobe = [&](glm::vec3 dir, float inner, float outer) { return glm::smoothstep(outer, inner, glm::dot(d, dir)); };
    c += glm::vec3(5.0f, 4.1f, 3.1f) * lobe(sun, .985f, .93f) + glm::vec3(.9f, 1.4f, 2.4f) * lobe(cool, .96f, .86f) + glm::vec3(1.6f, 1.2f, 1.0f) * lobe(back, .97f, .9f);
    px[size_t(y) * w + size_t(x)] = glm::vec4(c * .7f, 1);
  }
  return buildEnvironment(std::move(px), w, h);
}
}  // namespace vor
