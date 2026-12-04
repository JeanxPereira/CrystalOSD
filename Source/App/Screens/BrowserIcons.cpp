#include "App/Screens/BrowserIcons.hpp"

#include "Assets/Ico.hpp"
#include "Scene/Opening/Vu0.hpp"

namespace app {

namespace {

using namespace scene;
using namespace scene::browser;
using V = opening::Vu0<NativeArithmetic>;

constexpr uint32_t kDirections = 0x002BD7B0, kColours = 0x002BD810, kAmbient = 0x002BD870;
constexpr uint32_t kItemAngle = 0x0036FEA4, kRootAngle = 0x0036FE84, kRootY = 0x0036FEB0;
constexpr int32_t kDeviceSlots = 16;

Vec4 vector(const ProgramImage& program, uint32_t address) { return {program.single(address), program.single(address + 4), program.single(address + 8), program.single(address + 12)}; }

IconLightTables loadTables(const ProgramImage& program) {
    IconLightTables out;
    for (uint32_t k = 0; k < 2; ++k) {
        for (uint32_t i = 0; i < 3; ++i) {
            out.directions[k][i] = vector(program, kDirections + 0x30 * k + 0x10 * i);
            out.colours[k][i] = vector(program, kColours + 0x30 * k + 0x10 * i);
        }
        out.ambient[k] = vector(program, kAmbient + 0x10 * k);
    }
    return out;
}

}

BrowserIcons::BrowserIcons(std::shared_ptr<const ProgramImage> program, std::shared_ptr<const assets::IconImage> image, bool pal)
    : m_program(std::move(program)), m_image(std::move(image)), m_pal(pal), m_tables(loadTables(*m_program)) {
    IconCamera camera;
    camera.pal = pal;
    m_vp = IconDraw<NativeArithmetic>::viewProjection(camera);
    for (int32_t slot = 0; slot < kDeviceSlots; ++slot) {
        const assets::Ico& ico = m_image->icons[static_cast<size_t>(slot)];
        m_renderer.slots().install(slot, "ICOB" + std::string(assets::kIconNames[static_cast<size_t>(slot)]), slotData(ico), m_counter);
        queueTexture(slot, ico);
    }
}

void BrowserIcons::beginFrame() {
    m_counter = iconNextFrameCounter(m_counter);
    m_renderer.slots().clear();
    for (int32_t slot = 0; slot < kDeviceSlots; ++slot) m_renderer.slots().touch(slot, true, m_counter);
}

IconSlotData BrowserIcons::slotData(const assets::Ico& ico) const {
    IconSlotData out;
    out.shapes = ico.shapes;
    out.headerFloat = asFloat(ico.headerFloatBits);
    out.box = IconDraw<NativeArithmetic>::box(ico.positions);
    out.textured = ico.hasTexture();
    if (!ico.tracks.empty()) {
        const assets::IcoTrack& track = ico.tracks.front();
        out.track.length = track.length;
        out.track.speedBits = track.scaleBits;
        out.track.offset = static_cast<int32_t>(track.offset);
        for (const assets::IcoKeyTrack& shape : track.shapes) out.track.shapes.push_back({shape.shape, shape.keys});
    }
    IconMesh mesh;
    mesh.shapes = ico.shapes;
    mesh.flags = ico.flags;
    mesh.vertexCount = ico.vertexCount;
    mesh.positions = ico.positions;
    mesh.normals = ico.normals;
    mesh.uvs = ico.uvs;
    mesh.colours = ico.colours;
    out.chunks = iconChunks(mesh);
    return out;
}

// HDD OSD 0x0023A708: the 128 x 128 PSMCT16 upload under TCC 0, so the alpha the draw uses is the vertex's.
void BrowserIcons::queueTexture(int32_t slot, const assets::Ico& ico) {
    if (!ico.hasTexture()) return;
    IconUpload upload;
    upload.number = kIconTextureBase + slot;
    upload.rgba = ico.textureRgba8();
    for (size_t i = 3; i < upload.rgba.size(); i += 4) upload.rgba[i] = 128;
    m_uploads.push_back(std::move(upload));
}

// HDD OSD 0x00257860: the item sits at the grid position with z 0 and angles (the item angle, 0, 0); the page matrix is
// TransMatrix(RotMatrix(unit, (a, 0, 0)), (0, y, d8)), d8 the layout's depth (0x002551B0) and root.z (0x00257FD0).
BrowserIcons::Pose BrowserIcons::pose(float x, float y, const PageLayout& layout, int32_t mode, int32_t stamp, float scale) const {
    Pose out;
    out.item.angles = {m_program->single(kItemAngle), 0.0f, 0.0f};
    out.item.position = {x, y, 0.0f};
    out.item.flags = 4;
    out.item.mode = mode;
    out.item.stamp = stamp;
    out.item.scale = scale;
    out.root.z = layout.d8;
    out.root.page = V::transMatrix(V::rotMatrix(V::unitMatrix(), {m_program->single(kRootAngle), 0.0f, 0.0f, 1.0f}), {0.0f, m_program->single(kRootY), layout.d8, 1.0f});
    return out;
}

void BrowserIcons::drawSlot(Frame& frame, int32_t slot, float x, float y, const PageLayout& layout, int32_t mode, int32_t device, int32_t stamp, float scale) {
    Pose p = pose(x, y, layout, mode, stamp, scale);
    const IconGlobals globals;
    const IconWorld world = IconDraw<NativeArithmetic>::itemWorld(p.item, p.root, globals);
    if (!world.near) return;
    IconDrawCall call;
    call.world = world.world;
    call.vp = m_vp;
    call.counter = static_cast<int32_t>(m_counter);
    call.stamp = p.item.stamp;
    call.lights = world.lightArgument ? IconDraw<NativeArithmetic>::itemLights(*world.lightArgument, m_tables) : IconDraw<NativeArithmetic>::rowLights(device, m_tables);
    m_renderer.draw(frame, slot, call);
}

// HDD OSD 0x00258F38: the header's own world matrix and view (VPp from VP and the mode's Y), drawn with the record's slot and
// stamp when 40.0 < root.z; root.z is the page's depth, the layout's d8.
void BrowserIcons::drawHeader(Frame& frame, const DeviceIcon& icon, const PageLayout& layout, int32_t device) {
    IconItem item = icon.item;
    const IconWorld world = IconDraw<NativeArithmetic>::headerWorld(item, layout.d8, IconGlobals{});
    if (!world.near) return;
    IconDrawCall call;
    call.world = world.world;
    call.vp = IconDraw<NativeArithmetic>::headerView(item.mode, false, m_pal, m_vp);
    call.counter = static_cast<int32_t>(m_counter);
    call.stamp = item.stamp;
    call.lights = world.lightArgument ? IconDraw<NativeArithmetic>::itemLights(*world.lightArgument, m_tables) : IconDraw<NativeArithmetic>::rowLights(device, m_tables);
    m_renderer.draw(frame, icon.ico, call);
}

void BrowserIcons::drawDevice(Frame& frame, const DeviceIcon& icon, const PageLayout& layout, int32_t device) {
    if (icon.ico < 0 || icon.ico >= kDeviceSlots) return;
    if (icon.role == DeviceIcon::Role::Header) return drawHeader(frame, icon, layout, device);
    drawSlot(frame, icon.ico, icon.x, icon.y, layout, icon.ico, device, icon.index, 1.0f);
}

// HDD OSD 0x00257860: the item's scale is 1 at rest and, until its appear counter (record +0xAC) reaches its cap, the
// counter times 0.0625 (NTSC) or over 14 (PAL).
static float appearScale(const SaveItem& item) {
    if (item.appear == item.appearFull) return 1.0f;
    const float counter = static_cast<float>(item.appear);
    return item.appearFull == 14 ? NativeArithmetic::mul(1.0f, NativeArithmetic::quotientExact(counter, 14.0f)) : NativeArithmetic::mul(1.0f, NativeArithmetic::mul(counter, 0.0625f));
}

// HDD OSD 0x0023E368 and 0x0023F970: the card file "mc%d:<save>/<icon file>" through the 44-slot table, a hit starting no
// read; a save whose icon is bad takes the picture of its record (OSDPIC11, member 11 of ICOIMAGE) through the same table.
void BrowserIcons::drawSave(Frame& frame, const SaveItem& item, const PageLayout& layout, int32_t card, const SaveIconReader& reader) {
    const SaveRecord* record = item.record;
    if (!record) return;
    const float scale = appearScale(item);
    const auto picture = [&](int32_t index) {
        const int32_t slot = m_renderer.slots().loadPicture(index, m_counter);
        if (!m_renderer.slots().loaded(slot)) {
            const assets::Ico& ico = m_image->icons[static_cast<size_t>(index)];
            m_renderer.slots().install(slot, m_renderer.slots().entry(slot).path, slotData(ico), m_counter);
            queueTexture(slot, ico);
        }
        drawSlot(frame, slot, item.x, item.y, layout, kIconModeSave, 0, item.index, scale);
    };
    if (record->kind == kSaveKindError && record->picture >= 0 && record->picture < static_cast<int32_t>(m_image->icons.size())) return picture(record->picture);
    if (record->kind != kSaveKindSave || record->iconName.empty()) return;
    std::optional<assets::Ico> parsed;
    std::optional<std::vector<uint8_t>> bytes;
    const std::string path = record->path + "/" + record->iconName;
    const IconLoadResult loaded = m_renderer.slots().load(card, path, 0, m_counter, [&]() -> std::optional<IconSlotData> {
        bytes = reader(record->entry.name, record->iconName);
        if (!bytes || bytes->size() >= kIconReadLimit) return std::nullopt;
        try {
            const std::span<const uint8_t> buffer = m_renderer.slots().receive(*bytes);
            if (!assets::icoHeaderValid(buffer, bytes->size())) return std::nullopt;
            parsed = assets::parseIco(buffer, bytes->size());
        } catch (const std::exception&) {
            return std::nullopt;
        }
        return slotData(*parsed);
    });
    if (loaded.result == IconLoad::Failed) return loaded.pictureSlot >= 0 ? picture(kErrorPicture) : void();
    if (loaded.result == IconLoad::Loaded && parsed) queueTexture(loaded.slot, *parsed);
    drawSlot(frame, loaded.slot, item.x, item.y, layout, kIconModeSave, 0, item.index, scale);
}

}
