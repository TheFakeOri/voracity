#include "impl.h"
#include "spv/air_blend_frag.h"
#include "spv/air_frag.h"
#include "spv/ao_blur_frag.h"
#include "spv/ao_frag.h"
#include "spv/bloom_down_frag.h"
#include "spv/bloom_up_frag.h"
#include "spv/composite_frag.h"
#include "spv/decal_frag.h"
#include "spv/decal_vert.h"
#include "spv/depth_frag.h"
#include "spv/depth_resolve_frag.h"
#include "spv/energy_frag.h"
#include "spv/energy_vert.h"
#include "spv/forward_frag.h"
#include "spv/fullscreen_vert.h"
#include "spv/glass_frag.h"
#include "spv/ibl_brdf_frag.h"
#include "spv/ibl_prefilter_frag.h"
#include "spv/mesh_skinned_vert.h"
#include "spv/mesh_vert.h"
#include "spv/particle_frag.h"
#include "spv/particle_vert.h"
#include "spv/present_frag.h"
#include "spv/probe_frag.h"
#include "spv/resolve_frag.h"
#include "spv/page_frag.h"
#include "spv/sky_frag.h"
#include "spv/trail_frag.h"
#include "spv/trail_vert.h"
#include "spv/ui_frag.h"
#include "spv/ui_vert.h"
#include "spv/veil_frag.h"

