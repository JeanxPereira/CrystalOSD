#pragma once
#include <vulkan/vulkan.h>
#include <vk_mem_alloc.h>
#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <span>
#include <tuple>
#include <vector>

#include "Render/Device.hpp"
#include "Scene/Text/Font.hpp"
#include "Scene/Clock/Rods.hpp"
#include "Scene/Frame.hpp"
#include "Scene/Text/Text.hpp"
#include "Scene/Text/VectorFont.hpp"

namespace render {

// The resolution the frame is drawn at (its scale is height / 448: the NTSC frame of two 224-line fields)
// and the MSAA sample count, which replaces the OSD's edge antialiasing. `deepColour`: the targets keep 16 bits a
// channel (clamped like the console's 8, so every blend saturates where it did) and the shown picture is dithered.
struct NativeOutput {
    uint32_t width = 640, height = 448;
    uint32_t samples = 1;
    bool deepColour = false;
    bool operator==(const NativeOutput&) const = default;
};

struct GpuVertex {
    float x, y, z;
    float u, v, q;
    uint8_t r, g, b, a;
};

// Draws a scene::Frame with an ordinary graphics pipeline: float blending, no GS rules.
// Units (scene/Frame.hpp): colour bytes, alpha 0x80 = 1.0. Targets store alpha / 128, so a target read back
// or sampled gives the alpha byte the OSD would have; readTarget converts at that boundary.
class NativeRenderer {
public:
    NativeRenderer(Device& device, const std::filesystem::path& shaderDirectory);
    ~NativeRenderer();
    NativeRenderer(const NativeRenderer&) = delete;
    NativeRenderer& operator=(const NativeRenderer&) = delete;

    void setTexture(int32_t number, uint32_t width, uint32_t height, std::span<const uint8_t> rgba);
    void setTexture(scene::TextureSet set, int32_t number, uint32_t width, uint32_t height, std::span<const uint8_t> rgba);
    // The opening's textures:
    // tex<number>-<width>x<height>.png, RGBA8 with TEXA's alpha, drawn by frames of scene::TextureSet::Opening.
    // The ten clock textures as PNG files, texture n at its 640 x 224 address.
    void loadClockTextures(const std::filesystem::path& directory);
    // The glyph cache layouts (scene::kGlyphTexture + n) a frame's text samples; made again only when their cells change.
    void setGlyphCache(const scene::Font& font, const scene::Frame& frame);
    // The vector glyphs' distance atlas, kept on the GPU, and whether the text passes that name one of its codes draw from it instead of the console's pictures.
    void setVectorAtlas(const scene::VectorAtlas& atlas);
    void setVectorText(bool on) { m_vectorText = on; }
    // Textures (not the glyph cache) sampled through their mipmaps with trilinear filtering, instead of the GS's own sampling.
    void setSmoothTextures(bool on) { m_smoothTextures = on; }
    bool hasVectorAtlas() const { return m_atlas.image != VK_NULL_HANDLE; }
    // A mesh the frames draw by record (scene::MeshDraw): kept on the GPU, replaced only by another call.
    void setMesh(scene::MeshId id, const scene::RodMesh& mesh);

    void configure(const NativeOutput& output);
    const NativeOutput& output() const { return m_output; }

    void record(VkCommandBuffer cmd, const scene::Frame& frame);
    void draw(const scene::Frame& frame);
    std::vector<uint8_t> readTarget(scene::TargetName target);
    // `image` (`view`, of `format` and `extent`) is in COLOR_ATTACHMENT_OPTIMAL and is left so; the target is drawn
    // at `placed` with black around it.
    void present(VkCommandBuffer cmd, VkImage image, VkImageView view, VkFormat format, VkExtent2D extent, scene::TargetName shown, VkRect2D placed);
    // Whether the GPU blends into 16-bit targets (NativeOutput::deepColour).
    bool deepColourSupported() const;


private:
    struct Image {
        VkImage image{VK_NULL_HANDLE};
        VkImageView view{VK_NULL_HANDLE};
        VmaAllocation allocation{VK_NULL_HANDLE};
        VkFormat format{VK_FORMAT_UNDEFINED};
        VkImageAspectFlags aspect{VK_IMAGE_ASPECT_COLOR_BIT};
        uint32_t width{0}, height{0}, levels{1};
        VkImageLayout layout{VK_IMAGE_LAYOUT_UNDEFINED};
        VkPipelineStageFlags2 stage{VK_PIPELINE_STAGE_2_NONE};
        VkAccessFlags2 access{0};
    };
    struct Target {
        Image resolved;
        Image multisampled;
    };
    struct Buffer {
        VkBuffer buffer{VK_NULL_HANDLE};
        VmaAllocation allocation{VK_NULL_HANDLE};
        void* mapped{nullptr};
        VkDeviceSize size{0};
    };
    struct Texture {
        Image image;
        uint8_t largestAlpha{0};
    };
    using PipelineKey = std::tuple<int, int, bool, uint32_t, bool, bool>;
    using TextureKey = std::pair<int32_t, int32_t>;
    static constexpr size_t kTargets = 5;
    static constexpr size_t kMeshes = 2;
    static constexpr size_t kMeshDraws = 2048;

