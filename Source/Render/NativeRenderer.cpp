#include "Render/NativeRenderer.hpp"

#include <stb_image.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <string>

namespace render {

namespace {

constexpr VkFormat kColourFormat = VK_FORMAT_R8G8B8A8_UNORM;
constexpr VkFormat kDeepFormat = VK_FORMAT_R16G16B16A16_UNORM;
constexpr VkFormat kDepthFormat = VK_FORMAT_D32_SFLOAT;

struct PushState {
    float scene[4];
    float source[4];
    float region[4];
    int32_t mode[4];
    int32_t shade[4];
    float extent[4];
    float glyph[2];
};

void check(VkResult result, const char* what) {
    if (result != VK_SUCCESS) throw std::runtime_error(std::string(what) + ": " + std::to_string(result));
}

std::vector<char> readFile(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("cannot read " + path.string());
    return std::vector<char>(std::istreambuf_iterator<char>(in), {});
}

void barrier(VkCommandBuffer cmd, VkImage image, VkImageAspectFlags aspect, VkImageLayout from, VkImageLayout to, VkPipelineStageFlags2 srcStage, VkAccessFlags2 srcAccess,
             VkPipelineStageFlags2 dstStage, VkAccessFlags2 dstAccess) {
    VkImageMemoryBarrier2 b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
    b.srcStageMask = srcStage;
    b.srcAccessMask = srcAccess;
    b.dstStageMask = dstStage;
    b.dstAccessMask = dstAccess;
    b.oldLayout = from;
    b.newLayout = to;
    b.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b.image = image;
    b.subresourceRange = {aspect, 0, VK_REMAINING_MIP_LEVELS, 0, 1};
    VkDependencyInfo dependency{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
    dependency.imageMemoryBarrierCount = 1;
    dependency.pImageMemoryBarriers = &b;
    vkCmdPipelineBarrier2(cmd, &dependency);
}

VkPipelineColorBlendAttachmentState blendState(scene::BlendOp op) {
    VkPipelineColorBlendAttachmentState s{};
    s.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    if (op == scene::BlendOp::Opaque) return s;
    // The destination's alpha becomes the source's, as on the GS (blending touches the colour only).
    s.blendEnable = VK_TRUE;
    s.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    s.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
    s.alphaBlendOp = VK_BLEND_OP_ADD;
    s.colorBlendOp = VK_BLEND_OP_ADD;
    switch (op) {
    case scene::BlendOp::Add:
        s.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
        s.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
        break;
    case scene::BlendOp::Subtract:
        s.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
        s.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
        s.colorBlendOp = VK_BLEND_OP_REVERSE_SUBTRACT;
        break;
    case scene::BlendOp::AlphaOver:
        s.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
        s.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        break;
    case scene::BlendOp::FixedOver:
        s.srcColorBlendFactor = VK_BLEND_FACTOR_CONSTANT_ALPHA;
        s.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_ALPHA;
        break;
    case scene::BlendOp::FixedAdd:
        s.srcColorBlendFactor = VK_BLEND_FACTOR_CONSTANT_ALPHA;
        s.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
        break;
    case scene::BlendOp::AddDestinationAlpha:
        s.srcColorBlendFactor = VK_BLEND_FACTOR_DST_ALPHA;
        s.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
        break;
    case scene::BlendOp::SubtractFixed:
        s.srcColorBlendFactor = VK_BLEND_FACTOR_CONSTANT_ALPHA;
        s.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
        s.colorBlendOp = VK_BLEND_OP_REVERSE_SUBTRACT;
        break;
    case scene::BlendOp::Opaque: break;
    }
    return s;
}

// Add and Subtract leave the shader as Cs * As: the attachment clamps a factor to 1, the shader does not,
// and the sum or difference then clamps as the GS's does (both terms are non-negative).
bool premultiplied(scene::BlendOp op) { return op == scene::BlendOp::Add || op == scene::BlendOp::Subtract; }

VkCompareOp compareOf(scene::DepthTest test) {
    switch (test) {
    case scene::DepthTest::Always: return VK_COMPARE_OP_ALWAYS;
    case scene::DepthTest::GreaterEqual: return VK_COMPARE_OP_GREATER_OR_EQUAL;
    case scene::DepthTest::Greater: return VK_COMPARE_OP_GREATER;
    }
    return VK_COMPARE_OP_ALWAYS;
}

// Scene vertices as the GPU draws them, all as triangles; z / 2^24 the depth. A sprite's two corners become two
// triangles. A line becomes the band the GS covers: one pixel across its minor axis (a row for an x-major line,
// a column for a y-major one), so consecutive segments of a strip meet edge to edge. Wide lines (square across
// the line) overlapped at the joints and covered two GS pixels across steep segments at the window's scale, and
// the trail's additive blend showed both as bright patches.
void appendVertices(std::vector<GpuVertex>& out, const scene::Pass& pass, int32_t depthBits) {
    const uint32_t depthMask = depthBits == 24 ? 0xffffffu : 0xffffffffu;
    const auto put = [&](const scene::Vertex& v, float x, float y, float u, float t, uint32_t z, float q) {
        out.push_back({x, y, static_cast<float>(z & depthMask) / 16777216.0f, u, t, q, v.r, v.g, v.b, v.a});
    };
    if (pass.topology == scene::PassTopology::Lines) {
        for (size_t i = 0; i + 1 < pass.vertices.size(); i += 2) {
            const scene::Vertex& a = pass.vertices[i];
            const scene::Vertex& b = pass.vertices[i + 1];
            const bool xMajor = std::fabs(b.x - a.x) >= std::fabs(b.y - a.y);
            const float ox = xMajor ? 0.0f : 0.5f, oy = xMajor ? 0.5f : 0.0f;
            put(a, a.x - ox, a.y - oy, a.u, a.v, a.z, a.q);
            put(a, a.x + ox, a.y + oy, a.u, a.v, a.z, a.q);
            put(b, b.x - ox, b.y - oy, b.u, b.v, b.z, b.q);
            put(a, a.x + ox, a.y + oy, a.u, a.v, a.z, a.q);
            put(b, b.x + ox, b.y + oy, b.u, b.v, b.z, b.q);
            put(b, b.x - ox, b.y - oy, b.u, b.v, b.z, b.q);
        }
        return;
    }
    if (pass.topology != scene::PassTopology::Sprites) {
        for (const scene::Vertex& v : pass.vertices) put(v, v.x, v.y, v.u, v.v, v.z, v.q);
        return;
    }
    for (size_t i = 0; i + 1 < pass.vertices.size(); i += 2) {
        const scene::Vertex& a = pass.vertices[i];
        const scene::Vertex& b = pass.vertices[i + 1];
        put(b, a.x, a.y, a.u, a.v, b.z, b.q);
        put(b, b.x, a.y, b.u, a.v, b.z, b.q);
        put(b, a.x, b.y, a.u, b.v, b.z, b.q);
        put(b, b.x, a.y, b.u, a.v, b.z, b.q);
        put(b, b.x, b.y, b.u, b.v, b.z, b.q);
        put(b, a.x, b.y, a.u, b.v, b.z, b.q);
    }
}

// A glyph's twelve-vertex fan with its outer edges moved `margin` texels out (in texture space), so the vector glyph's outline and
// edge smoothing fit in: the fan's x, y, u, v and q are affine in the screen, so the new corners are found by solving u = S q, v = T q.
void growGlyph(std::vector<scene::Vertex>& fan, float width, float height, float margin) {
    if (fan.size() != 12) return;
    const std::array<size_t, 3> basis{2, 4, 7};
    const auto cross = [&](size_t a, size_t b) { return fan[a].x * fan[b].y - fan[b].x * fan[a].y; };
    const float det = cross(basis[0], basis[1]) + cross(basis[1], basis[2]) + cross(basis[2], basis[0]);
    if (std::fabs(det) < 1e-6f) return;
    const auto fit = [&](auto attribute) {
        const float f0 = attribute(fan[basis[0]]), f1 = attribute(fan[basis[1]]), f2 = attribute(fan[basis[2]]);
        const float x0 = fan[basis[0]].x, y0 = fan[basis[0]].y, x1 = fan[basis[1]].x, y1 = fan[basis[1]].y, x2 = fan[basis[2]].x, y2 = fan[basis[2]].y;
        const float a = (f0 * (y1 - y2) + f1 * (y2 - y0) + f2 * (y0 - y1)) / det;
        const float b = (f0 * (x2 - x1) + f1 * (x0 - x2) + f2 * (x1 - x0)) / det;
        return std::array<float, 3>{a, b, f0 - a * x0 - b * y0};
    };
    const std::array<float, 3> u = fit([](const scene::Vertex& v) { return v.u; }), t = fit([](const scene::Vertex& v) { return v.v; }), q = fit([](const scene::Vertex& v) { return v.q; });
    float low[2] = {1e30f, 1e30f}, high[2] = {-1e30f, -1e30f};
    for (const scene::Vertex& v : fan) {
        const float s = v.u / v.q * width, r = v.v / v.q * height;
        low[0] = std::min(low[0], s);
        high[0] = std::max(high[0], s);
        low[1] = std::min(low[1], r);
        high[1] = std::max(high[1], r);
    }
    for (scene::Vertex& v : fan) {
        float s = v.u / v.q * width, r = v.v / v.q * height;
        s += s <= low[0] + 0.01f ? -margin : s >= high[0] - 0.01f ? margin : 0.0f;
        r += r <= low[1] + 0.01f ? -margin : r >= high[1] - 0.01f ? margin : 0.0f;
        const float ks = s / width, kr = r / height;
        const float a0 = u[0] - ks * q[0], b0 = u[1] - ks * q[1], c0 = ks * q[2] - u[2];
        const float a1 = t[0] - kr * q[0], b1 = t[1] - kr * q[1], c1 = kr * q[2] - t[2];
        const float d = a0 * b1 - a1 * b0;
        if (std::fabs(d) < 1e-9f) continue;
        v.x = (c0 * b1 - c1 * b0) / d;
        v.y = (a0 * c1 - a1 * c0) / d;
        v.q = q[0] * v.x + q[1] * v.y + q[2];
        v.u = ks * v.q;
        v.v = kr * v.q;
    }
}

// The clock's textures at their 640 x 224 addresses:
// TEXCFLOW, TEXCKABE, TEXCBUMP, TEXCBINV, TEXCSMOK, TEXCREFA, TEXCNAVI, TEXCBLUR, TEXCSTSL, TEXCMARU.
constexpr float kTargetTextureWidth = 1024.0f, kTargetTextureHeight = 256.0f;
constexpr int32_t kClockSet = static_cast<int32_t>(scene::TextureSet::Clock);

std::pair<int32_t, int32_t> textureKey(scene::TextureSet set, int32_t number) {
    if (set == scene::TextureSet::Browser && number >= scene::kGlyphTexture && number < scene::kIconTextureBase) set = scene::TextureSet::Clock;
    return {static_cast<int32_t>(set), number};
}

constexpr const char* kClockTextures[10] = {
    "tbp-2bc0-64x64.png", "tbp-2c00-128x128.png", "tbp-2d00-64x64.png", "tbp-2d40-64x64.png", "tbp-2d80-64x64.png",
    "tbp-2dc0-64x64.png", "tbp-2e00-64x64.png", "tbp-2e40-64x64.png", "tbp-2e80-64x64.png", "tbp-2ec0-64x64.png",
};

}  // namespace

NativeRenderer::NativeRenderer(Device& device, const std::filesystem::path& shaderDirectory) : m_device(device) {
    const VkDevice d = m_device.device();
    const auto module = [&](const char* name) {
        const std::vector<char> code = readFile(shaderDirectory / name);
        VkShaderModuleCreateInfo info{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        info.codeSize = code.size();
        info.pCode = reinterpret_cast<const uint32_t*>(code.data());
        VkShaderModule m{VK_NULL_HANDLE};
        check(vkCreateShaderModule(d, &info, nullptr, &m), "shader module");
        return m;
    };
    m_vertex = module("Native.vert.spv");
    m_meshVertex = module("Mesh.vert.spv");
    m_fragment = module("Native.frag.spv");
    m_presentVertex = module("Present.vert.spv");
    m_presentFragment = module("Present.frag.spv");

    const VkDescriptorSetLayoutBinding bindings[2] = {{0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
                                                      {1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr}};
    VkDescriptorSetLayoutCreateInfo set{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    set.flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT;
    set.bindingCount = 2;
    set.pBindings = bindings;
    check(vkCreateDescriptorSetLayout(d, &set, nullptr, &m_setLayout), "set layout");
    const VkDescriptorSetLayoutBinding meshBindings[2] = {{0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT, nullptr}, {1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT, nullptr}};
    VkDescriptorSetLayoutCreateInfo meshSet{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    meshSet.bindingCount = 2;
    meshSet.pBindings = meshBindings;
    check(vkCreateDescriptorSetLayout(d, &meshSet, nullptr, &m_meshSetLayout), "mesh set layout");
    const VkDescriptorSetLayout setLayouts[2] = {m_setLayout, m_meshSetLayout};
    VkPushConstantRange push{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(PushState)};
    VkPipelineLayoutCreateInfo layout{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    layout.setLayoutCount = 2;
    layout.pSetLayouts = setLayouts;
    layout.pushConstantRangeCount = 1;
    layout.pPushConstantRanges = &push;
    check(vkCreatePipelineLayout(d, &layout, nullptr, &m_layout), "pipeline layout");

    // 0 to 3: nearest or linear, repeat or clamp, the base level only; 4 and 5: trilinear, repeat or clamp.
    for (size_t i = 0; i < m_samplers.size(); ++i) {
        const bool trilinear = i >= 4;
        VkSamplerCreateInfo s{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
        s.magFilter = s.minFilter = trilinear || i & 1 ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
        s.mipmapMode = trilinear ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST;
        s.addressModeU = s.addressModeV = s.addressModeW = (trilinear ? i & 1 : i & 2) ? VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE : VK_SAMPLER_ADDRESS_MODE_REPEAT;
        s.maxLod = trilinear ? VK_LOD_CLAMP_NONE : 0.0f;
        check(vkCreateSampler(d, &s, nullptr, &m_samplers[i]), "sampler");
    }

    VkCommandPoolCreateInfo pool{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    pool.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    pool.queueFamilyIndex = m_device.queueFamily();
    check(vkCreateCommandPool(d, &pool, nullptr, &m_pool), "command pool");
    VkCommandBufferAllocateInfo alloc{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    alloc.commandPool = m_pool;
    alloc.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    alloc.commandBufferCount = 1;
    check(vkAllocateCommandBuffers(d, &alloc, &m_commands), "command buffer");

    const VkDescriptorPoolSize poolSize{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, static_cast<uint32_t>(2 * m_meshSets.size())};
    VkDescriptorPoolCreateInfo meshPool{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    meshPool.maxSets = static_cast<uint32_t>(m_meshSets.size());
    meshPool.poolSizeCount = 1;
    meshPool.pPoolSizes = &poolSize;
    check(vkCreateDescriptorPool(d, &meshPool, nullptr, &m_meshPool), "mesh descriptor pool");
    const std::array<VkDescriptorSetLayout, 3> meshLayouts{m_meshSetLayout, m_meshSetLayout, m_meshSetLayout};
    VkDescriptorSetAllocateInfo meshAlloc{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    meshAlloc.descriptorPool = m_meshPool;
    meshAlloc.descriptorSetCount = static_cast<uint32_t>(m_meshSets.size());
    meshAlloc.pSetLayouts = meshLayouts.data();
    check(vkAllocateDescriptorSets(d, &meshAlloc, m_meshSets.data()), "mesh descriptor sets");
    for (Buffer& b : m_drawBuffers) b = createBuffer(kMeshDraws * sizeof(scene::MeshDraw), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    m_meshBuffer = createBuffer(256, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    std::memset(m_meshBuffer.mapped, 0, 256);
    check(vmaFlushAllocation(m_device.allocator(), m_meshBuffer.allocation, 0, VK_WHOLE_SIZE), "flush");
    writeMeshSets();

    m_blank = createImage(1, 1, kColourFormat, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
    submit([&](VkCommandBuffer cmd) {
        transition(cmd, m_blank, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
        const VkClearColorValue white{{1.0f, 1.0f, 1.0f, 1.0f}};
        const VkImageSubresourceRange range{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        vkCmdClearColorImage(cmd, m_blank.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &white, 1, &range);
        transition(cmd, m_blank, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    });
}

NativeRenderer::~NativeRenderer() {
    const VkDevice d = m_device.device();
    vkDeviceWaitIdle(d);
    destroyTargets();
    for (Buffer& b : m_vertices) destroyBuffer(b);
    for (Buffer& b : m_drawBuffers) destroyBuffer(b);
    destroyBuffer(m_meshBuffer);
    vkDestroyDescriptorPool(d, m_meshPool, nullptr);
    for (auto& [key, t] : m_textures) destroyImage(t.image);
    destroyImage(m_blank);
    destroyImage(m_atlas);
    for (auto& [key, p] : m_pipelines) vkDestroyPipeline(d, p, nullptr);
    for (auto& [format, p] : m_presentPipelines) vkDestroyPipeline(d, p, nullptr);
    for (VkSampler s : m_samplers) vkDestroySampler(d, s, nullptr);
    vkDestroyCommandPool(d, m_pool, nullptr);
    vkDestroyPipelineLayout(d, m_layout, nullptr);
    vkDestroyDescriptorSetLayout(d, m_setLayout, nullptr);
    vkDestroyDescriptorSetLayout(d, m_meshSetLayout, nullptr);
    vkDestroyShaderModule(d, m_vertex, nullptr);
    vkDestroyShaderModule(d, m_meshVertex, nullptr);
    vkDestroyShaderModule(d, m_fragment, nullptr);
    vkDestroyShaderModule(d, m_presentVertex, nullptr);
    vkDestroyShaderModule(d, m_presentFragment, nullptr);
}

NativeRenderer::Image NativeRenderer::createImage(uint32_t width, uint32_t height, VkFormat format, VkImageUsageFlags usage, VkSampleCountFlagBits samples, VkImageAspectFlags aspect, uint32_t levels) {
    Image image;
    image.levels = levels;
    image.format = format;
    image.aspect = aspect;
    image.width = width;
    image.height = height;
    VkImageCreateInfo info{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    info.imageType = VK_IMAGE_TYPE_2D;
    info.format = format;
    info.extent = {width, height, 1};
    info.mipLevels = levels;
    info.arrayLayers = 1;
    info.samples = samples;
    info.tiling = VK_IMAGE_TILING_OPTIMAL;
    info.usage = usage;
    info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    VmaAllocationCreateInfo alloc{};
    alloc.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
    check(vmaCreateImage(m_device.allocator(), &info, &alloc, &image.image, &image.allocation, nullptr), "image");
    VkImageViewCreateInfo view{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    view.image = image.image;
    view.viewType = VK_IMAGE_VIEW_TYPE_2D;
    view.format = format;
    view.subresourceRange = {aspect, 0, levels, 0, 1};
    check(vkCreateImageView(m_device.device(), &view, nullptr, &image.view), "image view");
    return image;
}

void NativeRenderer::destroyImage(Image& image) {
    if (image.view) vkDestroyImageView(m_device.device(), image.view, nullptr);
    if (image.image) vmaDestroyImage(m_device.allocator(), image.image, image.allocation);
    image = Image{};
}

NativeRenderer::Buffer NativeRenderer::createBuffer(VkDeviceSize size, VkBufferUsageFlags usage) {
    Buffer buffer;
    buffer.size = size;
    VkBufferCreateInfo info{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    info.size = size;
    info.usage = usage;
    VmaAllocationCreateInfo alloc{};
    alloc.usage = VMA_MEMORY_USAGE_AUTO;
    alloc.flags = VMA_ALLOCATION_CREATE_MAPPED_BIT | (usage & (VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT) ? VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT : 0) |
                  (usage & VK_BUFFER_USAGE_TRANSFER_DST_BIT ? VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT : VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT);
    VmaAllocationInfo result{};
    check(vmaCreateBuffer(m_device.allocator(), &info, &alloc, &buffer.buffer, &buffer.allocation, &result), "buffer");
    buffer.mapped = result.pMappedData;
    return buffer;
}

void NativeRenderer::destroyBuffer(Buffer& buffer) {
    if (buffer.buffer) vmaDestroyBuffer(m_device.allocator(), buffer.buffer, buffer.allocation);
    buffer = Buffer{};
}

void NativeRenderer::destroyTargets() {
    for (Target& t : m_targets) {
        destroyImage(t.resolved);
        destroyImage(t.multisampled);
    }
    destroyImage(m_depth);
}

void NativeRenderer::submit(const std::function<void(VkCommandBuffer)>& record) {
    check(vkResetCommandBuffer(m_commands, 0), "reset command buffer");
    VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    check(vkBeginCommandBuffer(m_commands, &begin), "begin command buffer");
    record(m_commands);
    check(vkEndCommandBuffer(m_commands), "end command buffer");
    VkCommandBufferSubmitInfo cmd{VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO};
    cmd.commandBuffer = m_commands;
    VkSubmitInfo2 info{VK_STRUCTURE_TYPE_SUBMIT_INFO_2};
    info.commandBufferInfoCount = 1;
    info.pCommandBufferInfos = &cmd;
    m_device.verify(vkQueueSubmit2(m_device.queue(), 1, &info, VK_NULL_HANDLE), "submit");
    m_device.verify(vkQueueWaitIdle(m_device.queue()), "wait");
}

void NativeRenderer::transition(VkCommandBuffer cmd, Image& image, VkImageLayout layout, VkPipelineStageFlags2 stage, VkAccessFlags2 access) {
    barrier(cmd, image.image, image.aspect, image.layout, layout, image.stage, image.access, stage, access);
    image.layout = layout;
    image.stage = stage;
    image.access = access;
}

void NativeRenderer::generateMipmaps(VkCommandBuffer cmd, Image& image) {
    const auto level = [&](uint32_t n, VkImageLayout from, VkImageLayout to, VkAccessFlags2 srcAccess, VkAccessFlags2 dstAccess) {
        VkImageMemoryBarrier2 b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
        b.srcStageMask = b.dstStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
        b.srcAccessMask = srcAccess;
        b.dstAccessMask = dstAccess;
        b.oldLayout = from;
        b.newLayout = to;
        b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        b.image = image.image;
        b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, n, 1, 0, 1};
        VkDependencyInfo dependency{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
        dependency.imageMemoryBarrierCount = 1;
        dependency.pImageMemoryBarriers = &b;
        vkCmdPipelineBarrier2(cmd, &dependency);
    };
    int32_t w = int32_t(image.width), h = int32_t(image.height);
    for (uint32_t n = 1; n < image.levels; ++n) {
        level(n - 1, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_ACCESS_2_TRANSFER_READ_BIT);
        const int32_t nw = std::max(w / 2, 1), nh = std::max(h / 2, 1);
        VkImageBlit blit{};
        blit.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, n - 1, 0, 1};
        blit.srcOffsets[1] = {w, h, 1};
        blit.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, n, 0, 1};
        blit.dstOffsets[1] = {nw, nh, 1};
        vkCmdBlitImage(cmd, image.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, image.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit, VK_FILTER_LINEAR);
        level(n - 1, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_ACCESS_2_TRANSFER_READ_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
        w = nw;
        h = nh;
    }
    image.stage = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
    image.access = VK_ACCESS_2_TRANSFER_WRITE_BIT;
}

void NativeRenderer::setTexture(int32_t number, uint32_t width, uint32_t height, std::span<const uint8_t> rgba) {
    setTexture(scene::TextureSet::Clock, number, width, height, rgba);
}

void NativeRenderer::setTexture(scene::TextureSet set, int32_t number, uint32_t width, uint32_t height, std::span<const uint8_t> rgba) {
    const TextureKey key{static_cast<int32_t>(set), number};
    if (rgba.size() != size_t(width) * height * 4) throw std::runtime_error("texture " + std::to_string(number) + ": wrong size");
    vkDeviceWaitIdle(m_device.device());
    if (auto found = m_textures.find(key); found != m_textures.end()) {
        destroyImage(found->second.image);
        m_textures.erase(found);
    }
    Texture texture;
    const uint32_t levels = static_cast<uint32_t>(std::bit_width(std::max(width, height)));
    texture.image = createImage(width, height, kColourFormat, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, VK_SAMPLE_COUNT_1_BIT,
                                VK_IMAGE_ASPECT_COLOR_BIT, levels);
    for (size_t i = 3; i < rgba.size(); i += 4) texture.largestAlpha = std::max(texture.largestAlpha, rgba[i]);
    Buffer staging = createBuffer(rgba.size(), VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
    std::memcpy(staging.mapped, rgba.data(), rgba.size());
    check(vmaFlushAllocation(m_device.allocator(), staging.allocation, 0, VK_WHOLE_SIZE), "flush");
    submit([&](VkCommandBuffer cmd) {
        transition(cmd, texture.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
        VkBufferImageCopy copy{};
        copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        copy.imageExtent = {width, height, 1};
        vkCmdCopyBufferToImage(cmd, staging.buffer, texture.image.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
        generateMipmaps(cmd, texture.image);
        transition(cmd, texture.image, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    });
    destroyBuffer(staging);
    m_textures.emplace(key, texture);
}

void NativeRenderer::setVectorAtlas(const scene::VectorAtlas& atlas) {
    vkDeviceWaitIdle(m_device.device());
    destroyImage(m_atlas);
    m_atlasSlots = atlas.slots;
    if (atlas.pixels.empty()) return;
    m_atlas = createImage(atlas.width, atlas.height, VK_FORMAT_R8_UNORM, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
    Buffer staging = createBuffer(atlas.pixels.size(), VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
    std::memcpy(staging.mapped, atlas.pixels.data(), atlas.pixels.size());
    check(vmaFlushAllocation(m_device.allocator(), staging.allocation, 0, VK_WHOLE_SIZE), "flush");
    submit([&](VkCommandBuffer cmd) {
        transition(cmd, m_atlas, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
        VkBufferImageCopy copy{};
        copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        copy.imageExtent = {atlas.width, atlas.height, 1};
        vkCmdCopyBufferToImage(cmd, staging.buffer, m_atlas.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
        transition(cmd, m_atlas, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    });
    destroyBuffer(staging);
}

const scene::VectorSlot* NativeRenderer::vectorSlotOf(const scene::Pass& pass) const {
    const int32_t code = pass.material.vectorCode;
    if (!m_vectorText || !m_atlas.image || code <= 0 || pass.material.source != scene::SourceKind::Texture || static_cast<size_t>(code) >= m_atlasSlots.size()) return nullptr;
    return m_atlasSlots[static_cast<size_t>(code)].present ? &m_atlasSlots[static_cast<size_t>(code)] : nullptr;
}

void NativeRenderer::writeMeshSets() {
    for (size_t i = 0; i < m_meshSets.size(); ++i) {
        const VkDescriptorBufferInfo infos[2] = {{m_drawBuffers[i].buffer, 0, VK_WHOLE_SIZE}, {m_meshBuffer.buffer, 0, VK_WHOLE_SIZE}};
        VkWriteDescriptorSet writes[2]{};
        for (uint32_t binding = 0; binding < 2; ++binding) {
            writes[binding] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            writes[binding].dstSet = m_meshSets[i];
            writes[binding].dstBinding = binding;
            writes[binding].descriptorCount = 1;
            writes[binding].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
            writes[binding].pBufferInfo = &infos[binding];
        }
        vkUpdateDescriptorSets(m_device.device(), 2, writes, 0, nullptr);
    }
}

// Each face as nine vectors: its four positions, its four texture coordinates and its normal.
void NativeRenderer::setMesh(scene::MeshId id, const scene::RodMesh& mesh) {
    const size_t faces = std::min({mesh.normals.size(), mesh.positions.size() / 4, mesh.coordinates.size() / 4});
    std::vector<float>& data = m_meshData[static_cast<size_t>(id)];
    data.clear();
    data.reserve(faces * 9 * 4);
    for (size_t face = 0; face < faces; ++face) {
        for (size_t k = 0; k < 4; ++k) data.insert(data.end(), mesh.positions[face * 4 + k].begin(), mesh.positions[face * 4 + k].end());
        for (size_t k = 0; k < 4; ++k) data.insert(data.end(), mesh.coordinates[face * 4 + k].begin(), mesh.coordinates[face * 4 + k].end());
        data.insert(data.end(), mesh.normals[face].begin(), mesh.normals[face].end());
    }
    m_meshFaces[static_cast<size_t>(id)] = static_cast<uint32_t>(faces);
    size_t total = 0;
    for (size_t i = 0; i < kMeshes; ++i) {
        m_meshBase[i] = static_cast<uint32_t>(total / 4);
        total += m_meshData[i].size();
    }
    vkDeviceWaitIdle(m_device.device());
    destroyBuffer(m_meshBuffer);
    m_meshBuffer = createBuffer(std::max<size_t>(total * sizeof(float), 256), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    std::memset(m_meshBuffer.mapped, 0, m_meshBuffer.size);
    size_t at = 0;
    for (const std::vector<float>& part : m_meshData) {
        std::memcpy(static_cast<char*>(m_meshBuffer.mapped) + at * sizeof(float), part.data(), part.size() * sizeof(float));
        at += part.size();
    }
    check(vmaFlushAllocation(m_device.allocator(), m_meshBuffer.allocation, 0, VK_WHOLE_SIZE), "flush");
    writeMeshSets();
}

// 4-bit pictures through the block's colour table. The GS looks a texel's colour up
// before it filters, so the table is applied here, once, and the pass samples the colours.
void NativeRenderer::setGlyphCache(const scene::Font& font, const scene::Frame& frame) {
    std::vector<scene::GlyphCache> layouts{frame.glyphs};
    layouts.insert(layouts.end(), frame.laterGlyphs.begin(), frame.laterGlyphs.end());
    for (size_t n = 0; n < layouts.size(); ++n) {
        const int32_t number = scene::kGlyphTexture + static_cast<int32_t>(n);
        if (n < m_glyphs.size() && layouts[n] == m_glyphs[n] && m_textures.contains({kClockSet, number})) continue;
        const std::vector<uint8_t> image = scene::glyphCacheImage(font, layouts[n]);
        setTexture(number, 1u << layouts[n].logWidth, 1u << layouts[n].logHeight, image);
        if (n >= m_glyphs.size()) m_glyphs.resize(n + 1);
        m_glyphs[n] = layouts[n];
    }
}

bool NativeRenderer::glyphLayoutIs(const scene::Frame& frame, int32_t layout) const {
    const size_t n = static_cast<size_t>(layout);
    if (n >= m_glyphs.size()) return false;
    if (n == 0) return frame.glyphs == m_glyphs[0];
    return n - 1 < frame.laterGlyphs.size() && frame.laterGlyphs[n - 1] == m_glyphs[n];
}

void NativeRenderer::loadClockTextures(const std::filesystem::path& directory) {
    for (int32_t n = 0; n < 10; ++n) {
        const std::string path = (directory / kClockTextures[n]).string();
        int w = 0, h = 0, channels = 0;
        stbi_uc* pixels = stbi_load(path.c_str(), &w, &h, &channels, 4);
        if (!pixels) throw std::runtime_error("cannot read the clock texture " + path);
        try {
            setTexture(n, uint32_t(w), uint32_t(h), std::span<const uint8_t>(pixels, size_t(w) * h * 4));
        } catch (...) {
            stbi_image_free(pixels);
            throw;
        }
        stbi_image_free(pixels);
    }
}

void NativeRenderer::configure(const NativeOutput& output) {
    if (output == m_output) return;
    if (output.width == 0 || output.height == 0) throw std::runtime_error("an empty output");
    if (!(m_device.sampleCounts() & output.samples)) throw std::runtime_error("MSAA " + std::to_string(output.samples) + "x is not supported");
    if (output.deepColour && !deepColourSupported()) throw std::runtime_error("16-bit targets are not supported");
    vkDeviceWaitIdle(m_device.device());
    destroyTargets();
    m_output = output;
    m_colourFormat = output.deepColour ? kDeepFormat : kColourFormat;
    m_alphaBound = {};
    const auto samples = static_cast<VkSampleCountFlagBits>(output.samples);
    for (size_t i = 0; i <= static_cast<size_t>(scene::TargetName::Work); ++i) createTarget(m_targets[i]);
    m_depth = createImage(output.width, output.height, kDepthFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, samples, VK_IMAGE_ASPECT_DEPTH_BIT);
    submit([&](VkCommandBuffer cmd) {
        const VkClearColorValue black{};
        const VkImageSubresourceRange colour{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        for (Target& t : m_targets)
            for (Image* image : {&t.resolved, &t.multisampled}) {
                if (!image->image) continue;
                transition(cmd, *image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
                vkCmdClearColorImage(cmd, image->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &black, 1, &colour);
            }
        transition(cmd, m_depth, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
        const VkClearDepthStencilValue zero{0.0f, 0};
        const VkImageSubresourceRange depth{VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, 0, 1};
        vkCmdClearDepthStencilImage(cmd, m_depth.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &zero, 1, &depth);
    });
}

void NativeRenderer::createTarget(Target& t) {
    t.resolved = createImage(m_output.width, m_output.height, m_colourFormat,
                             VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                             VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
    if (m_output.samples > 1)
        t.multisampled = createImage(m_output.width, m_output.height, m_colourFormat, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                                     static_cast<VkSampleCountFlagBits>(m_output.samples), VK_IMAGE_ASPECT_COLOR_BIT);
}

// The opening's Store and Extra targets exist only for frames that use them; the clock keeps its three.
void NativeRenderer::ensureTargets(VkCommandBuffer cmd, const scene::Frame& frame) {
    const VkClearColorValue black{};
    const VkImageSubresourceRange colour{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    const auto ensure = [&](scene::TargetName name) {
        Target& t = target(name);
        if (t.resolved.image) return;
        createTarget(t);
        for (Image* image : {&t.resolved, &t.multisampled}) {
            if (!image->image) continue;
            transition(cmd, *image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
            vkCmdClearColorImage(cmd, image->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &black, 1, &colour);
        }
    };
    for (const scene::Pass& pass : frame.passes) {
        if (pass.vertices.empty() && !pass.mesh) continue;
        ensure(pass.target);
        if (pass.material.source == scene::SourceKind::Target) ensure(pass.material.sourceTarget);
    }
}

VkPipeline NativeRenderer::pipeline(const scene::Pass& pass, scene::BlendOp blendOp) {
    const scene::Material& m = pass.material;
    // AA1 writes no depth on an edge pixel, and every pixel of an AA1 line is an edge pixel.
    const bool depthWrite = m.depthWrite && !(pass.topology == scene::PassTopology::Lines && pass.edgeSmoothing);
    const bool mesh = pass.mesh.has_value();
    const PipelineKey key{static_cast<int>(blendOp), static_cast<int>(m.depthTest), depthWrite, m_output.samples, mesh, m_output.deepColour};
    if (auto found = m_pipelines.find(key); found != m_pipelines.end()) return found->second;

    VkPipelineShaderStageCreateInfo stages[2]{};
    stages[0] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_VERTEX_BIT, mesh ? m_meshVertex : m_vertex, "main", nullptr};
    stages[1] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_FRAGMENT_BIT, m_fragment, "main", nullptr};
    const VkVertexInputBindingDescription binding{0, sizeof(GpuVertex), VK_VERTEX_INPUT_RATE_VERTEX};
    const VkVertexInputAttributeDescription attributes[3] = {
        {0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(GpuVertex, x)},
        {1, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(GpuVertex, u)},
        {2, 0, VK_FORMAT_R8G8B8A8_UINT, offsetof(GpuVertex, r)},
    };
    VkPipelineVertexInputStateCreateInfo input{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    input.vertexBindingDescriptionCount = mesh ? 0 : 1;
    input.pVertexBindingDescriptions = &binding;
    input.vertexAttributeDescriptionCount = mesh ? 0 : 3;
    input.pVertexAttributeDescriptions = attributes;
    VkPipelineInputAssemblyStateCreateInfo assembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo viewport{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    viewport.viewportCount = 1;
    viewport.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    raster.polygonMode = VK_POLYGON_MODE_FILL;
    raster.cullMode = VK_CULL_MODE_NONE;
    raster.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    raster.lineWidth = 1.0f;
    VkPipelineMultisampleStateCreateInfo multisample{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    multisample.rasterizationSamples = static_cast<VkSampleCountFlagBits>(m_output.samples);
    VkPipelineDepthStencilStateCreateInfo depth{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    depth.depthTestEnable = VK_TRUE;
    depth.depthWriteEnable = depthWrite ? VK_TRUE : VK_FALSE;
    depth.depthCompareOp = compareOf(m.depthTest);
    const VkPipelineColorBlendAttachmentState attachment = blendState(blendOp);
    VkPipelineColorBlendStateCreateInfo blend{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    blend.attachmentCount = 1;
    blend.pAttachments = &attachment;
    const VkDynamicState dynamics[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_BLEND_CONSTANTS};
    VkPipelineDynamicStateCreateInfo dynamic{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    dynamic.dynamicStateCount = 3;
    dynamic.pDynamicStates = dynamics;
    VkPipelineRenderingCreateInfo rendering{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
    rendering.colorAttachmentCount = 1;
    rendering.pColorAttachmentFormats = &m_colourFormat;
    rendering.depthAttachmentFormat = kDepthFormat;
    VkGraphicsPipelineCreateInfo info{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    info.pNext = &rendering;
    info.stageCount = 2;
    info.pStages = stages;
    info.pVertexInputState = &input;
    info.pInputAssemblyState = &assembly;
    info.pViewportState = &viewport;
    info.pRasterizationState = &raster;
    info.pMultisampleState = &multisample;
    info.pDepthStencilState = &depth;
    info.pColorBlendState = &blend;
    info.pDynamicState = &dynamic;
    info.layout = m_layout;
    VkPipeline p{VK_NULL_HANDLE};
    check(vkCreateGraphicsPipelines(m_device.device(), VK_NULL_HANDLE, 1, &info, nullptr, &p), "pipeline");
    m_pipelines.emplace(key, p);
    return p;
}

void NativeRenderer::beginRendering(VkCommandBuffer cmd, Target& t) {
    const bool multisampled = t.multisampled.image != VK_NULL_HANDLE;
    const VkAccessFlags2 colourAccess = VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
    if (multisampled) transition(cmd, t.multisampled, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, colourAccess);
    transition(cmd, t.resolved, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, colourAccess);
    transition(cmd, m_depth, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
               VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT);

    VkRenderingAttachmentInfo colour{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
    colour.imageView = multisampled ? t.multisampled.view : t.resolved.view;
    colour.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    colour.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
    colour.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    if (multisampled) {
        colour.resolveMode = VK_RESOLVE_MODE_AVERAGE_BIT;
        colour.resolveImageView = t.resolved.view;
        colour.resolveImageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    }
    VkRenderingAttachmentInfo depth{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
    depth.imageView = m_depth.view;
    depth.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
    depth.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
    depth.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    VkRenderingInfo info{VK_STRUCTURE_TYPE_RENDERING_INFO};
    info.renderArea = {{0, 0}, {m_output.width, m_output.height}};
    info.layerCount = 1;
    info.colorAttachmentCount = 1;
    info.pColorAttachments = &colour;
    info.pDepthAttachment = &depth;
    vkCmdBeginRendering(cmd, &info);
    const VkViewport viewport{0.0f, 0.0f, float(m_output.width), float(m_output.height), 0.0f, 1.0f};
    const VkRect2D scissor{{0, 0}, {m_output.width, m_output.height}};
    vkCmdSetViewport(cmd, 0, 1, &viewport);
    vkCmdSetScissor(cmd, 0, 1, &scissor);
}

uint32_t NativeRenderer::writtenAlphaWith(const scene::Pass& pass, scene::TextureSet set, const std::array<uint32_t, kTargets>& bounds) const {
    if (pass.edgeSmoothing) return 0x80;
    const scene::Material& m = pass.material;
    uint32_t vertex = 0;
    for (const scene::Vertex& v : pass.vertices) vertex = std::max<uint32_t>(vertex, v.a);
    if (pass.mesh) {
        if (pass.mesh->emitter == static_cast<int32_t>(scene::MeshEmitter::Refracted)) return 0x80;
        vertex = static_cast<uint32_t>(pass.mesh->a);
    }
    if (m.source == scene::SourceKind::Texture) {
        const auto found = m_textures.find(textureKey(set, m.texture));
        return found == m_textures.end() ? vertex : vertex * found->second.largestAlpha / 128;
    }
    if (m.source == scene::SourceKind::Target) return vertex * (m.colourOnly ? 0x7fu : bounds[static_cast<size_t>(m.sourceTarget)]) / 128;
    return vertex;
}

// Targets store alpha / 128 in UNORM, so a byte above 0x80 would saturate. The frame's passes are walked first:
// each target's bound grows with what is written to it, and in Debug a frame that would write or multiply by more
// than 0x80 is refused before anything is recorded.
void NativeRenderer::checkAlpha(const scene::Frame& frame) {
    std::array<uint32_t, kTargets> bounds = m_alphaBound;
    for (const scene::Pass& pass : frame.passes) {
        if (pass.vertices.empty() && !pass.mesh) continue;
        if (pass.material.perPixelAlpha && pass.material.blend != scene::BlendOp::Opaque)
            throw std::logic_error("pass " + pass.name + ": per-pixel alpha with blending is not drawn (every opening pass that sets it has blending off)");
        const uint32_t written = writtenAlphaWith(pass, frame.textureSet, bounds);
        const scene::BlendOp blend = pass.material.blend;
        uint32_t factor = written;
        if (blend == scene::BlendOp::Opaque) factor = 0;
        else if (blend == scene::BlendOp::FixedOver || blend == scene::BlendOp::FixedAdd || blend == scene::BlendOp::SubtractFixed) factor = pass.material.blendConstant;
        else if (blend == scene::BlendOp::AddDestinationAlpha) factor = bounds[static_cast<size_t>(pass.target)];
#ifndef NDEBUG
        if (written > 0x80 || factor > 0x80) {
            char text[96];
            std::snprintf(text, sizeof text, " writes alpha 0x%x and blends by 0x%x, above 0x80", written, factor);
            throw std::logic_error("pass " + pass.name + text);
        }
#endif
        uint32_t& bound = bounds[static_cast<size_t>(pass.target)];
        bound = std::max(bound, std::min(written, 0x80u));
    }
    m_alphaBound = bounds;
}

void NativeRenderer::record(VkCommandBuffer cmd, const scene::Frame& frame) {
    if (m_output.width == 0) throw std::runtime_error("the renderer has no output");
    checkAlpha(frame);
    ensureTargets(cmd, frame);
    std::vector<GpuVertex>& vertices = m_staging;
    std::vector<std::pair<uint32_t, uint32_t>>& ranges = m_ranges;
    std::vector<int32_t>& meshIndex = m_meshIndex;
    vertices.clear();
    ranges.clear();
    meshIndex.clear();
    m_passSlots.clear();
    int32_t meshDraws = 0;
    for (const scene::Pass& pass : frame.passes) {
        if (pass.mesh) {
            const scene::MeshDraw& draw = *pass.mesh;
            if (draw.mesh < 0 || static_cast<size_t>(draw.mesh) >= kMeshes || draw.faces < 0 || static_cast<uint32_t>(draw.faces) > m_meshFaces[static_cast<size_t>(draw.mesh)])
                throw std::runtime_error("pass " + pass.name + ": a mesh draw of a mesh that is not registered or has fewer faces");
            ranges.emplace_back(0, static_cast<uint32_t>(draw.faces) * 6);
            meshIndex.push_back(meshDraws++);
            m_passSlots.push_back(nullptr);
            continue;
        }
        const size_t first = vertices.size();
        const scene::VectorSlot* vector = vectorSlotOf(pass);
        if (const auto cache = vector ? m_textures.find(textureKey(frame.textureSet, pass.material.texture)) : m_textures.end(); vector && cache != m_textures.end()) {
            scene::Pass grown = pass;
            growGlyph(grown.vertices, float(cache->second.image.width), float(cache->second.image.height), 2.0f);
            appendVertices(vertices, grown, frame.depthBits);
        } else {
            vector = nullptr;
            appendVertices(vertices, pass, frame.depthBits);
        }
        m_passSlots.push_back(vector);
        ranges.emplace_back(static_cast<uint32_t>(first), static_cast<uint32_t>(vertices.size() - first));
        meshIndex.push_back(-1);
    }
    if (vertices.empty() && meshDraws == 0) return;
    if (static_cast<size_t>(meshDraws) > kMeshDraws) throw std::runtime_error("a frame with more mesh draws than the renderer holds");

    const uint32_t slot = m_slot;
    m_slot = (m_slot + 1) % m_vertices.size();
    if (!vertices.empty()) {
        Buffer& buffer = m_vertices[slot];
        const VkDeviceSize bytes = vertices.size() * sizeof(GpuVertex);
        if (buffer.size < bytes) {
            destroyBuffer(buffer);
            buffer = createBuffer(std::max<VkDeviceSize>(bytes * 2, 1 << 20), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
        }
        std::memcpy(buffer.mapped, vertices.data(), bytes);
        check(vmaFlushAllocation(m_device.allocator(), buffer.allocation, 0, VK_WHOLE_SIZE), "flush");
        const VkDeviceSize offset = 0;
        vkCmdBindVertexBuffers(cmd, 0, 1, &buffer.buffer, &offset);
    }
    if (meshDraws > 0) {
        Buffer& records = m_drawBuffers[slot];
        for (size_t i = 0; i < frame.passes.size(); ++i) {
            if (meshIndex[i] < 0) continue;
            scene::MeshDraw draw = *frame.passes[i].mesh;
            draw.mesh = static_cast<int32_t>(m_meshBase[static_cast<size_t>(draw.mesh)]);
            std::memcpy(static_cast<char*>(records.mapped) + static_cast<size_t>(meshIndex[i]) * sizeof(scene::MeshDraw), &draw, sizeof draw);
        }
        check(vmaFlushAllocation(m_device.allocator(), records.allocation, 0, static_cast<VkDeviceSize>(meshDraws) * sizeof(scene::MeshDraw)), "flush");
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_layout, 1, 1, &m_meshSets[slot], 0, nullptr);
    }

    Target* open = nullptr;
    VkPipeline bound = VK_NULL_HANDLE;
    struct Pushed {
        VkSampler sampler{VK_NULL_HANDLE};
        VkImageView view{VK_NULL_HANDLE};
        bool valid{false};
    } pushedImage;
    float lastConstant = 0.0f;
    bool constantValid = false;
    PushState lastPush{};
    bool pushValid = false;
    for (size_t i = 0; i < frame.passes.size(); ++i) {
        const scene::Pass& pass = frame.passes[i];
        const scene::Material& m = pass.material;
        if (ranges[i].second == 0) continue;
        Target& drawn = target(pass.target);
        Target* source = m.source == scene::SourceKind::Target ? &target(m.sourceTarget) : nullptr;
        if (source == &drawn) throw std::logic_error("pass " + pass.name + " reads the target it draws to");
        const bool settle = source && source->resolved.layout != VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        if (open && (open != &drawn || settle)) {
            vkCmdEndRendering(cmd);
            open = nullptr;
        }
        if (settle) transition(cmd, source->resolved, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
        if (!open) {
            beginRendering(cmd, drawn);
            open = &drawn;
            bound = VK_NULL_HANDLE;
        }
        if (m_device.labels()) m_device.beginLabel(cmd, pass.name);
        PushState push{};
        push.scene[0] = float(frame.width);
        push.scene[1] = float(frame.height);
        push.scene[2] = float(m_output.width);
        push.scene[3] = float(m_output.height);
        VkImageView view = m_blank.view;
        if (m.source == scene::SourceKind::Texture) {
            const auto found = m_textures.find(textureKey(frame.textureSet, m.texture));
            if (found == m_textures.end()) throw std::runtime_error("pass " + pass.name + ": no texture " + std::to_string(m.texture));
            if (frame.textureSet != scene::TextureSet::Opening && m.texture >= scene::kGlyphTexture && m.texture < scene::kIconTextureBase && !glyphLayoutIs(frame, m.texture - scene::kGlyphTexture)) throw std::runtime_error("pass " + pass.name + ": the glyph cache set is not the frame's");
            const Image& image = found->second.image;
            view = image.view;
            push.source[0] = push.source[2] = float(image.width);
            push.source[1] = push.source[3] = float(image.height);
            push.mode[0] = 1;
            push.shade[2] = 255;
        } else if (source) {
            view = source->resolved.view;
            push.source[0] = float(frame.width);
            push.source[1] = float(frame.height);
            push.source[2] = float(m_output.width);
            push.source[3] = float(m_output.height);
            push.mode[0] = 2;
            push.shade[2] = 128;
            if (frame.textureSet == scene::TextureSet::Opening) {
                push.extent[0] = kTargetTextureWidth;
                push.extent[1] = kTargetTextureHeight;
            }
        }
        for (int k = 0; k < 4; ++k) push.region[k] = float(m.region[k]);
        push.mode[1] = m.coordinates == scene::CoordinateKind::Projective;
        push.mode[2] = m.sampling == scene::Sampling::ClampToRegion;
        push.mode[3] = m.colourOnly;
        push.shade[0] = pass.edgeSmoothing;
        if (const scene::VectorSlot* vector = m_passSlots[i]) {
            push.mode[2] = 0;
            push.shade[3] = 1;
            push.glyph[0] = vector->x;
            push.glyph[1] = vector->y;
        }

        const bool glyphs = m.texture >= scene::kGlyphTexture && m.texture < scene::kIconTextureBase && frame.textureSet != scene::TextureSet::Opening;
        const bool smooth = m_smoothTextures && m.source == scene::SourceKind::Texture && !glyphs;
        const VkSampler sampler = smooth ? m_samplers[4 + (m.sampling == scene::Sampling::Repeat ? 0 : 1)] : m_samplers[(m.bilinear ? 1 : 0) | (m.sampling == scene::Sampling::Repeat ? 0 : 2)];
        if (!pushedImage.valid || pushedImage.sampler != sampler || pushedImage.view != view) {
            const VkDescriptorImageInfo images[2] = {{sampler, view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                                     {m_samplers[3], m_atlas.image ? m_atlas.view : m_blank.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}};
            VkWriteDescriptorSet writes[2]{};
            for (uint32_t binding = 0; binding < 2; ++binding) {
                writes[binding] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
                writes[binding].dstBinding = binding;
                writes[binding].descriptorCount = 1;
                writes[binding].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
                writes[binding].pImageInfo = &images[binding];
            }
            vkCmdPushDescriptorSet(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_layout, 0, 2, writes);
            pushedImage = {sampler, view, true};
        }

        const float constant = float(m.blendConstant) / 128.0f;
        if (!constantValid || std::memcmp(&constant, &lastConstant, sizeof constant) != 0) {
            const float constants[4] = {constant, constant, constant, constant};
            vkCmdSetBlendConstants(cmd, constants);
            lastConstant = constant;
            constantValid = true;
        }
        const VkPipeline p = pipeline(pass, m.blend);
        if (p != bound) {
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, p);
            bound = p;
        }
        push.shade[1] = premultiplied(m.blend);
        if (!pushValid || std::memcmp(&push, &lastPush, sizeof push) != 0) {
            vkCmdPushConstants(cmd, m_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof push, &push);
            lastPush = push;
            pushValid = true;
        }
        vkCmdDraw(cmd, ranges[i].second, 1, ranges[i].first, meshIndex[i] < 0 ? 0u : static_cast<uint32_t>(meshIndex[i]));
        m_device.endLabel(cmd);
    }
    if (open) vkCmdEndRendering(cmd);
}

void NativeRenderer::draw(const scene::Frame& frame) {
    submit([&](VkCommandBuffer cmd) { record(cmd, frame); });
}

std::vector<uint8_t> NativeRenderer::readTarget(scene::TargetName name) {
    if (m_output.width == 0) throw std::runtime_error("the renderer has no output");
    const size_t bytes = size_t(m_output.width) * m_output.height * 4;
    Image& image = target(name).resolved;
    if (!image.image) return std::vector<uint8_t>(bytes, 0);
    const size_t stored = m_colourFormat == kDeepFormat ? bytes * 2 : bytes;
    Buffer readback = createBuffer(stored, VK_BUFFER_USAGE_TRANSFER_DST_BIT);
    submit([&](VkCommandBuffer cmd) {
        transition(cmd, image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_2_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_READ_BIT);
        VkBufferImageCopy copy{};
        copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        copy.imageExtent = {m_output.width, m_output.height, 1};
        vkCmdCopyImageToBuffer(cmd, image.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback.buffer, 1, &copy);
    });
    check(vmaInvalidateAllocation(m_device.allocator(), readback.allocation, 0, VK_WHOLE_SIZE), "invalidate");
    std::vector<uint8_t> rgba(bytes);
    if (stored == bytes) {
        std::memcpy(rgba.data(), readback.mapped, bytes);
    } else {
        const uint16_t* wide = static_cast<const uint16_t*>(readback.mapped);
        for (size_t i = 0; i < bytes; ++i) rgba[i] = static_cast<uint8_t>((uint32_t(wide[i]) * 255u + 32767u) / 65535u);
    }
    destroyBuffer(readback);
    for (size_t i = 3; i < bytes; i += 4) rgba[i] = static_cast<uint8_t>(std::lround(rgba[i] * 128.0 / 255.0));
    return rgba;
}

bool NativeRenderer::deepColourSupported() const {
    VkFormatProperties properties{};
    vkGetPhysicalDeviceFormatProperties(m_device.physicalDevice(), kDeepFormat, &properties);
    const VkFormatFeatureFlags needed = VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT | VK_FORMAT_FEATURE_TRANSFER_SRC_BIT;
    return (properties.optimalTilingFeatures & needed) == needed;
}

VkPipeline NativeRenderer::presentPipeline(VkFormat format) {
    if (auto found = m_presentPipelines.find(format); found != m_presentPipelines.end()) return found->second;
    VkPipelineShaderStageCreateInfo stages[2]{};
    stages[0] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_VERTEX_BIT, m_presentVertex, "main", nullptr};
    stages[1] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_FRAGMENT_BIT, m_presentFragment, "main", nullptr};
    VkPipelineVertexInputStateCreateInfo input{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo assembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo viewport{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    viewport.viewportCount = 1;
    viewport.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    raster.polygonMode = VK_POLYGON_MODE_FILL;
    raster.cullMode = VK_CULL_MODE_NONE;
    raster.lineWidth = 1.0f;
    VkPipelineMultisampleStateCreateInfo multisample{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo depth{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    const VkPipelineColorBlendAttachmentState attachment = blendState(scene::BlendOp::Opaque);
    VkPipelineColorBlendStateCreateInfo blend{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    blend.attachmentCount = 1;
    blend.pAttachments = &attachment;
    const VkDynamicState dynamics[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dynamic{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    dynamic.dynamicStateCount = 2;
    dynamic.pDynamicStates = dynamics;
    VkPipelineRenderingCreateInfo rendering{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
    rendering.colorAttachmentCount = 1;
    rendering.pColorAttachmentFormats = &format;
    VkGraphicsPipelineCreateInfo info{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    info.pNext = &rendering;
    info.stageCount = 2;
    info.pStages = stages;
    info.pVertexInputState = &input;
    info.pInputAssemblyState = &assembly;
    info.pViewportState = &viewport;
    info.pRasterizationState = &raster;
    info.pMultisampleState = &multisample;
    info.pDepthStencilState = &depth;
    info.pColorBlendState = &blend;
    info.pDynamicState = &dynamic;
    info.layout = m_layout;
    VkPipeline p{VK_NULL_HANDLE};
    check(vkCreateGraphicsPipelines(m_device.device(), VK_NULL_HANDLE, 1, &info, nullptr, &p), "present pipeline");
    m_presentPipelines.emplace(format, p);
    return p;
}

void NativeRenderer::present(VkCommandBuffer cmd, VkImage image, VkImageView view, VkFormat format, VkExtent2D extent, scene::TargetName shown, VkRect2D placed) {
    Image& source = target(shown).resolved;
    if (!source.image) throw std::runtime_error("the shown target has not been drawn");
    if (m_output.deepColour) {
        transition(cmd, source, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
        VkRenderingAttachmentInfo colour{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
        colour.imageView = view;
        colour.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        colour.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        colour.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        colour.clearValue.color = {{0.0f, 0.0f, 0.0f, 1.0f}};
        VkRenderingInfo info{VK_STRUCTURE_TYPE_RENDERING_INFO};
        info.renderArea = {{0, 0}, extent};
        info.layerCount = 1;
        info.colorAttachmentCount = 1;
        info.pColorAttachments = &colour;
        vkCmdBeginRendering(cmd, &info);
        const VkViewport viewport{float(placed.offset.x), float(placed.offset.y), float(std::max(placed.extent.width, 1u)), float(std::max(placed.extent.height, 1u)), 0.0f, 1.0f};
        vkCmdSetViewport(cmd, 0, 1, &viewport);
        vkCmdSetScissor(cmd, 0, 1, &info.renderArea);
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, presentPipeline(format));
        const bool exact = placed.extent.width == source.width && placed.extent.height == source.height;
        const VkDescriptorImageInfo picture{m_samplers[exact ? 2 : 3], source.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        write.dstBinding = 0;
        write.descriptorCount = 1;
        write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        write.pImageInfo = &picture;
        vkCmdPushDescriptorSet(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_layout, 0, 1, &write);
        vkCmdDraw(cmd, 3, 1, 0, 0);
        vkCmdEndRendering(cmd);
        barrier(cmd, image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
        return;
    }
    transition(cmd, source, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_2_BLIT_BIT, VK_ACCESS_2_TRANSFER_READ_BIT);
    barrier(cmd, image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
            VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_2_CLEAR_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
    const VkClearColorValue black{{0.0f, 0.0f, 0.0f, 1.0f}};
    const VkImageSubresourceRange range{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    vkCmdClearColorImage(cmd, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &black, 1, &range);
    barrier(cmd, image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_CLEAR_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
            VK_PIPELINE_STAGE_2_BLIT_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);

    const int32_t x0 = placed.offset.x, y0 = placed.offset.y;
    VkImageBlit blit{};
    blit.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    blit.srcOffsets[1] = {int32_t(source.width), int32_t(source.height), 1};
    blit.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    blit.dstOffsets[0] = {x0, y0, 0};
    blit.dstOffsets[1] = {x0 + int32_t(std::max(placed.extent.width, 1u)), y0 + int32_t(std::max(placed.extent.height, 1u)), 1};
    vkCmdBlitImage(cmd, source.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit,
                   placed.extent.width == source.width && placed.extent.height == source.height ? VK_FILTER_NEAREST : VK_FILTER_LINEAR);
    barrier(cmd, image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_BLIT_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
            VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
}

}  // namespace render