namespace vor {
namespace {
struct Code { const uint32_t* words = nullptr; size_t bytes = 0; };
template <size_t N> Code code(const uint32_t (&w)[N]) { return {w, N * 4}; }
enum class Blend { Off, Premultiplied, Add };
enum class Part : uint32_t { Any, Arena, Figures, Cut };      // what a version of forward.frag has to be able to draw; the less, the quicker it runs
struct Desc {
  Code vs, fs; VkPipelineLayout layout{}; VkFormat color = VK_FORMAT_UNDEFINED; bool depth = false, depthWrite = false; VkCompareOp compare = VK_COMPARE_OP_LESS_OR_EQUAL;
  VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT; int32_t specSamples = 1; uint32_t level = 2; Part part = Part::Any; Blend blend = Blend::Off; int mesh = 0;  // 1 static, 2 skinned
  bool strip = false, bias = false, clamp = false;
};
VkPipeline build(Gpu& gpu, const Desc& d) {
  VkShaderModule vs = gpu.module(d.vs.words, d.vs.bytes), fs = d.fs.words ? gpu.module(d.fs.words, d.fs.bytes) : VK_NULL_HANDLE;
  const uint32_t constants[] = {uint32_t(d.specSamples), d.level, uint32_t(d.part)};
  const VkSpecializationMapEntry entries[] = {{0, 0, 4}, {1, 4, 4}, {2, 8, 4}};
  const VkSpecializationInfo spec{3, entries, 12, constants};
  VkPipelineShaderStageCreateInfo stages[2]{};
  stages[0].sType = stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
  stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT; stages[0].module = vs; stages[0].pName = "main";
  stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; stages[1].module = fs; stages[1].pName = "main"; stages[1].pSpecializationInfo = &spec;
  const VkVertexInputBindingDescription binds[] = {{0, uint32_t(kPlace), VK_VERTEX_INPUT_RATE_VERTEX}, {1, uint32_t(kLooks), VK_VERTEX_INPUT_RATE_VERTEX}, {2, sizeof(SkinVertex), VK_VERTEX_INPUT_RATE_VERTEX}};
  constexpr auto looks = [](size_t at) { return uint32_t(at - kPlace); };
  const VkVertexInputAttributeDescription attrs[] = {
    {0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0}, {1, 1, VK_FORMAT_R16G16B16A16_SNORM, looks(offsetof(Vertex, normal))}, {2, 1, VK_FORMAT_R16G16B16A16_SNORM, looks(offsetof(Vertex, tangent))},
    {3, 1, VK_FORMAT_R32G32B32A32_SFLOAT, looks(offsetof(Vertex, uv0))}, {4, 1, VK_FORMAT_R8G8B8A8_UNORM, looks(offsetof(Vertex, color))},
    {5, 2, VK_FORMAT_R16G16B16A16_UINT, offsetof(SkinVertex, joints)}, {6, 2, VK_FORMAT_R16G16B16A16_UNORM, offsetof(SkinVertex, weights)}};
  VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
  if (d.mesh) {
    vi.pVertexBindingDescriptions = binds; vi.vertexBindingDescriptionCount = uint32_t(d.mesh) + 1;
    vi.pVertexAttributeDescriptions = attrs; vi.vertexAttributeDescriptionCount = d.mesh == 2 ? 7 : 5;
  }
  VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
  ia.topology = d.strip ? VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP : VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
  VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
  vp.viewportCount = vp.scissorCount = 1;
  VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
  rs.polygonMode = VK_POLYGON_MODE_FILL; rs.lineWidth = 1; rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
  rs.depthClampEnable = d.clamp && gpu.depthClamp;
  if (d.bias) { rs.depthBiasEnable = VK_TRUE; rs.depthBiasConstantFactor = 1.5f; rs.depthBiasSlopeFactor = 2.f; }
  VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
  ms.rasterizationSamples = d.samples;
  VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
  ds.depthTestEnable = d.depth; ds.depthWriteEnable = d.depthWrite; ds.depthCompareOp = d.compare;
  VkPipelineColorBlendAttachmentState ba{};
  ba.colorWriteMask = 0xF;
  if (d.blend != Blend::Off) {
    ba.blendEnable = VK_TRUE; ba.srcColorBlendFactor = ba.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE; ba.colorBlendOp = ba.alphaBlendOp = VK_BLEND_OP_ADD;
    ba.dstColorBlendFactor = ba.dstAlphaBlendFactor = d.blend == Blend::Add ? VK_BLEND_FACTOR_ONE : VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
  }
  VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
  cb.attachmentCount = d.color ? 1 : 0; cb.pAttachments = &ba;
  const VkDynamicState dyn[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_CULL_MODE, VK_DYNAMIC_STATE_FRONT_FACE};
  VkPipelineDynamicStateCreateInfo dy{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
  dy.dynamicStateCount = d.mesh ? 4 : 2; dy.pDynamicStates = dyn;
  VkPipelineRenderingCreateInfo ri{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
  ri.colorAttachmentCount = d.color ? 1 : 0; ri.pColorAttachmentFormats = &d.color;
  if (d.depth || d.depthWrite || d.samples != VK_SAMPLE_COUNT_1_BIT) ri.depthAttachmentFormat = kDepth;
  VkGraphicsPipelineCreateInfo ci{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, &ri};
  ci.stageCount = fs ? 2 : 1; ci.pStages = stages; ci.pVertexInputState = &vi; ci.pInputAssemblyState = &ia; ci.pViewportState = &vp; ci.pRasterizationState = &rs;
  ci.pMultisampleState = &ms; ci.pDepthStencilState = &ds; ci.pColorBlendState = &cb; ci.pDynamicState = &dy; ci.layout = d.layout;
  VkPipeline p = VK_NULL_HANDLE;
  if (!vs || (d.fs.words && !fs) || vkCreateGraphicsPipelines(gpu.device, gpu.pipelines, 1, &ci, nullptr, &p) != VK_SUCCESS) p = VK_NULL_HANDLE;
  if (vs) vkDestroyShaderModule(gpu.device, vs, nullptr);
  if (fs) vkDestroyShaderModule(gpu.device, fs, nullptr);
  return p;
}
}  // namespace

bool Renderer::Impl::createLayouts() {
  const auto layout = [&](const std::vector<VkDescriptorType>& types, VkDescriptorSetLayout& out) {
    std::vector<VkDescriptorSetLayoutBinding> b;
    for (uint32_t i = 0; i < types.size(); ++i) b.push_back({i, types[i], 1, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, nullptr});
    VkDescriptorSetLayoutCreateInfo ci{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    ci.bindingCount = uint32_t(b.size()); ci.pBindings = b.data();
    return vkCreateDescriptorSetLayout(gpu.device, &ci, nullptr, &out) == VK_SUCCESS;
  };
  constexpr auto U = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, S = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, T = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
  if (!layout({U, S, S, T, T, T, T, T, S, S, S, S, T, T, T, T, T, T, T, T, S, T, T, T, T, T, T}, frameLayout) || !layout({U, T, T, T, T, T}, materialLayout) || !layout({T, T}, postSetLayout)) return false;
  const VkPushConstantRange range{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(Push)};
  const auto pipeLayout = [&](VkDescriptorSetLayout second, VkPipelineLayout& out) {
    const VkDescriptorSetLayout sets[] = {frameLayout, second};
    VkPipelineLayoutCreateInfo ci{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    ci.setLayoutCount = 2; ci.pSetLayouts = sets; ci.pushConstantRangeCount = 1; ci.pPushConstantRanges = &range;
    return vkCreatePipelineLayout(gpu.device, &ci, nullptr, &out) == VK_SUCCESS;
  };
  return pipeLayout(materialLayout, meshLayout) && pipeLayout(postSetLayout, postLayout);
}

bool Renderer::Impl::createPipelines() {
  bool ok = true;
  const auto make = [&](VkPipeline& out, const Desc& d) { out = build(gpu, d); ok = ok && out; };
  for (int s = 0; s < 2; ++s) {
    Desc d;
    d.vs = s ? code(spv_mesh_skinned_vert) : code(spv_mesh_vert); d.layout = meshLayout; d.mesh = s + 1; d.depth = d.depthWrite = true;
    Desc sh = d; sh.bias = sh.clamp = true;
    make(pipes.shadow[s], sh);
    sh.fs = code(spv_depth_frag);
    make(pipes.shadowMasked[s], sh);
    { Desc g; g.vs = d.vs; g.fs = code(spv_glass_frag); g.layout = meshLayout; g.mesh = s + 1; g.color = kHdr; make(pipes.glass[s], g); }
    d.samples = samples; d.specSamples = int32_t(samples); d.level = uint32_t(quality);
    make(pipes.depth[s], d);
    d.fs = code(spv_depth_frag);
    make(pipes.depthMasked[s], d);
    d.fs = code(spv_forward_frag); d.color = sceneFormat(); d.depthWrite = false;
    d.part = Part::Arena; make(pipes.solid[s], d);
    d.part = Part::Figures; make(pipes.figure[s], d);
    d.compare = VK_COMPARE_OP_EQUAL;
    make(pipes.figureEqual[s], d);
    d.part = Part::Cut; make(pipes.equal[s], d);
    d.part = Part::Any; d.compare = VK_COMPARE_OP_LESS_OR_EQUAL; d.blend = Blend::Premultiplied;
    make(pipes.blend[s], d);
  }
  Desc full;
  full.vs = code(spv_fullscreen_vert); full.layout = postLayout;
  const auto post = [&](VkPipeline& out, Code fs, VkFormat format, Blend blend = Blend::Off, Part part = Part::Any) { Desc d = full; d.part = part; d.fs = fs; d.color = format; d.blend = blend; d.level = uint32_t(quality); make(out, d); };
  post(pipes.ao, code(spv_ao_frag), kAoFar);
  post(pipes.veil, code(spv_veil_frag), kAo);
  post(pipes.aoBlur, code(spv_ao_blur_frag), kAo);
  post(pipes.air, code(spv_air_frag), kHdr);
  post(pipes.airBlend, code(spv_air_blend_frag), sceneFormat(), Blend::Premultiplied);
  post(pipes.bloomDown, code(spv_bloom_down_frag), glowFormat());
  post(pipes.bloomUp, code(spv_bloom_up_frag), glowFormat(), Blend::Add);
  post(pipes.composite, code(spv_composite_frag), kLdr, Blend::Off, Part::Arena);
  post(pipes.compositePlain, code(spv_composite_frag), kLdr);
  post(pipes.probe, code(spv_probe_frag), kLdr);
  post(pipes.prefilter, code(spv_ibl_prefilter_frag), kHdr);
  post(pipes.brdf, code(spv_ibl_brdf_frag), VK_FORMAT_R16G16_SFLOAT);
  if (samples != VK_SAMPLE_COUNT_1_BIT) { Desc d = full; d.fs = code(spv_resolve_frag); d.color = sceneFormat(); d.specSamples = int32_t(samples); make(pipes.resolve, d);
    d = full; d.fs = code(spv_depth_resolve_frag); d.depth = d.depthWrite = true; d.compare = VK_COMPARE_OP_ALWAYS; make(pipes.depthResolve, d); }
  { Desc d = full; d.fs = code(spv_sky_frag); d.color = sceneFormat(); d.level = uint32_t(quality); d.samples = samples; d.depth = true; make(pipes.sky, d); d.fs = code(spv_page_frag); make(pipes.page, d); }
  Desc fx;
  fx.layout = postLayout; fx.strip = true; fx.color = sceneFormat();
  { Desc d = fx; d.vs = code(spv_decal_vert); d.fs = code(spv_decal_frag); d.samples = samples; d.blend = Blend::Premultiplied; d.depth = true; d.compare = VK_COMPARE_OP_ALWAYS; make(pipes.decal, d); }
  { Desc d = fx; d.vs = code(spv_particle_vert); d.fs = code(spv_particle_frag); d.blend = Blend::Premultiplied; make(pipes.particle, d); }
  { Desc d = fx; d.vs = code(spv_trail_vert); d.fs = code(spv_trail_frag); d.blend = Blend::Premultiplied; d.strip = false; make(pipes.trail, d); }
  { Desc d = fx; d.vs = code(spv_energy_vert); d.fs = code(spv_energy_frag); d.blend = Blend::Premultiplied; d.level = uint32_t(quality); make(pipes.energy, d); }
  { Desc d = fx; d.vs = code(spv_ui_vert); d.fs = code(spv_ui_frag); d.color = kLdr; d.blend = Blend::Premultiplied; make(pipes.ui, d); }
  return ok;
}

bool Renderer::Impl::createPresentPipeline() {  // depends on the window's format, which can change with the monitor
  if (pipes.present && presentFormat == gpu.swapFormat.format) return true;
  if (pipes.present) {
    vkDeviceWaitIdle(gpu.device);
    for (VkPipeline* p : {&pipes.present, &pipes.composites[0], &pipes.composites[1], &pipes.uiThere}) vkDestroyPipeline(gpu.device, *p, nullptr), *p = VK_NULL_HANDLE;
  }
  Desc d;
  d.vs = code(spv_fullscreen_vert); d.fs = code(spv_present_frag); d.layout = postLayout; d.color = presentFormat = gpu.swapFormat.format;
  if (!(pipes.present = build(gpu, d))) return false;
  if (cfg.pictures || (presentFormat != VK_FORMAT_B8G8R8A8_UNORM && presentFormat != VK_FORMAT_R8G8B8A8_UNORM && presentFormat != VK_FORMAT_A8B8G8R8_UNORM_PACK32)) return true;     // see `direct` in record
  d.fs = code(spv_composite_frag); d.level = uint32_t(quality);
  for (const Part part : {Part::Arena, Part::Any}) d.part = part, pipes.composites[part == Part::Any] = build(gpu, d);
  d.vs = code(spv_ui_vert); d.fs = code(spv_ui_frag); d.blend = Blend::Premultiplied; d.strip = true;
  pipes.uiThere = build(gpu, d);
  return pipes.composites[0] && pipes.composites[1] && pipes.uiThere;
}

void Renderer::Impl::destroyPipelinesOnly() {
  for (auto* a : {pipes.shadow, pipes.shadowMasked, pipes.depth, pipes.depthMasked, pipes.solid, pipes.equal, pipes.figure, pipes.figureEqual, pipes.blend, pipes.glass}) for (int i = 0; i < 2; ++i) vkDestroyPipeline(gpu.device, a[i], nullptr);
  for (VkPipeline p : {pipes.sky, pipes.page, pipes.decal, pipes.ao, pipes.aoBlur, pipes.air, pipes.airBlend, pipes.resolve, pipes.depthResolve, pipes.bloomDown, pipes.bloomUp, pipes.composite, pipes.compositePlain, pipes.composites[0], pipes.composites[1], pipes.uiThere, pipes.present, pipes.particle, pipes.trail, pipes.energy, pipes.ui, pipes.prefilter, pipes.probe, pipes.brdf, pipes.veil}) vkDestroyPipeline(gpu.device, p, nullptr);
  pipes = {};
}
void Renderer::Impl::destroyPipelines() {
  destroyPipelinesOnly();
  for (VkPipelineLayout l : {meshLayout, postLayout}) vkDestroyPipelineLayout(gpu.device, l, nullptr);
  for (VkDescriptorSetLayout l : {frameLayout, materialLayout, postSetLayout}) vkDestroyDescriptorSetLayout(gpu.device, l, nullptr);
}
}  // namespace vor
