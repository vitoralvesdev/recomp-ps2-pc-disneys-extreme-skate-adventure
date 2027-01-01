// Vulkan counterpart of native/original/graphics/gpu/gs_gl.cpp (and of src/platform/macos/metal/gs_gl_metal.mm).
//
// The renderer (gs_hw_backend.cpp) talks to the GPU only through GSGL::Api, a table of OpenGL entry points. Here that
// table is implemented on Vulkan, for the subset the renderer uses. Everything runs on the single GPU worker thread.
//
// Choices:
//  * every image stays in VK_IMAGE_LAYOUT_GENERAL, with full memory barriers between passes and transfers;
//  * the destination pixel (uDest) is an input attachment; glTextureBarrier is the subpass self-dependency;
//  * any other sampling of a texture that is being drawn into reads a copy of the written area;
//  * flat varyings take the first vertex in Vulkan and the last one in OpenGL: indices are rotated.
#include "gs_gl.h"
#include "gs_gl_vulkan.h"
#include "gs_shared_present.h"
#include "vk_shader.h"

#include <vulkan/vulkan.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <map>
#include <memory>
#include <string>
#include <tuple>
#include <vector>

namespace {

using namespace GSGL;

constexpr VkDeviceSize kArenaBytes = 8u * 1024u * 1024u;
constexpr size_t kMaxInFlight = 4;
constexpr size_t kFreeImages = 192;

#define CHECK(call)                                                                                              \
    do {                                                                                                         \
        const VkResult result_ = (call);                                                                         \
        if (result_ != VK_SUCCESS) std::fprintf(stderr, "[gs-vulkan] %s = %d\n", #call, static_cast<int>(result_)); \
    } while (0)

struct Rect {
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    bool empty() const { return x1 <= x0 || y1 <= y0; }
    void add(const Rect& r)
    {
        if (r.empty()) return;
        if (empty()) { *this = r; return; }
        x0 = std::min(x0, r.x0); y0 = std::min(y0, r.y0); x1 = std::max(x1, r.x1); y1 = std::max(y1, r.y1);
    }
};

struct Image {
    VkImage image = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    VkImageView view = VK_NULL_HANDLE;
    VkFormat format = VK_FORMAT_UNDEFINED;
    int w = 0, h = 0;
    bool target = false; // usable as an attachment
};

struct HostBuffer {
    VkBuffer buffer = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    uint8_t* data = nullptr;
    VkDeviceSize size = 0;
    bool coherent = true; // otherwise the CPU cache is invalidated before reading
};

struct Texture {
    Image image;
    Image snapshot; // copy sampled instead of the image while it is an attachment, or for depth
    Rect stale;     // written since the last copy
    HostBuffer staging; // depth goes to its colour copy through this
    uint64_t usedIn = 0;
    GLint minFilter = 0x2601, magFilter = 0x2601, wrapS = 0x2901, wrapT = 0x2901;
};

struct Buffer {
    std::vector<uint8_t> bytes; // contents written by the CPU
    HostBuffer pack;            // pixel pack buffer, written by the GPU
};

struct FramebufferName { GLuint color = 0, depth = 0; };
struct Attribute { bool enabled = false; GLint size = 0; size_t offset = 0; GLsizei stride = 0; GLuint buffer = 0; };
struct VertexArray { std::array<Attribute, 8> attributes; };

struct Program {
    GLuint vertex = 0, fragment = 0;
    DisneyVk::Stage vs, fs;
    VkShaderModule vsModule = VK_NULL_HANDLE, fsModule = VK_NULL_HANDLE;
    VkShaderModule factorModule = VK_NULL_HANDLE; // fragment stage for the colour pass without dual source blending
    std::array<VkDescriptorSetLayout, 2> sets{};
    VkPipelineLayout layout = VK_NULL_HANDLE;
    std::vector<std::string> names; // uniform location = index
    std::vector<std::array<uint32_t, 4>> values;
    std::map<std::tuple<uint64_t, uint64_t>, VkPipeline> pipelines;
    std::array<std::vector<int>, 2> memberLocations, samplerLocations;
    bool linked = false;
    std::string log;
};

// One submission: uploads to textures it has not touched yet run ahead of the drawing, so they do not split passes.
struct Batch {
    VkCommandBuffer upload = VK_NULL_HANDLE, main = VK_NULL_HANDLE;
    VkFence fence = VK_NULL_HANDLE;
    std::vector<VkDescriptorPool> pools;
    size_t pool = 0;
    uint64_t serial = 0;
    bool hasUpload = false, hasMain = false;
};

struct Arena { HostBuffer buffer; uint64_t serial = 0; };

struct State {
    VkInstance instance = VK_NULL_HANDLE;
    VkPhysicalDevice physical = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    VkQueue queue = VK_NULL_HANDLE;
    VkCommandPool commands = VK_NULL_HANDLE;
    VkPhysicalDeviceMemoryProperties memory{};
    VkPhysicalDeviceProperties properties{};
    bool dualSource = false;
    bool factorPass = false; // drawing the colour half of a blend that needs the second output

    std::unique_ptr<Batch> open;
    std::deque<std::unique_ptr<Batch>> flying;
    std::vector<std::unique_ptr<Batch>> spare;
    uint64_t serial = 1, completed = 0;

    VkFramebuffer renderTarget = VK_NULL_HANDLE; // of the open render pass
    Arena arena;
    VkDeviceSize arenaUsed = 0;
    std::vector<Arena> retired;
    std::vector<std::pair<uint64_t, Image>> deadImages;
    std::vector<std::pair<uint64_t, HostBuffer>> deadBuffers;
    std::vector<std::pair<uint64_t, VkFramebuffer>> deadFramebuffers;
    // Images the GPU is done with, handed out again: allocating memory in the middle of a level stalls it.
    std::vector<Image> freeImages;
    HostBuffer readStaging; // synchronous reads
    // Pipelines compiled in earlier sessions, so that new effects do not stutter every time the game is opened.
    VkPipelineCache pipelineCache = VK_NULL_HANDLE;
    bool pipelineCacheDirty = false;
    std::chrono::steady_clock::time_point pipelineCacheSaved{};

    std::map<std::pair<VkFormat, bool>, VkRenderPass> passes;
    std::map<std::pair<VkImageView, VkImageView>, VkFramebuffer> targets;
    std::map<uint32_t, VkSampler> samplers;

    HostBuffer indices; // 2,0,1, 5,3,4, ...
    size_t indexCount = 0;

    GLuint next = 1;
    std::map<GLuint, Texture> textures;
    std::map<GLuint, Buffer> buffers;
    std::map<GLuint, FramebufferName> framebuffers;
    std::map<GLuint, VertexArray> arrays;
    std::map<GLuint, std::string> shaders;
    std::map<GLuint, Program> programs;
    Texture dummyFloat, dummyUint;
    GLuint clearProgram = 0;

    GLuint arrayBuffer = 0, packBuffer = 0, framebuffer = 0, vertexArray = 0, program = 0, unit = 0;
    std::array<GLuint, 16> units{};
    bool blend = false, depthTest = false, scissorTest = false, depthMask = true;
    uint32_t colorMask = 0xF;
    GLenum depthFunc = 0x201, equation = 0x8006, srcColor = 1, dstColor = 0, srcAlpha = 1, dstAlpha = 0, alphaEquation = 0x8006;
    std::array<float, 4> blendColor{}, clearColor{};
    double clearDepth = 1.0;
    Rect viewport, scissor;
    GLint unpackAlignment = 4;
    std::vector<uint8_t> uniformScratch;
};

State* s = nullptr;

// ---- memory -------------------------------------------------------------------------------------------------

uint32_t memoryType(uint32_t bits, VkMemoryPropertyFlags wanted, VkMemoryPropertyFlags required)
{
    for (const VkMemoryPropertyFlags flags : {wanted, required})
        for (uint32_t i = 0; i < s->memory.memoryTypeCount; ++i)
            if ((bits & (1u << i)) && (s->memory.memoryTypes[i].propertyFlags & flags) == flags) return i;
    return 0;
}

HostBuffer makeBuffer(VkDeviceSize size, bool readback)
{
    HostBuffer b;
    b.size = std::max<VkDeviceSize>(size, 16);
    VkBufferCreateInfo info{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    info.size = b.size;
    info.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT |
                 VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT;
    CHECK(vkCreateBuffer(s->device, &info, nullptr, &b.buffer));
    VkMemoryRequirements needs;
    vkGetBufferMemoryRequirements(s->device, b.buffer, &needs);
    const VkMemoryPropertyFlags visible = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT;
    const VkMemoryPropertyFlags coherent = visible | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    const VkMemoryPropertyFlags cached = visible | VK_MEMORY_PROPERTY_HOST_CACHED_BIT;
    VkMemoryAllocateInfo allocation{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    allocation.allocationSize = needs.size;
    // The CPU reads back through the cache; uncached memory would make every readback slow. Some mobile GPUs only
    // offer cached memory that is not coherent.
    uint32_t type = memoryType(needs.memoryTypeBits, coherent, coherent);
    if (readback)
        for (const VkMemoryPropertyFlags flags : {cached | coherent, cached}) {
            bool found = false;
            for (uint32_t i = 0; i < s->memory.memoryTypeCount && !found; ++i)
                if ((needs.memoryTypeBits & (1u << i)) && (s->memory.memoryTypes[i].propertyFlags & flags) == flags) {
                    type = i;
                    found = true;
                }
            if (found) break;
        }
    allocation.memoryTypeIndex = type;
    b.coherent = (s->memory.memoryTypes[type].propertyFlags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) != 0;
    CHECK(vkAllocateMemory(s->device, &allocation, nullptr, &b.memory));
    CHECK(vkBindBufferMemory(s->device, b.buffer, b.memory, 0));
    CHECK(vkMapMemory(s->device, b.memory, 0, VK_WHOLE_SIZE, 0, reinterpret_cast<void**>(&b.data)));
    return b;
}

void destroy(HostBuffer& b)
{
    if (b.buffer) vkDestroyBuffer(s->device, b.buffer, nullptr);
    if (b.memory) vkFreeMemory(s->device, b.memory, nullptr);
    b = {};
}

void destroy(Image& i)
{
    if (i.view) vkDestroyImageView(s->device, i.view, nullptr);
    if (i.image) vkDestroyImage(s->device, i.image, nullptr);
    if (i.memory) vkFreeMemory(s->device, i.memory, nullptr);
    i = {};
}

// Before the CPU reads what the GPU wrote.
void invalidate(const HostBuffer& b)
{
    if (b.coherent || !b.memory) return;
    VkMappedMemoryRange range{VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE};
    range.memory = b.memory;
    range.size = VK_WHOLE_SIZE;
    CHECK(vkInvalidateMappedMemoryRanges(s->device, 1, &range));
}

bool isDepth(VkFormat f) { return f == VK_FORMAT_D32_SFLOAT; }
VkImageAspectFlags aspectOf(VkFormat f) { return isDepth(f) ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT; }
size_t bytesPerPixel(VkFormat f) { return f == VK_FORMAT_R8_UNORM ? 1 : f == VK_FORMAT_R16_UINT ? 2 : 4; }

// ---- submissions --------------------------------------------------------------------------------------------

void barrier(VkCommandBuffer buffer)
{
    VkMemoryBarrier memory{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
    memory.srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT;
    memory.dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT | VK_ACCESS_HOST_READ_BIT;
    // Vertex stages are left out: the GPU writes no vertex, index or uniform data, so a tile based GPU may sort the
    // next pass's triangles while it still shades the previous one.
    const VkPipelineStageFlags work = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT |
                                      VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT |
                                      VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT;
    vkCmdPipelineBarrier(buffer, work, work | VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &memory, 0, nullptr, 0, nullptr);
}

// Keeps a finished image for the next request of the same kind.
void recycle(Image& image)
{
    if (s->freeImages.size() >= kFreeImages) {
        destroy(s->freeImages.front());
        s->freeImages.erase(s->freeImages.begin());
    }
    s->freeImages.push_back(image);
    image = {};
}

void collect()
{
    while (!s->flying.empty() && vkGetFenceStatus(s->device, s->flying.front()->fence) == VK_SUCCESS) {
        s->completed = s->flying.front()->serial;
        s->spare.push_back(std::move(s->flying.front()));
        s->flying.pop_front();
    }
    const auto release = [](auto& list, auto&& free) {
        list.erase(std::remove_if(list.begin(), list.end(), [&](auto& item) {
            if (item.first > s->completed) return false;
            free(item.second);
            return true;
        }), list.end());
    };
    release(s->deadFramebuffers, [](VkFramebuffer f) { vkDestroyFramebuffer(s->device, f, nullptr); });
    release(s->deadImages, [](Image& i) { recycle(i); });
    release(s->deadBuffers, [](HostBuffer& b) { destroy(b); });
}

Batch& batch()
{
    if (s->open) return *s->open;
    collect();
    while (s->flying.size() >= kMaxInFlight) {
        vkWaitForFences(s->device, 1, &s->flying.front()->fence, VK_TRUE, UINT64_MAX);
        collect();
    }
    std::unique_ptr<Batch> b;
    if (!s->spare.empty()) {
        b = std::move(s->spare.back());
        s->spare.pop_back();
        vkResetFences(s->device, 1, &b->fence);
        for (VkDescriptorPool pool : b->pools) vkResetDescriptorPool(s->device, pool, 0);
    } else {
        b = std::make_unique<Batch>();
        VkCommandBufferAllocateInfo info{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        info.commandPool = s->commands;
        info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        info.commandBufferCount = 1;
        CHECK(vkAllocateCommandBuffers(s->device, &info, &b->upload));
        CHECK(vkAllocateCommandBuffers(s->device, &info, &b->main));
        VkFenceCreateInfo fence{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        CHECK(vkCreateFence(s->device, &fence, nullptr, &b->fence));
    }
    b->pool = 0;
    b->hasUpload = b->hasMain = false;
    b->serial = s->serial;
    s->open = std::move(b);
    return *s->open;
}

VkCommandBuffer begin(VkCommandBuffer buffer, bool& started)
{
    if (!started) {
        VkCommandBufferBeginInfo info{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        CHECK(vkBeginCommandBuffer(buffer, &info));
        started = true;
    }
    return buffer;
}

VkCommandBuffer uploadCommands() { Batch& b = batch(); return begin(b.upload, b.hasUpload); }
VkCommandBuffer mainCommands() { Batch& b = batch(); return begin(b.main, b.hasMain); }

void endRender()
{
    if (!s->renderTarget) return;
    vkCmdEndRenderPass(s->open->main);
    barrier(s->open->main);
    s->renderTarget = VK_NULL_HANDLE;
}

void savePipelineCache()
{
    const auto now = std::chrono::steady_clock::now();
    if (!s->pipelineCacheDirty || now - s->pipelineCacheSaved < std::chrono::seconds(15)) return;
    s->pipelineCacheDirty = false;
    s->pipelineCacheSaved = now;
    size_t size = 0;
    if (vkGetPipelineCacheData(s->device, s->pipelineCache, &size, nullptr) != VK_SUCCESS || !size) return;
    std::vector<uint8_t> data(size);
    if (vkGetPipelineCacheData(s->device, s->pipelineCache, &size, data.data()) != VK_SUCCESS) return;
    if (FILE* file = std::fopen("pipeline.cache.tmp", "wb")) {
        const bool written = std::fwrite(data.data(), 1, size, file) == size;
        if (std::fclose(file) == 0 && written) std::rename("pipeline.cache.tmp", "pipeline.cache");
    }
}

void commit()
{
    if (!s->open) return;
    endRender();
    Batch& b = *s->open;
    if (!b.hasUpload && !b.hasMain) return;
    VkCommandBuffer list[2];
    uint32_t count = 0;
    if (b.hasUpload) { CHECK(vkEndCommandBuffer(b.upload)); list[count++] = b.upload; }
    if (b.hasMain) { CHECK(vkEndCommandBuffer(b.main)); list[count++] = b.main; }
    VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    submit.commandBufferCount = count;
    submit.pCommandBuffers = list;
    CHECK(vkQueueSubmit(s->queue, 1, &submit, b.fence));
    ++s->serial;
    s->flying.push_back(std::move(s->open));
    savePipelineCache();
}

void waitSerial(uint64_t serial)
{
    for (const auto& b : s->flying)
        if (b->serial >= serial) {
            vkWaitForFences(s->device, 1, &b->fence, VK_TRUE, UINT64_MAX);
            break;
        }
    collect();
}

// Transient data the GPU reads once (vertices, uniforms, uploads).
std::pair<VkBuffer, VkDeviceSize> transient(const void* data, VkDeviceSize size)
{
    batch(); // the chunk is tied to the open submission
    const VkDeviceSize align = std::max<VkDeviceSize>(s->properties.limits.minUniformBufferOffsetAlignment, 16);
    VkDeviceSize at = (s->arenaUsed + align - 1) / align * align;
    // The descriptor covers a fixed range past the offset, so a margin stays free at the end.
    if (!s->arena.buffer.buffer || at + size + 4096 > s->arena.buffer.size) {
        if (s->arena.buffer.buffer) { s->arena.serial = s->serial; s->retired.push_back(s->arena); }
        s->arena = {};
        for (auto chunk = s->retired.begin(); chunk != s->retired.end(); ++chunk) {
            if (chunk->serial > s->completed || chunk->buffer.size < size + 4096) continue;
            s->arena = *chunk;
            s->retired.erase(chunk);
            break;
        }
        if (!s->arena.buffer.buffer) s->arena.buffer = makeBuffer(std::max(size + 4096, kArenaBytes), false);
        at = 0;
    }
    if (size) std::memcpy(s->arena.buffer.data + at, data, static_cast<size_t>(size));
    s->arenaUsed = at + size;
    return {s->arena.buffer.buffer, at};
}

// ---- images -------------------------------------------------------------------------------------------------

// New and recycled images are not used by anything recorded yet, so they are prepared ahead: GENERAL layout, all zero.
void clearImage(const Image& image, VkImageLayout from)
{
    const VkCommandBuffer cmd = uploadCommands();
    const VkImageSubresourceRange range{aspectOf(image.format), 0, 1, 0, 1};
    VkImageMemoryBarrier layout{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    layout.oldLayout = from;
    layout.newLayout = VK_IMAGE_LAYOUT_GENERAL;
    layout.srcQueueFamilyIndex = layout.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    layout.image = image.image;
    layout.subresourceRange = range;
    layout.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0,
                         nullptr, 1, &layout);
    if (isDepth(image.format)) {
        const VkClearDepthStencilValue zero{0.0f, 0};
        vkCmdClearDepthStencilImage(cmd, image.image, VK_IMAGE_LAYOUT_GENERAL, &zero, 1, &range);
    } else {
        const VkClearColorValue zero{};
        vkCmdClearColorImage(cmd, image.image, VK_IMAGE_LAYOUT_GENERAL, &zero, 1, &range);
    }
    barrier(cmd);
}

Image makeImage(VkFormat format, int w, int h, bool target)
{
    Image out;
    out.format = format;
    out.w = w;
    out.h = h;
    out.target = target;
    for (size_t i = s->freeImages.size(); i-- > 0;) {
        const Image& spare = s->freeImages[i];
        if (spare.format != format || spare.w != w || spare.h != h || spare.target != target) continue;
        out = spare;
        s->freeImages.erase(s->freeImages.begin() + static_cast<ptrdiff_t>(i));
        clearImage(out, VK_IMAGE_LAYOUT_GENERAL);
        return out;
    }
    VkImageCreateInfo info{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    info.imageType = VK_IMAGE_TYPE_2D;
    info.format = format;
    info.extent = {static_cast<uint32_t>(w), static_cast<uint32_t>(h), 1};
    info.mipLevels = info.arrayLayers = 1;
    info.samples = VK_SAMPLE_COUNT_1_BIT;
    info.tiling = VK_IMAGE_TILING_OPTIMAL;
    info.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    if (target)
        info.usage |= isDepth(format) ? VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT
                                      : VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_INPUT_ATTACHMENT_BIT;
    CHECK(vkCreateImage(s->device, &info, nullptr, &out.image));
    VkMemoryRequirements needs;
    vkGetImageMemoryRequirements(s->device, out.image, &needs);
    VkMemoryAllocateInfo allocation{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    allocation.allocationSize = needs.size;
    allocation.memoryTypeIndex = memoryType(needs.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0);
    CHECK(vkAllocateMemory(s->device, &allocation, nullptr, &out.memory));
    CHECK(vkBindImageMemory(s->device, out.image, out.memory, 0));
    VkImageViewCreateInfo view{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    view.image = out.image;
    view.viewType = VK_IMAGE_VIEW_TYPE_2D;
    view.format = format;
    view.subresourceRange = {aspectOf(format), 0, 1, 0, 1};
    CHECK(vkCreateImageView(s->device, &view, nullptr, &out.view));

    clearImage(out, VK_IMAGE_LAYOUT_UNDEFINED);
    return out;
}

Rect whole(const Image& i) { return {0, 0, i.w, i.h}; }
Rect clip(const Rect& r, const Image& i)
{
    return {std::max(r.x0, 0), std::max(r.y0, 0), std::min(r.x1, i.w), std::min(r.y1, i.h)};
}

VkBufferImageCopy region(const Image& image, const Rect& r, VkDeviceSize offset, int rowTexels)
{
    VkBufferImageCopy c{};
    c.bufferOffset = offset;
    c.bufferRowLength = static_cast<uint32_t>(rowTexels);
    c.imageSubresource = {aspectOf(image.format), 0, 0, 1};
    c.imageOffset = {r.x0, r.y0, 0};
    c.imageExtent = {static_cast<uint32_t>(r.x1 - r.x0), static_cast<uint32_t>(r.y1 - r.y0), 1};
    return c;
}

// The copy of `t` that a draw may sample, brought up to date.
const Image& snapshotOf(Texture& t)
{
    const bool depth = isDepth(t.image.format);
    if (!t.snapshot.image) {
        t.snapshot = makeImage(depth ? VK_FORMAT_R32_SFLOAT : t.image.format, t.image.w, t.image.h, false);
        t.stale = whole(t.image);
    }
    t.usedIn = s->serial;
    const Rect r = clip(t.stale, t.image);
    if (!r.empty()) {
        endRender();
        const VkCommandBuffer cmd = mainCommands();
        if (depth) { // a depth image cannot be copied into a colour one directly
            const int w = r.x1 - r.x0, h = r.y1 - r.y0;
            if (!t.staging.buffer) t.staging = makeBuffer(static_cast<VkDeviceSize>(t.image.w) * t.image.h * 4, false);
            const HostBuffer& staging = t.staging;
            const VkBufferImageCopy out = region(t.image, r, 0, w), in = region(t.snapshot, r, 0, w);
            vkCmdCopyImageToBuffer(cmd, t.image.image, VK_IMAGE_LAYOUT_GENERAL, staging.buffer, 1, &out);
            barrier(cmd);
            vkCmdCopyBufferToImage(cmd, staging.buffer, t.snapshot.image, VK_IMAGE_LAYOUT_GENERAL, 1, &in);
        } else {
            VkImageCopy copy{};
            copy.srcSubresource = copy.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
            copy.srcOffset = copy.dstOffset = {r.x0, r.y0, 0};
            copy.extent = {static_cast<uint32_t>(r.x1 - r.x0), static_cast<uint32_t>(r.y1 - r.y0), 1};
            vkCmdCopyImage(cmd, t.image.image, VK_IMAGE_LAYOUT_GENERAL, t.snapshot.image, VK_IMAGE_LAYOUT_GENERAL, 1, &copy);
        }
        barrier(cmd);
        t.stale = {};
    }
    return t.snapshot;
}

VkSampler samplerFor(const Texture* t, bool nearest)
{
    const GLint minF = t && !nearest ? t->minFilter : 0x2600, magF = t && !nearest ? t->magFilter : 0x2600;
    const GLint wrapS = t ? t->wrapS : 0x812F, wrapT = t ? t->wrapT : 0x812F;
    const uint32_t key = (minF == 0x2601) | (magF == 0x2601) << 1 | (wrapS == 0x2901) << 2 | (wrapT == 0x2901) << 3;
    VkSampler& sampler = s->samplers[key];
    if (!sampler) {
        VkSamplerCreateInfo info{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
        info.minFilter = (key & 1) ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
        info.magFilter = (key & 2) ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
        info.addressModeU = (key & 4) ? VK_SAMPLER_ADDRESS_MODE_REPEAT : VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        info.addressModeV = (key & 8) ? VK_SAMPLER_ADDRESS_MODE_REPEAT : VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        info.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        CHECK(vkCreateSampler(s->device, &info, nullptr, &sampler));
    }
    return sampler;
}

// ---- passes and pipelines -----------------------------------------------------------------------------------

VkRenderPass passFor(VkFormat color, bool depth)
{
    VkRenderPass& pass = s->passes[{color, depth}];
    if (pass) return pass;
    VkAttachmentDescription attachments[2]{};
    for (auto& a : attachments) {
        a.samples = VK_SAMPLE_COUNT_1_BIT;
        a.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
        a.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        a.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        a.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        a.initialLayout = a.finalLayout = VK_IMAGE_LAYOUT_GENERAL;
    }
    attachments[0].format = color;
    attachments[1].format = VK_FORMAT_D32_SFLOAT;
    const VkAttachmentReference colorRef{0, VK_IMAGE_LAYOUT_GENERAL}, depthRef{1, VK_IMAGE_LAYOUT_GENERAL};
    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &colorRef;
    subpass.inputAttachmentCount = 1;
    subpass.pInputAttachments = &colorRef;
    if (depth) subpass.pDepthStencilAttachment = &depthRef;
    VkSubpassDependency self{};
    self.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    self.dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    self.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    self.dstAccessMask = VK_ACCESS_INPUT_ATTACHMENT_READ_BIT;
    self.dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT;
    VkRenderPassCreateInfo info{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    info.attachmentCount = depth ? 2 : 1;
    info.pAttachments = attachments;
    info.subpassCount = 1;
    info.pSubpasses = &subpass;
    info.dependencyCount = 1;
    info.pDependencies = &self;
    CHECK(vkCreateRenderPass(s->device, &info, nullptr, &pass));
    return pass;
}

// Render pass for the bound framebuffer.
bool beginRender(Texture& color, Texture* depth)
{
    color.usedIn = s->serial;
    if (depth) depth->usedIn = s->serial;
    const std::pair<VkImageView, VkImageView> key{color.image.view, depth ? depth->image.view : VK_NULL_HANDLE};
    const uint32_t w = static_cast<uint32_t>(depth ? std::min(color.image.w, depth->image.w) : color.image.w);
    const uint32_t h = static_cast<uint32_t>(depth ? std::min(color.image.h, depth->image.h) : color.image.h);
    VkFramebuffer& target = s->targets[key];
    const VkRenderPass pass = passFor(color.image.format, depth != nullptr);
    if (!target) {
        const VkImageView views[2] = {key.first, key.second};
        VkFramebufferCreateInfo info{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
        info.renderPass = pass;
        info.attachmentCount = depth ? 2 : 1;
        info.pAttachments = views;
        info.width = w;
        info.height = h;
        info.layers = 1;
        CHECK(vkCreateFramebuffer(s->device, &info, nullptr, &target));
    }
    if (s->renderTarget == target) return true;
    endRender();
    const VkCommandBuffer cmd = mainCommands();
    VkRenderPassBeginInfo begin{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    begin.renderPass = pass;
    begin.framebuffer = target;
    begin.renderArea.extent = {w, h};
    vkCmdBeginRenderPass(cmd, &begin, VK_SUBPASS_CONTENTS_INLINE);
    s->renderTarget = target;
    return true;
}

VkBlendFactor blendFactor(GLenum f)
{
    switch (f) {
    case 0: return VK_BLEND_FACTOR_ZERO;
    case 0x0302: return VK_BLEND_FACTOR_SRC_ALPHA;
    case 0x0303: return VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    case 0x8001: return VK_BLEND_FACTOR_CONSTANT_COLOR;
    case 0x8002: return VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_COLOR;
    case 0x8589: return s->factorPass ? VK_BLEND_FACTOR_SRC_ALPHA : VK_BLEND_FACTOR_SRC1_ALPHA;
    case 0x88FB: return s->factorPass ? VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA : VK_BLEND_FACTOR_ONE_MINUS_SRC1_ALPHA;
    default: return VK_BLEND_FACTOR_ONE;
    }
}
VkBlendOp blendOperation(GLenum e) { return e == 0x800B ? VK_BLEND_OP_REVERSE_SUBTRACT : VK_BLEND_OP_ADD; }
VkCompareOp compareOp(GLenum f)
{
    switch (f) {
    case 0x200: return VK_COMPARE_OP_NEVER;
    case 0x201: return VK_COMPARE_OP_LESS;
    case 0x203: return VK_COMPARE_OP_LESS_OR_EQUAL;
    case 0x204: return VK_COMPARE_OP_GREATER;
    case 0x206: return VK_COMPARE_OP_GREATER_OR_EQUAL;
    default: return VK_COMPARE_OP_ALWAYS;
    }
}

VkPipeline pipelineFor(Program& p, const VertexArray& va, VkFormat color, bool hasDepth)
{
    uint64_t layout = 0;
    for (size_t i = 0; i < va.attributes.size(); ++i) {
        const Attribute& a = va.attributes[i];
        if (a.enabled) layout = layout * 1099511628211ull + (i + 1) * 1000003ull + a.size * 31ull + a.offset * 131ull + a.stride;
    }
    const bool depthOn = hasDepth && s->depthTest;
    uint64_t state = static_cast<uint64_t>(color) | static_cast<uint64_t>(hasDepth) << 16 |
                     static_cast<uint64_t>(s->colorMask) << 17 | static_cast<uint64_t>(s->blend) << 21 |
                     static_cast<uint64_t>(s->factorPass) << 60;
    if (s->blend)
        state |= static_cast<uint64_t>(blendFactor(s->srcColor)) << 22 | static_cast<uint64_t>(blendFactor(s->dstColor)) << 27 |
                 static_cast<uint64_t>(blendFactor(s->srcAlpha)) << 32 | static_cast<uint64_t>(blendFactor(s->dstAlpha)) << 37 |
                 static_cast<uint64_t>(blendOperation(s->equation)) << 42 |
                 static_cast<uint64_t>(blendOperation(s->alphaEquation)) << 45;
    if (depthOn)
        state |= 1ull << 48 | static_cast<uint64_t>(s->depthMask) << 49 | static_cast<uint64_t>(compareOp(s->depthFunc)) << 50;
    VkPipeline& pipeline = p.pipelines[{layout, state}];
    if (pipeline) return pipeline;

    VkPipelineShaderStageCreateInfo stages[2]{};
    stages[0] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_VERTEX_BIT, p.vsModule, "main", nullptr};
    stages[1] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_FRAGMENT_BIT, s->factorPass ? p.factorModule : p.fsModule, "main", nullptr};
    std::vector<VkVertexInputAttributeDescription> attributes;
    VkVertexInputBindingDescription binding{0, 0, VK_VERTEX_INPUT_RATE_VERTEX};
    static const VkFormat formats[] = {VK_FORMAT_R32_SFLOAT, VK_FORMAT_R32G32_SFLOAT, VK_FORMAT_R32G32B32_SFLOAT,
                                       VK_FORMAT_R32G32B32A32_SFLOAT};
    for (size_t i = 0; i < va.attributes.size(); ++i) {
        const Attribute& a = va.attributes[i];
        if (!a.enabled) continue;
        attributes.push_back({static_cast<uint32_t>(i), 0, formats[std::clamp(a.size, 1, 4) - 1],
                              static_cast<uint32_t>(a.offset)});
        binding.stride = static_cast<uint32_t>(a.stride);
    }
    VkPipelineVertexInputStateCreateInfo input{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    if (!attributes.empty()) {
        input.vertexBindingDescriptionCount = 1;
        input.pVertexBindingDescriptions = &binding;
        input.vertexAttributeDescriptionCount = static_cast<uint32_t>(attributes.size());
        input.pVertexAttributeDescriptions = attributes.data();
    }
    VkPipelineInputAssemblyStateCreateInfo assembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo viewport{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    viewport.viewportCount = viewport.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    raster.polygonMode = VK_POLYGON_MODE_FILL;
    raster.cullMode = VK_CULL_MODE_NONE;
    raster.lineWidth = 1.0f;
    VkPipelineMultisampleStateCreateInfo samples{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    samples.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo depth{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    depth.depthTestEnable = depthOn;
    depth.depthWriteEnable = depthOn && s->depthMask; // as in OpenGL, depth is only written while the test is on
    depth.depthCompareOp = compareOp(s->depthFunc);
    VkPipelineColorBlendAttachmentState blend{};
    blend.colorWriteMask = s->colorMask; // same bit order
    blend.blendEnable = s->blend;
    blend.srcColorBlendFactor = blendFactor(s->srcColor);
    blend.dstColorBlendFactor = blendFactor(s->dstColor);
    blend.srcAlphaBlendFactor = blendFactor(s->srcAlpha);
    blend.dstAlphaBlendFactor = blendFactor(s->dstAlpha);
    blend.colorBlendOp = blendOperation(s->equation);
    blend.alphaBlendOp = blendOperation(s->alphaEquation);
    VkPipelineColorBlendStateCreateInfo blending{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    blending.attachmentCount = 1;
    blending.pAttachments = &blend;
    const VkDynamicState dynamic[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_BLEND_CONSTANTS};
    VkPipelineDynamicStateCreateInfo dynamics{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    dynamics.dynamicStateCount = 3;
    dynamics.pDynamicStates = dynamic;
    VkGraphicsPipelineCreateInfo info{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    info.stageCount = 2;
    info.pStages = stages;
    info.pVertexInputState = &input;
    info.pInputAssemblyState = &assembly;
    info.pViewportState = &viewport;
    info.pRasterizationState = &raster;
    info.pMultisampleState = &samples;
    info.pDepthStencilState = &depth;
    info.pColorBlendState = &blending;
    info.pDynamicState = &dynamics;
    info.layout = p.layout;
    info.renderPass = passFor(color, hasDepth);
    CHECK(vkCreateGraphicsPipelines(s->device, s->pipelineCache, 1, &info, nullptr, &pipeline));
    s->pipelineCacheDirty = true;
    return pipeline;
}

VkDescriptorSet allocateSet(VkDescriptorSetLayout layout)
{
    Batch& b = batch();
    for (;;) {
        if (b.pool == b.pools.size()) {
            const VkDescriptorPoolSize sizes[] = {{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 1024},
                                                  {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 8192},
                                                  {VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT, 1024}};
            VkDescriptorPoolCreateInfo info{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
            info.maxSets = 1024;
            info.poolSizeCount = 3;
            info.pPoolSizes = sizes;
            VkDescriptorPool pool = VK_NULL_HANDLE;
            CHECK(vkCreateDescriptorPool(s->device, &info, nullptr, &pool));
            b.pools.push_back(pool);
        }
        VkDescriptorSetAllocateInfo info{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        info.descriptorPool = b.pools[b.pool];
        info.descriptorSetCount = 1;
        info.pSetLayouts = &layout;
        VkDescriptorSet set = VK_NULL_HANDLE;
        if (vkAllocateDescriptorSets(s->device, &info, &set) == VK_SUCCESS) return set;
        ++b.pool; // full
    }
}

struct Bound { const DisneyVk::Sampler* sampler; VkImageView view; VkSampler state; };

void bindStage(Program& p, int side, const std::vector<Bound>& textures, VkImageView destination)
{
    const DisneyVk::Stage& stage = side == 0 ? p.vs : p.fs;
    std::pair<VkBuffer, VkDeviceSize> uniforms{};
    if (stage.uniformSize) {
        std::vector<uint8_t>& data = s->uniformScratch;
        data.assign((stage.uniformSize + 15u) & ~15u, 0);
        for (size_t i = 0; i < stage.uniforms.size(); ++i) {
            const DisneyVk::UniformMember& m = stage.uniforms[i];
            const int location = p.memberLocations[side][i];
            if (location >= 0)
                std::memcpy(data.data() + m.offset, p.values[location].data(), std::min<size_t>(m.size, 16u));
        }
        uniforms = transient(data.data(), data.size());
    }
    const VkDescriptorSet set = allocateSet(p.sets[side]);
    std::vector<VkWriteDescriptorSet> writes;
    std::vector<VkDescriptorImageInfo> images;
    images.reserve(textures.size() + 1);
    VkDescriptorBufferInfo buffer{uniforms.first, 0, (stage.uniformSize + 15u) & ~15u};
    const auto write = [&](uint32_t binding, VkDescriptorType type) -> VkWriteDescriptorSet& {
        VkWriteDescriptorSet w{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        w.dstSet = set;
        w.dstBinding = binding;
        w.descriptorCount = 1;
        w.descriptorType = type;
        writes.push_back(w);
        return writes.back();
    };
    if (stage.uniformSize) write(stage.uniformBinding, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC).pBufferInfo = &buffer;
    for (const Bound& t : textures) {
        images.push_back({t.state, t.view, VK_IMAGE_LAYOUT_GENERAL});
        write(t.sampler->binding, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER).pImageInfo = &images.back();
    }
    if (stage.destinationBinding >= 0) {
        images.push_back({VK_NULL_HANDLE, destination, VK_IMAGE_LAYOUT_GENERAL});
        write(static_cast<uint32_t>(stage.destinationBinding), VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT).pImageInfo = &images.back();
    }
    if (!writes.empty())
        vkUpdateDescriptorSets(s->device, static_cast<uint32_t>(writes.size()), writes.data(), 0, nullptr);
    const uint32_t offset = static_cast<uint32_t>(uniforms.second);
    vkCmdBindDescriptorSets(s->open->main, VK_PIPELINE_BIND_POINT_GRAPHICS, p.layout, side, 1, &set,
                            stage.uniformSize ? 1 : 0, &offset);
}

// ---- the OpenGL entry points --------------------------------------------------------------------------------

void genNames(GLsizei n, GLuint* out) { for (GLsizei i = 0; i < n; ++i) out[i] = s->next++; }

void bindBuffer(GLenum target, GLuint name)
{
    if (target == 0x88EB) s->packBuffer = name;
    else if (target == 0x8892) s->arrayBuffer = name;
}
GLuint boundBuffer(GLenum target) { return target == 0x88EB ? s->packBuffer : s->arrayBuffer; }

void bufferData(GLenum target, GLsizeiptr size, const void* data, GLenum)
{
    Buffer& b = s->buffers[boundBuffer(target)];
    if (target == 0x88EB) {
        if (b.pack.buffer) s->deadBuffers.push_back({s->serial, b.pack});
        b.pack = makeBuffer(static_cast<VkDeviceSize>(size), true);
        return;
    }
    b.bytes.resize(static_cast<size_t>(size));
    if (data) std::memcpy(b.bytes.data(), data, static_cast<size_t>(size));
}
void bufferSubData(GLenum target, GLintptr offset, GLsizeiptr size, const void* data)
{
    Buffer& b = s->buffers[boundBuffer(target)];
    if (static_cast<size_t>(offset + size) <= b.bytes.size())
        std::memcpy(b.bytes.data() + offset, data, static_cast<size_t>(size));
}
void* mapBufferRange(GLenum target, GLintptr offset, GLsizeiptr, GLbitfield)
{
    Buffer& b = s->buffers[boundBuffer(target)];
    invalidate(b.pack);
    return b.pack.data ? b.pack.data + offset : nullptr;
}
GLboolean unmapBuffer(GLenum) { return 1; }
void deleteBuffers(GLsizei n, const GLuint* names)
{
    for (GLsizei i = 0; i < n; ++i) {
        const auto found = s->buffers.find(names[i]);
        if (found == s->buffers.end()) continue;
        if (found->second.pack.buffer) s->deadBuffers.push_back({s->serial, found->second.pack});
        s->buffers.erase(found);
    }
}

void bindTexture(GLenum, GLuint name) { s->units[s->unit] = name; }
void activeTexture(GLenum unit) { s->unit = (unit - 0x84C0) & 15u; }

// Images are destroyed only after the GPU has passed the submission that may still use them.
void retire(Texture& t)
{
    if (t.staging.buffer) {
        s->deadBuffers.push_back({s->serial, t.staging});
        t.staging = {};
    }
    for (Image* image : {&t.image, &t.snapshot}) {
        if (!image->image) continue;
        for (auto it = s->targets.begin(); it != s->targets.end();) {
            if (it->first.first == image->view || it->first.second == image->view) {
                if (it->second == s->renderTarget) endRender();
                s->deadFramebuffers.push_back({s->serial, it->second});
                it = s->targets.erase(it);
            } else ++it;
        }
        s->deadImages.push_back({s->serial, *image});
        *image = {};
    }
}

void deleteTextures(GLsizei n, const GLuint* names)
{
    for (GLsizei i = 0; i < n; ++i) {
        const auto found = s->textures.find(names[i]);
        if (found != s->textures.end()) {
            batch(); // the serial that frees them must be submitted
            uploadCommands();
            retire(found->second);
            s->textures.erase(found);
        }
        for (GLuint& bound : s->units)
            if (bound == names[i]) bound = 0;
    }
}

void texParameteri(GLenum, GLenum name, GLint value)
{
    Texture& t = s->textures[s->units[s->unit]];
    if (name == 0x2801) t.minFilter = value;
    else if (name == 0x2800) t.magFilter = value;
    else if (name == 0x2802) t.wrapS = value;
    else if (name == 0x2803) t.wrapT = value;
}

bool isAttachment(const Texture& t)
{
    for (const auto& [key, framebuffer] : s->targets)
        if (key.first == t.image.view || key.second == t.image.view) return true;
    for (const auto& [name, framebuffer] : s->framebuffers) {
        const auto color = s->textures.find(framebuffer.color), depth = s->textures.find(framebuffer.depth);
        if ((color != s->textures.end() && &color->second == &t) || (depth != s->textures.end() && &depth->second == &t))
            return true;
    }
    return false;
}

void upload(Texture& t, GLint x, GLint y, GLsizei w, GLsizei h, const void* data)
{
    if (!data || !t.image.image || w <= 0 || h <= 0) return;
    const size_t row = static_cast<size_t>(w) * bytesPerPixel(t.image.format);
    const size_t align = static_cast<size_t>(std::max(s->unpackAlignment, 1));
    const size_t stride = (row + align - 1) / align * align;
    static std::vector<uint8_t> packed;
    packed.resize(row * h);
    for (GLsizei i = 0; i < h; ++i)
        std::memcpy(packed.data() + row * i, static_cast<const uint8_t*>(data) + stride * i, row);
    const auto [buffer, offset] = transient(packed.data(), packed.size());
    if (t.usedIn == s->serial && s->renderTarget && x == 0 && y == 0 && w == t.image.w && h == t.image.h &&
        !isAttachment(t)) {
        const Image old = t.image;
        t.image = makeImage(old.format, old.w, old.h, old.target);
        s->deadImages.push_back({s->serial, old});
        t.usedIn = 0;
    }
    const bool ahead = t.usedIn != s->serial;
    if (!ahead) endRender();
    const VkCommandBuffer cmd = ahead ? uploadCommands() : mainCommands();
    const VkBufferImageCopy copy = region(t.image, {x, y, x + w, y + h}, offset, w);
    vkCmdCopyBufferToImage(cmd, buffer, t.image.image, VK_IMAGE_LAYOUT_GENERAL, 1, &copy);
    barrier(cmd);
    t.stale.add({x, y, x + w, y + h});
}

void texImage2D(GLenum, GLint, GLint internal, GLsizei w, GLsizei h, GLint, GLenum, GLenum, const void* data)
{
    VkFormat format = VK_FORMAT_R8G8B8A8_UNORM;
    bool target = true;
    switch (internal) {
    case 0x8229: format = VK_FORMAT_R8_UNORM; target = false; break;
    case 0x8234: format = VK_FORMAT_R16_UINT; target = false; break;
    case 0x823A: format = VK_FORMAT_R16G16_UINT; target = false; break;
    case 0x8CAC: format = VK_FORMAT_D32_SFLOAT; break;
    default: break;
    }
    Texture& t = s->textures[s->units[s->unit]];
    batch();
    retire(t);
    t.image = makeImage(format, std::max(w, 1), std::max(h, 1), target);
    t.usedIn = 0;
    t.stale = whole(t.image);
    upload(t, 0, 0, w, h, data);
}

void texSubImage2D(GLenum, GLint, GLint x, GLint y, GLsizei w, GLsizei h, GLenum, GLenum, const void* data)
{
    upload(s->textures[s->units[s->unit]], x, y, w, h, data);
}

void bindFramebuffer(GLenum, GLuint name) { s->framebuffer = name; }
void deleteFramebuffers(GLsizei n, const GLuint* names)
{
    endRender();
    for (GLsizei i = 0; i < n; ++i) s->framebuffers.erase(names[i]);
}
void framebufferTexture2D(GLenum, GLenum attachment, GLenum, GLuint texture, GLint)
{
    FramebufferName& fb = s->framebuffers[s->framebuffer];
    (attachment == 0x8D00 ? fb.depth : fb.color) = texture;
}
GLenum checkFramebufferStatus(GLenum) { return 0x8CD5; }

GLuint createShader(GLenum) { const GLuint name = s->next++; s->shaders[name]; return name; }
void shaderSource(GLuint shader, GLsizei count, const GLchar* const* parts, const GLint*)
{
    std::string& source = s->shaders[shader];
    source.clear();
    for (GLsizei i = 0; i < count; ++i) source += parts[i];
}
void compileShader(GLuint) {}
void getShaderiv(GLuint, GLenum, GLint* out) { *out = 1; } // errors surface when the program is linked
void getShaderInfoLog(GLuint, GLsizei, GLsizei* n, GLchar* log) { if (n) *n = 0; if (log) *log = 0; }
void deleteShader(GLuint shader) { s->shaders.erase(shader); }

GLuint createProgram() { const GLuint name = s->next++; s->programs[name]; return name; }
void attachShader(GLuint program, GLuint shader)
{
    Program& p = s->programs[program];
    (p.vertex ? p.fragment : p.vertex) = shader; // the renderer attaches the vertex shader first
}

void link(Program& p, const std::string& vertex, const std::string& fragment, bool remapDepth)
{
    const DisneyVk::Output output = s->dualSource ? DisneyVk::Output::DualSource : DisneyVk::Output::StoredAlpha;
    if (!DisneyVk::translateProgram(vertex, fragment, p.vs, p.fs, p.log, remapDepth, output)) return;
    if (!s->dualSource && fragment.find("index = 1") != std::string::npos) {
        DisneyVk::Stage unused, factor; // same bindings as p.fs: only the output differs
        if (!DisneyVk::translateProgram(vertex, fragment, unused, factor, p.log, remapDepth, DisneyVk::Output::BlendFactor))
            return;
        VkShaderModuleCreateInfo module{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        module.codeSize = factor.spirv.size() * 4;
        module.pCode = factor.spirv.data();
        CHECK(vkCreateShaderModule(s->device, &module, nullptr, &p.factorModule));
    }
    for (int side = 0; side < 2; ++side) {
        const DisneyVk::Stage& stage = side == 0 ? p.vs : p.fs;
        VkShaderModuleCreateInfo module{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        module.codeSize = stage.spirv.size() * 4;
        module.pCode = stage.spirv.data();
        CHECK(vkCreateShaderModule(s->device, &module, nullptr, side == 0 ? &p.vsModule : &p.fsModule));
        const VkShaderStageFlags flag = side == 0 ? VK_SHADER_STAGE_VERTEX_BIT : VK_SHADER_STAGE_FRAGMENT_BIT;
        std::vector<VkDescriptorSetLayoutBinding> bindings;
        if (stage.uniformSize)
            bindings.push_back({stage.uniformBinding, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 1, flag, nullptr});
        for (const auto& t : stage.samplers)
            bindings.push_back({t.binding, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, flag, nullptr});
        if (stage.destinationBinding >= 0)
            bindings.push_back({static_cast<uint32_t>(stage.destinationBinding), VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT, 1, flag, nullptr});
        VkDescriptorSetLayoutCreateInfo layout{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        layout.bindingCount = static_cast<uint32_t>(bindings.size());
        layout.pBindings = bindings.data();
        CHECK(vkCreateDescriptorSetLayout(s->device, &layout, nullptr, &p.sets[side]));
        std::vector<std::string> names;
        for (const auto& u : stage.uniforms) names.push_back(u.name);
        for (const auto& t : stage.samplers) names.push_back(t.name);
        for (const std::string& name : names)
            if (std::find(p.names.begin(), p.names.end(), name) == p.names.end()) p.names.push_back(name);
    }
    VkPipelineLayoutCreateInfo layout{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    layout.setLayoutCount = 2;
    layout.pSetLayouts = p.sets.data();
    CHECK(vkCreatePipelineLayout(s->device, &layout, nullptr, &p.layout));
    p.values.assign(p.names.size(), {});
    const auto location = [&p](const std::string& name) {
        const auto it = std::find(p.names.begin(), p.names.end(), name);
        return it == p.names.end() ? -1 : static_cast<int>(it - p.names.begin());
    };
    for (int side = 0; side < 2; ++side) {
        const DisneyVk::Stage& stage = side == 0 ? p.vs : p.fs;
        for (const auto& u : stage.uniforms) p.memberLocations[side].push_back(location(u.name));
        for (const auto& t : stage.samplers) p.samplerLocations[side].push_back(location(t.name));
    }
    p.linked = p.vsModule && p.fsModule && p.layout;
}

void linkProgram(GLuint program)
{
    Program& p = s->programs[program];
    link(p, s->shaders[p.vertex], s->shaders[p.fragment], true);
    if (!p.linked) std::fprintf(stderr, "[gs-vulkan] program: %s\n", p.log.c_str());
}

void getProgramiv(GLuint program, GLenum name, GLint* out)
{
    *out = name == kProgramBinaryLength ? 0 : (s->programs[program].linked ? 1 : 0);
}
void getProgramInfoLog(GLuint program, GLsizei size, GLsizei* n, GLchar* log)
{
    const std::string& text = s->programs[program].log;
    const GLsizei count = std::min<GLsizei>(size > 0 ? size - 1 : 0, static_cast<GLsizei>(text.size()));
    if (size > 0) { std::memcpy(log, text.data(), count); log[count] = 0; }
    if (n) *n = count;
}
void programParameteri(GLuint, GLenum, GLint) {}

void destroy(Program& p)
{
    for (auto& [key, pipeline] : p.pipelines) vkDestroyPipeline(s->device, pipeline, nullptr);
    if (p.layout) vkDestroyPipelineLayout(s->device, p.layout, nullptr);
    for (VkDescriptorSetLayout set : p.sets)
        if (set) vkDestroyDescriptorSetLayout(s->device, set, nullptr);
    if (p.vsModule) vkDestroyShaderModule(s->device, p.vsModule, nullptr);
    if (p.fsModule) vkDestroyShaderModule(s->device, p.fsModule, nullptr);
    if (p.factorModule) vkDestroyShaderModule(s->device, p.factorModule, nullptr);
    p.pipelines.clear();
}
void finish();
void deleteProgram(GLuint program)
{
    const auto found = s->programs.find(program);
    if (found == s->programs.end()) return;
    finish();
    destroy(found->second);
    s->programs.erase(found);
}
void useProgram(GLuint program) { s->program = program; }

GLint getUniformLocation(GLuint program, const GLchar* name)
{
    const Program& p = s->programs[program];
    const auto it = std::find(p.names.begin(), p.names.end(), name);
    return it == p.names.end() ? -1 : static_cast<GLint>(it - p.names.begin());
}

void setUniform(GLint location, const std::array<uint32_t, 4>& value)
{
    const auto found = s->programs.find(s->program);
    if (found != s->programs.end() && location >= 0 && static_cast<size_t>(location) < found->second.values.size())
        found->second.values[location] = value;
}
uint32_t bits(float f) { uint32_t u; std::memcpy(&u, &f, 4); return u; }
uint32_t bits(GLint i) { return static_cast<uint32_t>(i); }
void uniform1i(GLint l, GLint a) { setUniform(l, {bits(a), 0, 0, 0}); }
void uniform1ui(GLint l, GLuint a) { setUniform(l, {a, 0, 0, 0}); }
void uniform1f(GLint l, float a) { setUniform(l, {bits(a), 0, 0, 0}); }
void uniform2f(GLint l, float a, float b) { setUniform(l, {bits(a), bits(b), 0, 0}); }
void uniform4f(GLint l, float a, float b, float c, float d) { setUniform(l, {bits(a), bits(b), bits(c), bits(d)}); }
void uniform4i(GLint l, GLint a, GLint b, GLint c, GLint d) { setUniform(l, {bits(a), bits(b), bits(c), bits(d)}); }
void uniform4ui(GLint l, GLuint a, GLuint b, GLuint c, GLuint d) { setUniform(l, {a, b, c, d}); }

void bindVertexArray(GLuint name) { s->vertexArray = name; }
void deleteVertexArrays(GLsizei n, const GLuint* names) { for (GLsizei i = 0; i < n; ++i) s->arrays.erase(names[i]); }
void vertexAttribPointer(GLuint index, GLint size, GLenum, GLboolean, GLsizei stride, const void* offset)
{
    Attribute& a = s->arrays[s->vertexArray].attributes[index & 7u];
    a.size = size;
    a.stride = stride;
    a.offset = reinterpret_cast<size_t>(offset);
    a.buffer = s->arrayBuffer;
}
void enableVertexAttribArray(GLuint index) { s->arrays[s->vertexArray].attributes[index & 7u].enabled = true; }

void setCapability(GLenum capability, bool on)
{
    if (capability == 0x0BE2) s->blend = on;
    else if (capability == 0x0B71) s->depthTest = on;
    else if (capability == 0x0C11) s->scissorTest = on;
}
void enable(GLenum c) { setCapability(c, true); }
void disable(GLenum c) { setCapability(c, false); }
void depthFunc(GLenum f) { s->depthFunc = f; }
void depthMask(GLboolean on) { s->depthMask = on != 0; }
void colorMask(GLboolean r, GLboolean g, GLboolean b, GLboolean a)
{
    s->colorMask = (r ? 1u : 0u) | (g ? 2u : 0u) | (b ? 4u : 0u) | (a ? 8u : 0u);
}
void blendEquationSeparate(GLenum color, GLenum alpha) { s->equation = color; s->alphaEquation = alpha; }
void blendFuncSeparate(GLenum sc, GLenum dc, GLenum sa, GLenum da)
{
    s->srcColor = sc; s->dstColor = dc; s->srcAlpha = sa; s->dstAlpha = da;
}
void blendColor(float r, float g, float b, float a) { s->blendColor = {r, g, b, a}; }
void clearColor(float r, float g, float b, float a) { s->clearColor = {r, g, b, a}; }
void clearDepth(double d) { s->clearDepth = d; }
void viewport(GLint x, GLint y, GLsizei w, GLsizei h) { s->viewport = {x, y, x + w, y + h}; }
void scissor(GLint x, GLint y, GLsizei w, GLsizei h) { s->scissor = {x, y, x + w, y + h}; }

void draw(Program& p, const FramebufferName& name, GLint first, GLsizei count)
{
    if (s->open && s->open->pool >= 4) commit();
    Texture& color = s->textures[name.color];
    Texture* depth = name.depth ? &s->textures[name.depth] : nullptr;
    if (!color.image.image) return;
    if (depth && !depth->image.image) depth = nullptr;

    // Textures first: copying a feedback or depth texture ends the render pass.
    std::array<std::vector<Bound>, 2> textures;
    for (int side = 0; side < 2; ++side) {
        const DisneyVk::Stage& stage = side == 0 ? p.vs : p.fs;
        for (size_t i = 0; i < stage.samplers.size(); ++i) {
            const DisneyVk::Sampler& sampler = stage.samplers[i];
            const int location = p.samplerLocations[side][i];
            const uint32_t unit = location < 0 ? 0u : p.values[location][0] & 15u;
            const GLuint texture = s->units[unit];
            const auto found = s->textures.find(texture);
            Texture* t = found != s->textures.end() && found->second.image.image ? &found->second : nullptr;
            VkImageView view = sampler.integer ? s->dummyUint.image.view : s->dummyFloat.image.view;
            bool depthSource = false;
            if (t) {
                const VkFormat format = t->image.format;
                const bool integer = format == VK_FORMAT_R16_UINT || format == VK_FORMAT_R16G16_UINT;
                if (integer == sampler.integer) {
                    t->usedIn = s->serial;
                    depthSource = isDepth(format);
                    view = texture == name.color || texture == name.depth || depthSource ? snapshotOf(*t).view
                                                                                        : t->image.view;
                }
            }
            // R32F depth copies are read texel by texel: linear filtering of them is not guaranteed.
            textures[side].push_back({&sampler, view, samplerFor(t, sampler.integer || depthSource)});
        }
    }
    if (!beginRender(color, depth)) return;
    const VkCommandBuffer cmd = s->open->main;

    Rect area = whole(color.image);
    if (depth) area = clip(area, depth->image);
    if (s->scissorTest)
        area = {std::max(area.x0, s->scissor.x0), std::max(area.y0, s->scissor.y0), std::min(area.x1, s->scissor.x1),
                std::min(area.y1, s->scissor.y1)};
    if (area.empty()) return;

    const VertexArray& va = s->arrays[s->vertexArray];
    const VkPipeline pipeline = pipelineFor(p, va, color.image.format, depth != nullptr);
    if (!pipeline) return;
    for (const Attribute& a : va.attributes) {
        if (!a.enabled || count == 0) continue;
        const Buffer& b = s->buffers[a.buffer];
        const size_t begin = static_cast<size_t>(first) * a.stride, size = static_cast<size_t>(count) * a.stride;
        if (begin + size > b.bytes.size()) return;
        const auto [buffer, offset] = transient(b.bytes.data() + begin, size);
        vkCmdBindVertexBuffers(cmd, 0, 1, &buffer, &offset);
        break;
    }
    const size_t needed = static_cast<size_t>(count) / 3 * 3;
    if (needed > s->indexCount) {
        const size_t size = std::max<size_t>(needed, 6144);
        if (s->indices.buffer) s->deadBuffers.push_back({s->serial, s->indices});
        s->indices = makeBuffer(size * 4, false);
        auto* out = reinterpret_cast<uint32_t*>(s->indices.data);
        for (uint32_t i = 0; i + 2 < size; i += 3) { out[i] = i + 2; out[i + 1] = i; out[i + 2] = i + 1; }
        s->indexCount = size;
    }
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    const Rect v = s->viewport.empty() ? whole(color.image) : s->viewport;
    const VkViewport port{static_cast<float>(v.x0), static_cast<float>(v.y0), static_cast<float>(v.x1 - v.x0),
                          static_cast<float>(v.y1 - v.y0), 0.0f, 1.0f};
    vkCmdSetViewport(cmd, 0, 1, &port);
    const VkRect2D box{{area.x0, area.y0},
                       {static_cast<uint32_t>(area.x1 - area.x0), static_cast<uint32_t>(area.y1 - area.y0)}};
    vkCmdSetScissor(cmd, 0, 1, &box);
    vkCmdSetBlendConstants(cmd, s->blendColor.data());
    bindStage(p, 0, textures[0], color.image.view);
    bindStage(p, 1, textures[1], color.image.view);
    vkCmdBindIndexBuffer(cmd, s->indices.buffer, 0, VK_INDEX_TYPE_UINT32);
    vkCmdDrawIndexed(cmd, static_cast<uint32_t>(needed), 1, 0, 0, 0);
    if (s->colorMask != 0) color.stale.add(area);
    if (depth && s->depthTest && s->depthMask) depth->stale.add(area);
}

bool secondOutput(GLenum factor) { return factor == 0x8589 || factor == 0x88FB; }

// Without dual source blending such a draw is done twice: the colour with the factor in alpha, then the stored alpha
// (and depth). Overlapping primitives of one draw do not occlude each other in the first half.
void drawBlended(Program& p, const FramebufferName& framebuffer, GLint first, GLsizei count)
{
    if (s->dualSource || !p.factorModule || !s->blend || !(secondOutput(s->srcColor) || secondOutput(s->dstColor))) {
        draw(p, framebuffer, first, count);
        return;
    }
    const uint32_t mask = s->colorMask;
    const bool depthWrite = s->depthMask;
    s->factorPass = true;
    s->colorMask = mask & 7u;
    s->depthMask = false;
    draw(p, framebuffer, first, count);
    s->factorPass = false;
    s->depthMask = depthWrite;
    s->colorMask = mask & 8u;
    s->blend = false;
    if (s->colorMask != 0 || (s->depthTest && depthWrite)) draw(p, framebuffer, first, count);
    s->colorMask = mask;
    s->blend = true;
}

void drawArrays(GLenum, GLint first, GLsizei count)
{
    const auto program = s->programs.find(s->program);
    const auto framebuffer = s->framebuffers.find(s->framebuffer);
    if (count < 3 || program == s->programs.end() || !program->second.linked || framebuffer == s->framebuffers.end()) return;
    drawBlended(program->second, framebuffer->second, first, count);
}

// glClear honours the scissor box and the write masks, so it is drawn as a full-screen triangle.
void clear(GLbitfield mask)
{
    const auto framebuffer = s->framebuffers.find(s->framebuffer);
    if (framebuffer == s->framebuffers.end()) return;
    const bool colorOn = (mask & 0x4000) != 0, depthOn = (mask & 0x100) != 0 && s->depthMask;
    Program& p = s->programs[s->clearProgram];
    p.values.assign(p.values.size(), {});
    for (size_t i = 0; i < p.names.size(); ++i) {
        if (p.names[i] == "uDepth") p.values[i] = {bits(static_cast<float>(s->clearDepth)), 0, 0, 0};
        if (p.names[i] == "uColor")
            p.values[i] = {bits(s->clearColor[0]), bits(s->clearColor[1]), bits(s->clearColor[2]), bits(s->clearColor[3])};
    }
    const auto savedArray = s->vertexArray;
    const bool blend = s->blend, test = s->depthTest, write = s->depthMask;
    const uint32_t colors = s->colorMask;
    const GLenum func = s->depthFunc;
    const Rect port = s->viewport;
    s->vertexArray = 0;
    s->blend = false;
    s->depthTest = depthOn;
    s->depthMask = depthOn;
    s->depthFunc = 0x207;
    if (!colorOn) s->colorMask = 0;
    s->viewport = {};
    draw(p, framebuffer->second, 0, 3);
    s->vertexArray = savedArray;
    s->blend = blend;
    s->depthTest = test;
    s->depthMask = write;
    s->colorMask = colors;
    s->depthFunc = func;
    s->viewport = port;
}

void textureBarrier()
{
    if (!s->renderTarget) return; // leaving a pass already orders everything
    VkMemoryBarrier memory{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
    memory.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    memory.dstAccessMask = VK_ACCESS_INPUT_ATTACHMENT_READ_BIT;
    vkCmdPipelineBarrier(s->open->main, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                         VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_DEPENDENCY_BY_REGION_BIT, 1, &memory, 0, nullptr, 0, nullptr);
}
void memoryBarrier(GLbitfield) {}

void copyImageSubData(GLuint src, GLenum, GLint, GLint sx, GLint sy, GLint, GLuint dst, GLenum, GLint, GLint dx,
                      GLint dy, GLint, GLsizei w, GLsizei h, GLsizei)
{
    Texture& from = s->textures[src];
    Texture& to = s->textures[dst];
    if (!from.image.image || !to.image.image || w <= 0 || h <= 0) return;
    batch();
    from.usedIn = to.usedIn = s->serial;
    endRender();
    const VkCommandBuffer cmd = mainCommands();
    VkImageCopy copy{};
    copy.srcSubresource = {aspectOf(from.image.format), 0, 0, 1};
    copy.dstSubresource = {aspectOf(to.image.format), 0, 0, 1};
    copy.srcOffset = {sx, sy, 0};
    copy.dstOffset = {dx, dy, 0};
    copy.extent = {static_cast<uint32_t>(w), static_cast<uint32_t>(h), 1};
    vkCmdCopyImage(cmd, from.image.image, VK_IMAGE_LAYOUT_GENERAL, to.image.image, VK_IMAGE_LAYOUT_GENERAL, 1, &copy);
    barrier(cmd);
    to.stale.add({dx, dy, dx + w, dy + h});
}

void readPixels(GLint x, GLint y, GLsizei w, GLsizei h, GLenum format, GLenum, void* out)
{
    const auto found = s->framebuffers.find(s->framebuffer);
    if (found == s->framebuffers.end() || w <= 0 || h <= 0) return;
    const GLuint name = format == 0x1902 ? found->second.depth : found->second.color;
    const auto texture = s->textures.find(name);
    if (!name || texture == s->textures.end() || !texture->second.image.image) return;
    Texture& t = texture->second;
    batch();
    t.usedIn = s->serial;
    const Rect r = clip({x, y, x + w, y + h}, t.image);
    const size_t row = static_cast<size_t>(w) * 4u, bytes = row * h;
    VkBuffer destination = VK_NULL_HANDLE;
    size_t base = 0;
    if (s->packBuffer) {
        destination = s->buffers[s->packBuffer].pack.buffer;
        base = reinterpret_cast<size_t>(out);
    } else {
        if (s->readStaging.size < bytes) {
            if (s->readStaging.buffer) s->deadBuffers.push_back({s->serial, s->readStaging});
            s->readStaging = makeBuffer(bytes, true);
        }
        destination = s->readStaging.buffer;
    }
    if (!destination) return;
    if (!r.empty()) {
        endRender();
        const VkCommandBuffer cmd = mainCommands();
        const VkBufferImageCopy copy =
            region(t.image, r, base + static_cast<size_t>(r.y0 - y) * row + static_cast<size_t>(r.x0 - x) * 4u, w);
        vkCmdCopyImageToBuffer(cmd, t.image.image, VK_IMAGE_LAYOUT_GENERAL, destination, 1, &copy);
        barrier(cmd);
    }
    if (!s->packBuffer) {
        const uint64_t serial = s->serial;
        commit();
        waitSerial(serial);
        invalidate(s->readStaging);
        std::memcpy(out, s->readStaging.data, bytes);
    }
}

void pixelStorei(GLenum name, GLint value) { if (name == 0x0CF5) s->unpackAlignment = value; }

// A fence is the serial of the submission that holds the work recorded so far. It does not submit: the next flush
// (one per picture) does, or a wait that cannot do without it.
GLsync fenceSync(GLenum, GLbitfield)
{
    const bool pending = s->open && (s->open->hasUpload || s->open->hasMain);
    return reinterpret_cast<GLsync>(static_cast<uintptr_t>(pending ? s->serial : s->serial - 1));
}
GLenum clientWaitSync(GLsync sync, GLbitfield, GLuint64 timeout)
{
    const uint64_t serial = reinterpret_cast<uintptr_t>(sync);
    collect();
    if (s->completed >= serial) return kAlreadySignaled;
    if (timeout == 0) return kTimeoutExpired;
    if (serial >= s->serial) commit();
    waitSerial(serial);
    return kConditionSatisfied;
}
void deleteSync(GLsync) {}
void flush() { commit(); }
void finish()
{
    commit();
    if (s->serial > 1) waitSerial(s->serial - 1);
}
GLenum getError() { return 0; }
const unsigned char* getString(GLenum name)
{
    return reinterpret_cast<const unsigned char*>(name == kVersion ? "Vulkan" : s->properties.deviceName);
}

// ---- device -------------------------------------------------------------------------------------------------

bool pickDevice(VkInstance instance, VkPhysicalDevice& physical, uint32_t& family)
{
    uint32_t count = 0;
    vkEnumeratePhysicalDevices(instance, &count, nullptr);
    std::vector<VkPhysicalDevice> devices(count);
    vkEnumeratePhysicalDevices(instance, &count, devices.data());
    for (VkPhysicalDevice device : devices) {
        uint32_t families = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(device, &families, nullptr);
        std::vector<VkQueueFamilyProperties> list(families);
        vkGetPhysicalDeviceQueueFamilyProperties(device, &families, list.data());
        for (uint32_t i = 0; i < families; ++i)
            if (list[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) { physical = device; family = i; return true; }
    }
    return false;
}

VkInstance createInstance()
{
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.pApplicationName = "DisneySkate";
    app.apiVersion = VK_API_VERSION_1_0;
    VkInstanceCreateInfo info{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    info.pApplicationInfo = &app;
    VkInstance instance = VK_NULL_HANDLE;
    return vkCreateInstance(&info, nullptr, &instance) == VK_SUCCESS ? instance : VK_NULL_HANDLE;
}

bool createState(std::string& error)
{
    s = new State();
    s->instance = createInstance();
    uint32_t family = 0;
    if (!s->instance || !pickDevice(s->instance, s->physical, family)) { error = "no usable Vulkan device"; return false; }
    vkGetPhysicalDeviceProperties(s->physical, &s->properties);
    vkGetPhysicalDeviceMemoryProperties(s->physical, &s->memory);
    const float priority = 1.0f;
    VkDeviceQueueCreateInfo queue{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    queue.queueFamilyIndex = family;
    queue.queueCount = 1;
    queue.pQueuePriorities = &priority;
    VkPhysicalDeviceFeatures supported{}, features{};
    vkGetPhysicalDeviceFeatures(s->physical, &supported);
    s->dualSource = supported.dualSrcBlend && !std::getenv("DISNEY_VULKAN_NO_DUAL_SOURCE");
    features.dualSrcBlend = s->dualSource;
    std::fprintf(stderr, "[gs-vulkan] %s, dual source blending %s\n", s->properties.deviceName, s->dualSource ? "yes" : "no");
    VkDeviceCreateInfo device{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    device.queueCreateInfoCount = 1;
    device.pQueueCreateInfos = &queue;
    device.pEnabledFeatures = &features;
    if (vkCreateDevice(s->physical, &device, nullptr, &s->device) != VK_SUCCESS) { error = "vkCreateDevice failed"; return false; }
    vkGetDeviceQueue(s->device, family, 0, &s->queue);
    VkCommandPoolCreateInfo pool{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    pool.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    pool.queueFamilyIndex = family;
    CHECK(vkCreateCommandPool(s->device, &pool, nullptr, &s->commands));

    std::vector<char> saved;
    if (FILE* file = std::fopen("pipeline.cache", "rb")) {
        char part[65536];
        for (size_t count; (count = std::fread(part, 1, sizeof(part), file)) > 0;) saved.insert(saved.end(), part, part + count);
        std::fclose(file);
    }
    VkPipelineCacheCreateInfo cache{VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO};
    cache.initialDataSize = saved.size(); // the driver ignores data of another device or version
    cache.pInitialData = saved.data();
    CHECK(vkCreatePipelineCache(s->device, &cache, nullptr, &s->pipelineCache));

    s->dummyFloat.image = makeImage(VK_FORMAT_R8G8B8A8_UNORM, 1, 1, false);
    s->dummyUint.image = makeImage(VK_FORMAT_R16_UINT, 1, 1, false);
    s->clearProgram = s->next++;
    Program& clearing = s->programs[s->clearProgram];
    link(clearing,
         "#version 430 core\nuniform float uDepth;\nvoid main(){ gl_Position = vec4(float((gl_VertexID << 1) & 2) * 2.0 - 1.0,"
         " float(gl_VertexID & 2) * 2.0 - 1.0, uDepth, 1.0); }\n",
         "#version 430 core\nuniform vec4 uColor;\nlayout(location = 0) out vec4 oColor;\nvoid main(){ oColor = uColor; }\n",
         false);
    if (!clearing.linked) { error = clearing.log; return false; }
    return true;
}

void destroyState()
{
    if (!s) return;
    if (s->device) {
        commit();
        vkDeviceWaitIdle(s->device);
        collect();
        for (auto& [name, t] : s->textures) { destroy(t.image); destroy(t.snapshot); destroy(t.staging); }
        for (auto& i : s->freeImages) destroy(i);
        destroy(s->readStaging);
        vkDestroyPipelineCache(s->device, s->pipelineCache, nullptr);
        destroy(s->dummyFloat.image);
        destroy(s->dummyUint.image);
        for (auto& [name, b] : s->buffers) destroy(b.pack);
        for (auto& [name, p] : s->programs) destroy(p);
        for (auto& [key, f] : s->targets) vkDestroyFramebuffer(s->device, f, nullptr);
        for (auto& [key, p] : s->passes) vkDestroyRenderPass(s->device, p, nullptr);
        for (auto& [key, p] : s->samplers) vkDestroySampler(s->device, p, nullptr);
        for (auto& f : s->deadFramebuffers) vkDestroyFramebuffer(s->device, f.second, nullptr);
        for (auto& i : s->deadImages) destroy(i.second);
        for (auto& b : s->deadBuffers) destroy(b.second);
        destroy(s->indices);
        destroy(s->arena.buffer);
        for (auto& a : s->retired) destroy(a.buffer);
        const auto release = [](Batch& b) {
            for (VkDescriptorPool pool : b.pools) vkDestroyDescriptorPool(s->device, pool, nullptr);
            vkDestroyFence(s->device, b.fence, nullptr);
        };
        if (s->open) release(*s->open);
        for (auto& b : s->flying) release(*b);
        for (auto& b : s->spare) release(*b);
        if (s->commands) vkDestroyCommandPool(s->device, s->commands, nullptr);
        vkDestroyDevice(s->device, nullptr);
    }
    if (s->instance) vkDestroyInstance(s->instance, nullptr);
    delete s;
    s = nullptr;
}

void fillApi(Api& a)
{
    a.GenBuffers = genNames; a.DeleteBuffers = deleteBuffers; a.BindBuffer = bindBuffer; a.BufferData = bufferData;
    a.BufferSubData = bufferSubData; a.MapBufferRange = mapBufferRange; a.UnmapBuffer = unmapBuffer;
    a.GenTextures = genNames; a.DeleteTextures = deleteTextures; a.BindTexture = bindTexture; a.ActiveTexture = activeTexture;
    a.TexParameteri = texParameteri; a.TexImage2D = texImage2D; a.TexSubImage2D = texSubImage2D;
    a.GenFramebuffers = genNames; a.DeleteFramebuffers = deleteFramebuffers; a.BindFramebuffer = bindFramebuffer;
    a.FramebufferTexture2D = framebufferTexture2D; a.CheckFramebufferStatus = checkFramebufferStatus;
    a.CreateShader = createShader; a.ShaderSource = shaderSource; a.CompileShader = compileShader;
    a.GetShaderiv = getShaderiv; a.GetShaderInfoLog = getShaderInfoLog; a.DeleteShader = deleteShader;
    a.CreateProgram = createProgram; a.AttachShader = attachShader; a.LinkProgram = linkProgram;
    a.GetProgramiv = getProgramiv; a.GetProgramInfoLog = getProgramInfoLog; a.ProgramParameteri = programParameteri;
    a.DeleteProgram = deleteProgram; a.UseProgram = useProgram; a.GetUniformLocation = getUniformLocation;
    a.Uniform1i = uniform1i; a.Uniform1ui = uniform1ui; a.Uniform1f = uniform1f; a.Uniform2f = uniform2f;
    a.Uniform4f = uniform4f; a.Uniform4i = uniform4i; a.Uniform4ui = uniform4ui;
    a.GenVertexArrays = genNames; a.DeleteVertexArrays = deleteVertexArrays; a.BindVertexArray = bindVertexArray;
    a.VertexAttribPointer = vertexAttribPointer; a.EnableVertexAttribArray = enableVertexAttribArray;
    a.Enable = enable; a.Disable = disable; a.DepthFunc = depthFunc; a.DepthMask = depthMask; a.ColorMask = colorMask;
    a.BlendEquationSeparate = blendEquationSeparate; a.BlendFuncSeparate = blendFuncSeparate; a.BlendColor = blendColor;
    a.ClearColor = clearColor; a.ClearDepth = clearDepth; a.Clear = clear; a.Viewport = viewport; a.Scissor = scissor;
    a.DrawArrays = drawArrays; a.TextureBarrier = textureBarrier; a.MemBarrier = memoryBarrier;
    a.CopyImageSubData = copyImageSubData; a.ReadPixels = readPixels; a.PixelStorei = pixelStorei;
    a.FenceSync = fenceSync; a.ClientWaitSync = clientWaitSync; a.DeleteSync = deleteSync; a.Flush = flush;
    a.Finish = finish; a.GetError = getError; a.GetString = getString;
    a.hwRaster = true;
    a.orderedDestination = false;
    a.graphics = true;
}

} // namespace

bool disneyVulkanUsable()
{
    const VkInstance instance = createInstance();
    if (!instance) return false;
    VkPhysicalDevice physical = VK_NULL_HANDLE;
    uint32_t family = 0;
    const bool usable = pickDevice(instance, physical, family);
    vkDestroyInstance(instance, nullptr);
    return usable;
}

namespace GSGL {

Context::~Context() { Destroy(); }

bool Context::Create(std::string& error)
{
    Destroy();
    if (!createState(error)) { destroyState(); return false; }
    fillApi(m_api);
    m_context = s;
    m_shared = false; // the window shows the picture read back to RAM
    return true;
}

void Context::Destroy()
{
    if (!m_context) return;
    destroyState();
    m_context = nullptr;
    m_api = {};
}

void* Context::CreateWorker() const { return nullptr; }
bool Context::MakeWorkerCurrent(void*) const { return false; }
void Context::DestroyWorker(void*) {}

bool SharedAvailable(const Api&) { return false; }
bool PublishShared(const Api&, GLuint, uint32_t, uint32_t, uint64_t, uint32_t, uint32_t, bool, bool, uint64_t, GLuint, GLint) { return false; }
bool PublishSharedTexture(const Api&, GLuint, uint32_t, uint32_t, uint64_t, uint32_t, uint32_t, uint64_t) { return false; }
uint32_t DisplayLines() { return 0; }
void DestroyShared(const Api&) {}

} // namespace GSGL