    Image createImage(uint32_t width, uint32_t height, VkFormat format, VkImageUsageFlags usage, VkSampleCountFlagBits samples, VkImageAspectFlags aspect, uint32_t levels = 1);
    void destroyImage(Image& image);
    Buffer createBuffer(VkDeviceSize size, VkBufferUsageFlags usage);
    void destroyBuffer(Buffer& buffer);
    void destroyTargets();
    void submit(const std::function<void(VkCommandBuffer)>& record);
    void transition(VkCommandBuffer cmd, Image& image, VkImageLayout layout, VkPipelineStageFlags2 stage, VkAccessFlags2 access);
    // Every level below the first halved from the one above; `image` is in TRANSFER_DST_OPTIMAL and is left so.
    void generateMipmaps(VkCommandBuffer cmd, Image& image);
    VkPipeline pipeline(const scene::Pass& pass, scene::BlendOp blend);
    VkPipeline presentPipeline(VkFormat format);
    void createTarget(Target& target);
    void ensureTargets(VkCommandBuffer cmd, const scene::Frame& frame);
    Target& target(scene::TargetName name) { return m_targets[static_cast<size_t>(name)]; }
    void beginRendering(VkCommandBuffer cmd, Target& target);
    uint32_t writtenAlphaWith(const scene::Pass& pass, scene::TextureSet set, const std::array<uint32_t, kTargets>& bounds) const;
    void checkAlpha(const scene::Frame& frame);
    void writeMeshSets();
    const scene::VectorSlot* vectorSlotOf(const scene::Pass& pass) const;

    Device& m_device;
    VkShaderModule m_vertex{VK_NULL_HANDLE}, m_meshVertex{VK_NULL_HANDLE}, m_fragment{VK_NULL_HANDLE};
    VkShaderModule m_presentVertex{VK_NULL_HANDLE}, m_presentFragment{VK_NULL_HANDLE};
    VkFormat m_colourFormat{VK_FORMAT_R8G8B8A8_UNORM};
    std::map<VkFormat, VkPipeline> m_presentPipelines;
    VkDescriptorSetLayout m_setLayout{VK_NULL_HANDLE}, m_meshSetLayout{VK_NULL_HANDLE};
    VkDescriptorPool m_meshPool{VK_NULL_HANDLE};
    std::array<VkDescriptorSet, 3> m_meshSets{};
    VkPipelineLayout m_layout{VK_NULL_HANDLE};
    std::array<VkSampler, 6> m_samplers{};
    std::map<PipelineKey, VkPipeline> m_pipelines;
    VkCommandPool m_pool{VK_NULL_HANDLE};
    VkCommandBuffer m_commands{VK_NULL_HANDLE};
    std::map<TextureKey, Texture> m_textures;
    Image m_blank;
    std::array<Target, kTargets> m_targets{};
    std::array<uint32_t, kTargets> m_alphaBound{};
    Image m_depth;
    NativeOutput m_output{0, 0, 0};
    std::array<Buffer, 3> m_vertices{};
    std::array<Buffer, 3> m_drawBuffers{};
    Buffer m_meshBuffer;
    std::array<std::vector<float>, kMeshes> m_meshData;
    std::array<uint32_t, kMeshes> m_meshBase{}, m_meshFaces{};
    std::vector<int32_t> m_meshIndex;
    uint32_t m_slot{0};
    std::vector<GpuVertex> m_staging;
    std::vector<std::pair<uint32_t, uint32_t>> m_ranges;
    std::vector<scene::GlyphCache> m_glyphs;
    Image m_atlas;
    std::vector<scene::VectorSlot> m_atlasSlots;
    bool m_vectorText{false};
    bool m_smoothTextures{false};
    std::vector<const scene::VectorSlot*> m_passSlots;
    bool glyphLayoutIs(const scene::Frame& frame, int32_t layout) const;
};

}  // namespace render
