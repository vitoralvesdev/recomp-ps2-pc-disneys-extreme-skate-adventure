// Metal counterpart of native/original/graphics/gpu/gs_gl.cpp.
//
// The renderer (gs_hw_backend.cpp) talks to the GPU only through GSGL::Api, a table of OpenGL entry points.
// Here that table is implemented on Metal, for the subset the renderer uses, so its logic and shaders are
// shared with Windows. Everything runs on the single GPU worker thread.
//
// Differences from OpenGL handled here:
//  * flat varyings take the first vertex in Metal and the last one in OpenGL: indices are rotated;
//  * the destination pixel (uDest) is read by framebuffer fetch; any other sampling of a texture that is being
//    drawn into reads a copy of the written area (what glTextureBarrier allows on Windows);
//  * depth textures cannot be sampled through a colour texture argument: they are copied into R32Float.
#include "gs_gl.h"
#include "gs_shared_present.h"
#include "shader_translate.h"
#include "shared_present.h"

#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include <pthread/qos.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <tuple>
#include <vector>

namespace {

using namespace GSGL;

constexpr NSUInteger kVertexSlot = 30; // above the uniform buffer indices of the shaders
constexpr size_t kArenaBytes = 8u * 1024u * 1024u;

struct Rect
{
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    bool empty() const { return x1 <= x0 || y1 <= y0; }
    void add(const Rect& r)
    {
        if (r.empty()) return;
        if (empty()) { *this = r; return; }
        x0 = std::min(x0, r.x0); y0 = std::min(y0, r.y0); x1 = std::max(x1, r.x1); y1 = std::max(y1, r.y1);
    }
};

struct Texture
{
    id<MTLTexture> texture = nil;
    id<MTLTexture> snapshot = nil; // copy sampled instead of the texture while it is an attachment, or for depth
    Rect stale;                    // written since the last copy
    uint64_t usedIn = 0;           // last command buffer (State::serial) that reads or writes it
    GLint minFilter = 0x2601, magFilter = 0x2601, wrapS = 0x2901, wrapT = 0x2901;
};

struct Buffer
{
    std::vector<uint8_t> bytes;   // contents written by the CPU
    id<MTLBuffer> pack = nil;     // pixel pack buffer, written by the GPU
};

struct Framebuffer { GLuint color = 0, depth = 0; };

struct Attribute { bool enabled = false; GLint size = 0; size_t offset = 0; GLsizei stride = 0; GLuint buffer = 0; };
struct VertexArray { std::array<Attribute, 8> attributes; };

struct Program
{
    GLuint vertex = 0, fragment = 0;
    DisneyMetal::Stage vs, fs;
    id<MTLFunction> vertexFunction = nil, fragmentFunction = nil;
    std::vector<std::string> names; // uniform location = index
    std::vector<std::array<uint32_t, 4>> values;
    std::map<std::tuple<uint64_t, uint64_t>, id<MTLRenderPipelineState>> pipelines;
    bool linked = false;
    std::string log;
    // Uniform locations of the members and samplers of {vs, fs}, resolved once at link time.
    std::array<std::vector<int>, 2> memberLocations, samplerLocations;
};

// What the open render encoder already has, so that a draw only sends what changed (thousands of draws per frame).
// The encoder retains everything it was given, so an address cannot be reused while it is remembered here.
struct Bindings
{
    const void* pipeline = nullptr;
    const void* depth = nullptr;
    Rect viewport, scissor;
    std::array<float, 4> blendColor{};
    bool blendColorSet = false;
    std::array<std::array<const void*, 8>, 2> textures{}, samplers{};
    std::array<std::vector<uint8_t>, 2> uniforms;
    std::array<uint32_t, 2> uniformIndex{};

    void reset()
    {
        pipeline = depth = nullptr;
        viewport = scissor = {};
        blendColorSet = false;
        textures = {};
        samplers = {};
        uniforms[0].clear();
        uniforms[1].clear();
    }
};

// A transient chunk that is full, reusable once the command buffer that last read it has completed.
struct Chunk { id<MTLBuffer> buffer = nil; uint64_t serial = 0; };

struct State
{
    id<MTLDevice> device = nil;
    id<MTLCommandQueue> queue = nil;
    id<MTLCommandBuffer> commands = nil;
    id<MTLCommandBuffer> lastCommitted = nil;
    // Uploads to textures the open command buffer has not touched run ahead of it, so they do not end its
    // render pass (each restart loads and stores the whole upscaled target).
    id<MTLCommandBuffer> uploads = nil;
    id<MTLBlitCommandEncoder> uploadBlit = nil;
    uint64_t serial = 1;
    std::vector<uint8_t> uniformScratch;
    id<MTLRenderCommandEncoder> render = nil;
    GLuint renderColor = 0, renderDepth = 0;

    id<MTLBuffer> arena = nil;
    size_t arenaUsed = 0;
    std::vector<Chunk> retired;
    std::shared_ptr<std::atomic<uint64_t>> completed = std::make_shared<std::atomic<uint64_t>>(0);
    Bindings bound;
    Program* current = nullptr; // programs[program]; map nodes do not move
    id<MTLBuffer> indices = nil; // 2,0,1, 5,3,4, ...
    size_t indexCount = 0;

    GLuint next = 1;
    std::map<GLuint, Texture> textures;
    std::map<GLuint, Buffer> buffers;
    std::map<GLuint, Framebuffer> framebuffers;
    std::map<GLuint, VertexArray> arrays;
    std::map<GLuint, std::string> shaders;
    std::map<GLuint, Program> programs;
    std::map<uint32_t, id<MTLSamplerState>> samplers;
    std::map<uint32_t, id<MTLDepthStencilState>> depthStates;
    std::map<uint64_t, id<MTLRenderPipelineState>> clearPipelines;
    id<MTLFunction> clearVertex = nil, clearFragment = nil;
    id<MTLTexture> dummyFloat = nil, dummyUint = nil;

    GLuint arrayBuffer = 0, packBuffer = 0, framebuffer = 0, vertexArray = 0, program = 0, unit = 0;
    std::array<GLuint, 16> units{};
    bool blend = false, depthTest = false, scissorTest = false, depthMask = true;
    uint32_t colorMask = 0xF;
    GLenum depthFunc = 0x201, equation = 0x8006, srcColor = 1, dstColor = 0, srcAlpha = 1, dstAlpha = 0, alphaEquation = 0x8006;
    std::array<float, 4> blendColor{}, clearColor{};
    double clearDepth = 1.0;
    Rect viewport, scissor;
    GLint unpackAlignment = 4, packAlignment = 4;
};

State* s = nullptr;

// DISNEY_FRAME_PACING=1: what the Metal layer did, printed about every 5 s next to the [frame-pacing] line. It tells
// whether the GPU worker is limited by the GPU (gpu close to 100 %), by waiting for it (wait) or by encoding.
struct Stats
{
    std::atomic<unsigned long long> gpuNs{0};
    unsigned long long waitNs = 0, passes = 0, draws = 0, copies = 0, uploadsAhead = 0, uploadsInPass = 0, syncReads = 0;
    std::chrono::steady_clock::time_point since = std::chrono::steady_clock::now();
} stats;
const bool statsOn = std::getenv("DISNEY_FRAME_PACING") != nullptr;

void countGpuTime(id<MTLCommandBuffer> buffer)
{
    if (!statsOn) return;
    [buffer addCompletedHandler:^(id<MTLCommandBuffer> done) {
        stats.gpuNs += static_cast<unsigned long long>(std::max(0.0, done.GPUEndTime - done.GPUStartTime) * 1e9);
    }];
}

void waitFor(id<MTLCommandBuffer> buffer)
{
    const auto begin = std::chrono::steady_clock::now();
    [buffer waitUntilCompleted];
    stats.waitNs += std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - begin).count();
}

void reportStats()
{
    const auto now = std::chrono::steady_clock::now();
    const double seconds = std::chrono::duration<double>(now - stats.since).count();
    if (!statsOn || seconds < 5.0) return;
    std::fprintf(stderr, "[gs-metal] %.0fs gpu=%.0f%% wait=%.0f%% passes=%.0f/s draws=%.0f/s copies=%.0f/s uploads=%.0f+%.0f/s syncReads=%.0f/s\n",
                 seconds, stats.gpuNs.exchange(0) * 1e-7 / seconds, stats.waitNs * 1e-7 / seconds, stats.passes / seconds,
                 stats.draws / seconds, stats.copies / seconds, stats.uploadsAhead / seconds, stats.uploadsInPass / seconds,
                 stats.syncReads / seconds);
    stats.waitNs = stats.passes = stats.draws = stats.copies = stats.uploadsAhead = stats.uploadsInPass = stats.syncReads = 0;
    stats.since = now;
}

id<MTLCommandBuffer> commandBuffer()
{
    if (!s->commands) s->commands = [s->queue commandBuffer];
    return s->commands;
}

void endRender()
{
    if (!s->render) return;
    [s->render endEncoding];
    s->render = nil;
}

void commit()
{
    endRender();
    if (s->uploads) {
        [s->uploadBlit endEncoding];
        countGpuTime(s->uploads);
        [s->uploads commit];
        s->lastCommitted = s->uploads;
        s->uploadBlit = nil;
        s->uploads = nil;
    }
    // Buffers of one serial complete in order, so the last one committed stands for all of them.
    if (id<MTLCommandBuffer> last = s->commands ? s->commands : s->lastCommitted) {
        const uint64_t serial = s->serial;
        const std::shared_ptr<std::atomic<uint64_t>> completed = s->completed;
        if (s->commands) [last addCompletedHandler:^(id<MTLCommandBuffer>) { completed->store(serial); }];
    }
    ++s->serial;
    if (!s->commands) return;
    countGpuTime(s->commands);
    [s->commands commit];
    s->lastCommitted = s->commands;
    s->commands = nil;
}

// Transient data the GPU reads once (vertices, uploads). The command buffer keeps a full chunk alive.
std::pair<id<MTLBuffer>, size_t> transient(const void* data, size_t size)
{
    size_t at = (s->arenaUsed + 255u) & ~size_t(255u);
    if (!s->arena || at + size > s->arena.length) {
        // A new buffer costs a page fault for every page written, so chunks the GPU is done with are used again.
        if (s->arena) s->retired.push_back({s->arena, s->serial});
        s->arena = nil;
        const uint64_t done = s->completed->load();
        for (auto chunk = s->retired.begin(); chunk != s->retired.end(); ++chunk) {
            if (chunk->serial > done || chunk->buffer.length < size) continue;
            s->arena = chunk->buffer;
            s->retired.erase(chunk);
            break;
        }
        if (!s->arena)
            s->arena = [s->device newBufferWithLength:std::max(size, kArenaBytes) options:MTLResourceStorageModeShared];
        at = 0;
    }
    if (size) std::memcpy(static_cast<uint8_t*>(s->arena.contents) + at, data, size);
    s->arenaUsed = at + size;
    return {s->arena, at};
}

size_t bytesPerPixel(MTLPixelFormat format)
{
    switch (format) {
    case MTLPixelFormatR8Unorm: return 1;
    case MTLPixelFormatR16Uint: return 2;
    default: return 4;
    }
}

id<MTLTexture> makeTexture(MTLPixelFormat format, NSUInteger w, NSUInteger h, bool target)
{
    MTLTextureDescriptor* d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format width:w height:h mipmapped:NO];
    d.storageMode = MTLStorageModePrivate;
    d.usage = MTLTextureUsageShaderRead | (target ? MTLTextureUsageRenderTarget : 0);
    return [s->device newTextureWithDescriptor:d];
}

Rect whole(id<MTLTexture> t) { return {0, 0, static_cast<int>(t.width), static_cast<int>(t.height)}; }

Rect clip(const Rect& r, id<MTLTexture> t)
{
    return {std::max(r.x0, 0), std::max(r.y0, 0), std::min(r.x1, static_cast<int>(t.width)),
            std::min(r.y1, static_cast<int>(t.height))};
}

// The copy of `t` that a draw may sample, brought up to date.
id<MTLTexture> snapshotOf(Texture& t)
{
    const bool depth = t.texture.pixelFormat == MTLPixelFormatDepth32Float;
    if (!t.snapshot) {
        t.snapshot = makeTexture(depth ? MTLPixelFormatR32Float : t.texture.pixelFormat, t.texture.width,
                                 t.texture.height, false);
        t.stale = whole(t.texture);
    }
    t.usedIn = s->serial;
    const Rect r = clip(t.stale, t.texture);
    if (!r.empty()) {
        ++stats.copies;
        endRender();
        id<MTLBlitCommandEncoder> blit = [commandBuffer() blitCommandEncoder];
        const MTLOrigin origin = MTLOriginMake(r.x0, r.y0, 0);
        const MTLSize size = MTLSizeMake(r.x1 - r.x0, r.y1 - r.y0, 1);
        if (depth) {
            const NSUInteger row = size.width * 4;
            id<MTLBuffer> staging = [s->device newBufferWithLength:row * size.height options:MTLResourceStorageModePrivate];
            [blit copyFromTexture:t.texture sourceSlice:0 sourceLevel:0 sourceOrigin:origin sourceSize:size
                         toBuffer:staging destinationOffset:0 destinationBytesPerRow:row destinationBytesPerImage:row * size.height];
            [blit copyFromBuffer:staging sourceOffset:0 sourceBytesPerRow:row sourceBytesPerImage:row * size.height
                      sourceSize:size toTexture:t.snapshot destinationSlice:0 destinationLevel:0 destinationOrigin:origin];
        } else {
            [blit copyFromTexture:t.texture sourceSlice:0 sourceLevel:0 sourceOrigin:origin sourceSize:size
                        toTexture:t.snapshot destinationSlice:0 destinationLevel:0 destinationOrigin:origin];
        }
        [blit endEncoding];
        t.stale = {};
    }
    return t.snapshot;
}

id<MTLSamplerState> samplerFor(const Texture* t, bool integer)
{
    const GLint minF = t && !integer ? t->minFilter : 0x2600, magF = t && !integer ? t->magFilter : 0x2600;
    const GLint wrapS = t ? t->wrapS : 0x812F, wrapT = t ? t->wrapT : 0x812F;
    const uint32_t key = (minF == 0x2601) | (magF == 0x2601) << 1 | (wrapS == 0x2901) << 2 | (wrapT == 0x2901) << 3;
    __strong id<MTLSamplerState>& state = s->samplers[key];
    if (!state) {
        MTLSamplerDescriptor* d = [MTLSamplerDescriptor new];
        d.minFilter = (key & 1) ? MTLSamplerMinMagFilterLinear : MTLSamplerMinMagFilterNearest;
        d.magFilter = (key & 2) ? MTLSamplerMinMagFilterLinear : MTLSamplerMinMagFilterNearest;
        d.sAddressMode = (key & 4) ? MTLSamplerAddressModeRepeat : MTLSamplerAddressModeClampToEdge;
        d.tAddressMode = (key & 8) ? MTLSamplerAddressModeRepeat : MTLSamplerAddressModeClampToEdge;
        state = [s->device newSamplerStateWithDescriptor:d];
    }
    return state;
}

MTLCompareFunction compareFunction(GLenum f)
{
    switch (f) {
    case 0x200: return MTLCompareFunctionNever;
    case 0x201: return MTLCompareFunctionLess;
    case 0x203: return MTLCompareFunctionLessEqual;
    case 0x204: return MTLCompareFunctionGreater;
    case 0x206: return MTLCompareFunctionGreaterEqual;
    default: return MTLCompareFunctionAlways;
    }
}

MTLBlendFactor blendFactor(GLenum f)
{
    switch (f) {
    case 0: return MTLBlendFactorZero;
    case 0x0302: return MTLBlendFactorSourceAlpha;
    case 0x0303: return MTLBlendFactorOneMinusSourceAlpha;
    case 0x8001: return MTLBlendFactorBlendColor;
    case 0x8002: return MTLBlendFactorOneMinusBlendColor;
    case 0x8589: return MTLBlendFactorSource1Alpha;
    case 0x88FB: return MTLBlendFactorOneMinusSource1Alpha;
    default: return MTLBlendFactorOne;
    }
}

MTLBlendOperation blendOperation(GLenum e) { return e == 0x800B ? MTLBlendOperationReverseSubtract : MTLBlendOperationAdd; }

id<MTLDepthStencilState> depthState(bool test, bool write, GLenum func)
{
    const uint32_t key = test ? (func << 1 | (write ? 1u : 0u)) : 0u;
    __strong id<MTLDepthStencilState>& state = s->depthStates[key];
    if (!state) {
        MTLDepthStencilDescriptor* d = [MTLDepthStencilDescriptor new];
        d.depthCompareFunction = test ? compareFunction(func) : MTLCompareFunctionAlways;
        d.depthWriteEnabled = test && write; // as in OpenGL, depth is only written while the test is on
        state = [s->device newDepthStencilStateWithDescriptor:d];
    }
    return state;
}

// Render encoder for the bound framebuffer; returns false when it has no colour attachment.
bool beginRender()
{
    const auto found = s->framebuffers.find(s->framebuffer);
    if (found == s->framebuffers.end()) return false;
    const Framebuffer fb = found->second;
    Texture* color = fb.color ? &s->textures[fb.color] : nullptr;
    if (!color || !color->texture) return false;
    Texture* depth = fb.depth ? &s->textures[fb.depth] : nullptr;
    if (depth && !depth->texture) depth = nullptr;
    color->usedIn = s->serial;
    if (depth) depth->usedIn = s->serial;
    if (s->render && s->renderColor == fb.color && s->renderDepth == fb.depth) return true;
    endRender();
    MTLRenderPassDescriptor* pass = [MTLRenderPassDescriptor renderPassDescriptor];
    pass.colorAttachments[0].texture = color->texture;
    pass.colorAttachments[0].loadAction = MTLLoadActionLoad;
    pass.colorAttachments[0].storeAction = MTLStoreActionStore;
    if (depth) {
        pass.depthAttachment.texture = depth->texture;
        pass.depthAttachment.loadAction = MTLLoadActionLoad;
        pass.depthAttachment.storeAction = MTLStoreActionStore;
    }
    ++stats.passes;
    s->render = [commandBuffer() renderCommandEncoderWithDescriptor:pass];
    s->renderColor = fb.color;
    s->renderDepth = fb.depth;
    s->bound.reset();
    return s->render != nil;
}

// Scissor and viewport of the current encoder; returns the area that can be written.
Rect applyArea(id<MTLTexture> target, id<MTLTexture> depth)
{
    Rect r = whole(target);
    if (depth) r = clip(r, depth);
    if (s->scissorTest) {
        r = {std::max(r.x0, s->scissor.x0), std::max(r.y0, s->scissor.y0), std::min(r.x1, s->scissor.x1),
             std::min(r.y1, s->scissor.y1)};
    }
    if (!r.empty() && std::memcmp(&r, &s->bound.scissor, sizeof(Rect)) != 0) {
        [s->render setScissorRect:MTLScissorRect{static_cast<NSUInteger>(r.x0), static_cast<NSUInteger>(r.y0),
                                                 static_cast<NSUInteger>(r.x1 - r.x0), static_cast<NSUInteger>(r.y1 - r.y0)}];
        s->bound.scissor = r;
    }
    return r;
}

void markWritten(const Framebuffer& fb, const Rect& area, bool color, bool depth)
{
    if (color && fb.color) s->textures[fb.color].stale.add(area);
    if (depth && fb.depth) s->textures[fb.depth].stale.add(area);
}

id<MTLRenderPipelineState> pipelineFor(Program& p, const VertexArray& va, MTLPixelFormat color, bool hasDepth)
{
    uint64_t layout = 0;
    for (size_t i = 0; i < va.attributes.size(); ++i) {
        const Attribute& a = va.attributes[i];
        if (a.enabled) layout = layout * 1099511628211ull + (i + 1) * 1000003ull + a.size * 31ull + a.offset * 131ull + a.stride;
    }
    const uint64_t state = static_cast<uint64_t>(color) | static_cast<uint64_t>(hasDepth) << 16 |
        static_cast<uint64_t>(s->colorMask) << 17 | static_cast<uint64_t>(s->blend) << 21 |
        (s->blend ? static_cast<uint64_t>(blendFactor(s->srcColor)) << 22 | static_cast<uint64_t>(blendFactor(s->dstColor)) << 27 |
                        static_cast<uint64_t>(blendFactor(s->srcAlpha)) << 32 | static_cast<uint64_t>(blendFactor(s->dstAlpha)) << 37 |
                        static_cast<uint64_t>(blendOperation(s->equation)) << 42 |
                        static_cast<uint64_t>(blendOperation(s->alphaEquation)) << 45
                  : 0);
    __strong id<MTLRenderPipelineState>& pipeline = p.pipelines[{layout, state}];
    if (pipeline) return pipeline;

    MTLRenderPipelineDescriptor* d = [MTLRenderPipelineDescriptor new];
    d.vertexFunction = p.vertexFunction;
    d.fragmentFunction = p.fragmentFunction;
    MTLVertexDescriptor* vertices = [MTLVertexDescriptor vertexDescriptor];
    bool any = false;
    for (size_t i = 0; i < va.attributes.size(); ++i) {
        const Attribute& a = va.attributes[i];
        if (!a.enabled) continue;
        static const MTLVertexFormat formats[] = {MTLVertexFormatFloat, MTLVertexFormatFloat2, MTLVertexFormatFloat3,
                                                  MTLVertexFormatFloat4};
        vertices.attributes[i].format = formats[std::clamp(a.size, 1, 4) - 1];
        vertices.attributes[i].offset = a.offset;
        vertices.attributes[i].bufferIndex = kVertexSlot;
        vertices.layouts[kVertexSlot].stride = a.stride;
        any = true;
    }
    if (any) d.vertexDescriptor = vertices;
    MTLRenderPipelineColorAttachmentDescriptor* c = d.colorAttachments[0];
    c.pixelFormat = color;
    c.writeMask = ((s->colorMask & 1) ? MTLColorWriteMaskRed : 0) | ((s->colorMask & 2) ? MTLColorWriteMaskGreen : 0) |
                  ((s->colorMask & 4) ? MTLColorWriteMaskBlue : 0) | ((s->colorMask & 8) ? MTLColorWriteMaskAlpha : 0);
    c.blendingEnabled = s->blend;
    if (s->blend) {
        c.sourceRGBBlendFactor = blendFactor(s->srcColor);
        c.destinationRGBBlendFactor = blendFactor(s->dstColor);
        c.sourceAlphaBlendFactor = blendFactor(s->srcAlpha);
        c.destinationAlphaBlendFactor = blendFactor(s->dstAlpha);
        c.rgbBlendOperation = blendOperation(s->equation);
        c.alphaBlendOperation = blendOperation(s->alphaEquation);
    }
    if (hasDepth) d.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
    NSError* error = nil;
    pipeline = [s->device newRenderPipelineStateWithDescriptor:d error:&error];
    if (!pipeline)
        std::fprintf(stderr, "[gs-metal] pipeline: %s\n", error.localizedDescription.UTF8String);
    return pipeline;
}

void bindStage(const Program& p, const DisneyMetal::Stage& stage, bool vertex, const Framebuffer& fb,
               const std::vector<std::pair<const DisneyMetal::Sampler*, std::pair<id<MTLTexture>, Texture*>>>& textures)
{
    const size_t side = vertex ? 0 : 1;
    if (stage.uniformSize) {
        std::vector<uint8_t>& data = s->uniformScratch;
        data.assign((stage.uniformSize + 15u) & ~15u, 0);
        for (size_t i = 0; i < stage.uniforms.size(); ++i) {
            const DisneyMetal::UniformMember& m = stage.uniforms[i];
            const int location = p.memberLocations[side][i];
            if (location < 0) continue;
            uint8_t* out = data.data() + m.offset;
            const uint32_t* in = p.values[location].data();
            // fixed sizes: a memcpy of a run-time length is a function call for each of the ~80 members of a draw
            switch (m.size) {
            case 4: std::memcpy(out, in, 4); break;
            case 8: std::memcpy(out, in, 8); break;
            case 12: std::memcpy(out, in, 12); break;
            default: std::memcpy(out, in, std::min<size_t>(m.size, 16u)); break;
            }
        }
        std::vector<uint8_t>& last = s->bound.uniforms[side];
        if (last != data || s->bound.uniformIndex[side] != stage.uniformIndex) {
            if (vertex) [s->render setVertexBytes:data.data() length:data.size() atIndex:stage.uniformIndex];
            else [s->render setFragmentBytes:data.data() length:data.size() atIndex:stage.uniformIndex];
            last = data;
            s->bound.uniformIndex[side] = stage.uniformIndex;
        }
    }
    for (const auto& [sampler, bound] : textures) {
        const void* texture = (__bridge const void*)bound.first;
        if (sampler->texture >= 8 || s->bound.textures[side][sampler->texture] != texture) {
            if (vertex) [s->render setVertexTexture:bound.first atIndex:sampler->texture];
            else [s->render setFragmentTexture:bound.first atIndex:sampler->texture];
            if (sampler->texture < 8) s->bound.textures[side][sampler->texture] = texture;
        }
        id<MTLSamplerState> state = samplerFor(bound.second, sampler->integer);
        const void* key = (__bridge const void*)state;
        if (sampler->sampler >= 8 || s->bound.samplers[side][sampler->sampler] != key) {
            if (vertex) [s->render setVertexSamplerState:state atIndex:sampler->sampler];
            else [s->render setFragmentSamplerState:state atIndex:sampler->sampler];
            if (sampler->sampler < 8) s->bound.samplers[side][sampler->sampler] = key;
        }
    }
}

// ---- the OpenGL entry points ------------------------------------------------------------------------------------

void genNames(GLsizei n, GLuint* out) { for (GLsizei i = 0; i < n; ++i) out[i] = s->next++; }

void bindBuffer(GLenum target, GLuint name)
{
    if (target == 0x88EB) s->packBuffer = name;
    else if (target == 0x8892) s->arrayBuffer = name;
}

GLuint boundBuffer(GLenum target) { return target == 0x88EB ? s->packBuffer : s->arrayBuffer; }

void bufferData(GLenum target, GLsizeiptr size, const void* data, GLenum)
{
    @autoreleasepool {
        Buffer& b = s->buffers[boundBuffer(target)];
        if (target == 0x88EB) {
            b.pack = [s->device newBufferWithLength:std::max<GLsizeiptr>(size, 4) options:MTLResourceStorageModeShared];
            return;
        }
        b.bytes.resize(static_cast<size_t>(size));
        if (data) std::memcpy(b.bytes.data(), data, static_cast<size_t>(size));
    }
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
    return b.pack ? static_cast<uint8_t*>(b.pack.contents) + offset : nullptr;
}

GLboolean unmapBuffer(GLenum) { return 1; }

void deleteBuffers(GLsizei n, const GLuint* names) { for (GLsizei i = 0; i < n; ++i) s->buffers.erase(names[i]); }

void bindTexture(GLenum, GLuint name) { s->units[s->unit] = name; }
void activeTexture(GLenum unit) { s->unit = (unit - 0x84C0) & 15u; }

void deleteTextures(GLsizei n, const GLuint* names)
{
    @autoreleasepool {
        endRender();
        for (GLsizei i = 0; i < n; ++i) {
            s->textures.erase(names[i]);
            for (GLuint& bound : s->units)
                if (bound == names[i]) bound = 0;
        }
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

void upload(Texture& t, GLint x, GLint y, GLsizei w, GLsizei h, const void* data)
{
    if (!data || !t.texture || w <= 0 || h <= 0) return;
    const size_t row = static_cast<size_t>(w) * bytesPerPixel(t.texture.pixelFormat);
    const size_t align = static_cast<size_t>(std::max(s->unpackAlignment, 1));
    const size_t stride = (row + align - 1) / align * align;
    const auto [buffer, offset] = transient(data, stride * (h - 1) + row);
    const bool ahead = t.usedIn != s->serial;
    ++(ahead ? stats.uploadsAhead : stats.uploadsInPass);
    id<MTLBlitCommandEncoder> blit = nil;
    if (ahead) {
        if (!s->uploads) {
            s->uploads = [s->queue commandBuffer];
            s->uploadBlit = [s->uploads blitCommandEncoder];
        }
        blit = s->uploadBlit;
    } else {
        endRender();
        blit = [commandBuffer() blitCommandEncoder];
    }
    [blit copyFromBuffer:buffer sourceOffset:offset sourceBytesPerRow:stride sourceBytesPerImage:stride * h
              sourceSize:MTLSizeMake(w, h, 1) toTexture:t.texture destinationSlice:0 destinationLevel:0
       destinationOrigin:MTLOriginMake(x, y, 0)];
    if (!ahead) [blit endEncoding];
    t.stale.add({x, y, x + w, y + h});
}

void texImage2D(GLenum, GLint, GLint internal, GLsizei w, GLsizei h, GLint, GLenum, GLenum, const void* data)
{
    @autoreleasepool {
        MTLPixelFormat format = MTLPixelFormatRGBA8Unorm;
        bool target = true;
        switch (internal) {
        case 0x8229: format = MTLPixelFormatR8Unorm; target = false; break;
        case 0x8234: format = MTLPixelFormatR16Uint; target = false; break;
        case 0x823A: format = MTLPixelFormatRG16Uint; target = false; break;
        case 0x8CAC: format = MTLPixelFormatDepth32Float; break;
        default: break;
        }
        endRender();
        Texture& t = s->textures[s->units[s->unit]];
        t.texture = makeTexture(format, std::max(w, 1), std::max(h, 1), target);
        t.snapshot = nil;
        t.usedIn = 0;
        t.stale = whole(t.texture);
        upload(t, 0, 0, w, h, data);
    }
}

void texSubImage2D(GLenum, GLint, GLint x, GLint y, GLsizei w, GLsizei h, GLenum, GLenum, const void* data)
{
    @autoreleasepool { upload(s->textures[s->units[s->unit]], x, y, w, h, data); }
}

void bindFramebuffer(GLenum, GLuint name) { s->framebuffer = name; }
void deleteFramebuffers(GLsizei n, const GLuint* names)
{
    @autoreleasepool {
        endRender();
        for (GLsizei i = 0; i < n; ++i) s->framebuffers.erase(names[i]);
    }
}
void framebufferTexture2D(GLenum, GLenum attachment, GLenum, GLuint texture, GLint)
{
    Framebuffer& fb = s->framebuffers[s->framebuffer];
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

id<MTLFunction> compileMsl(const DisneyMetal::Stage& stage, std::string& log)
{
    NSError* error = nil;
    id<MTLLibrary> library = [s->device newLibraryWithSource:@(stage.msl.c_str()) options:nil error:&error];
    if (!library) {
        log = error.localizedDescription.UTF8String;
        return nil;
    }
    return [library newFunctionWithName:@(stage.entry.c_str())];
}

void linkProgram(GLuint program)
{
    @autoreleasepool {
        Program& p = s->programs[program];
        if (!DisneyMetal::translateProgram(s->shaders[p.vertex], s->shaders[p.fragment], p.vs, p.fs, p.log)) return;
        p.vertexFunction = compileMsl(p.vs, p.log);
        p.fragmentFunction = compileMsl(p.fs, p.log);
        p.linked = p.vertexFunction && p.fragmentFunction;
        for (const DisneyMetal::Stage* stage : {&p.vs, &p.fs}) {
            std::vector<std::string> names;
            for (const auto& u : stage->uniforms) names.push_back(u.name);
            for (const auto& t : stage->samplers) names.push_back(t.name);
            for (const std::string& name : names)
                if (std::find(p.names.begin(), p.names.end(), name) == p.names.end()) p.names.push_back(name);
        }
        p.values.assign(p.names.size(), {});
        const auto location = [&p](const std::string& name) {
            const auto it = std::find(p.names.begin(), p.names.end(), name);
            return it == p.names.end() ? -1 : static_cast<int>(it - p.names.begin());
        };
        for (size_t i = 0; i < 2; ++i) {
            const DisneyMetal::Stage& stage = i == 0 ? p.vs : p.fs;
            p.memberLocations[i].clear();
            p.samplerLocations[i].clear();
            for (const auto& u : stage.uniforms) p.memberLocations[i].push_back(location(u.name));
            for (const auto& t : stage.samplers) p.samplerLocations[i].push_back(location(t.name));
        }
    }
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
void deleteProgram(GLuint program)
{
    if (program == s->program) s->current = nullptr;
    s->programs.erase(program);
}
void useProgram(GLuint program)
{
    s->program = program;
    const auto found = s->programs.find(program);
    s->current = found == s->programs.end() ? nullptr : &found->second;
}

GLint getUniformLocation(GLuint program, const GLchar* name)
{
    const Program& p = s->programs[program];
    const auto it = std::find(p.names.begin(), p.names.end(), name);
    return it == p.names.end() ? -1 : static_cast<GLint>(it - p.names.begin());
}

void setUniform(GLint location, const std::array<uint32_t, 4>& value)
{
    Program* p = s->current;
    if (p && location >= 0 && static_cast<size_t>(location) < p->values.size()) p->values[location] = value;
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

// glClear honours the scissor box and the write masks, so it is drawn as a full-screen triangle.
void clear(GLbitfield mask)
{
    @autoreleasepool {
        if (!beginRender()) return;
        const Framebuffer fb = s->framebuffers[s->framebuffer];
        id<MTLTexture> color = s->textures[fb.color].texture;
        id<MTLTexture> depth = fb.depth ? s->textures[fb.depth].texture : nil;
        const Rect area = applyArea(color, depth);
        if (area.empty()) return;
        const bool colorOn = (mask & 0x4000) != 0, depthOn = (mask & 0x100) != 0 && depth && s->depthMask;
        const uint32_t write = colorOn ? s->colorMask : 0u;
        const uint64_t key = static_cast<uint64_t>(color.pixelFormat) | static_cast<uint64_t>(depth != nil) << 16 |
                             static_cast<uint64_t>(write) << 17;
        __strong id<MTLRenderPipelineState>& pipeline = s->clearPipelines[key];
        if (!pipeline) {
            MTLRenderPipelineDescriptor* d = [MTLRenderPipelineDescriptor new];
            d.vertexFunction = s->clearVertex;
            d.fragmentFunction = s->clearFragment;
            d.colorAttachments[0].pixelFormat = color.pixelFormat;
            d.colorAttachments[0].writeMask = ((write & 1) ? MTLColorWriteMaskRed : 0) | ((write & 2) ? MTLColorWriteMaskGreen : 0) |
                ((write & 4) ? MTLColorWriteMaskBlue : 0) | ((write & 8) ? MTLColorWriteMaskAlpha : 0);
            if (depth) d.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
            NSError* error = nil;
            pipeline = [s->device newRenderPipelineStateWithDescriptor:d error:&error];
            if (!pipeline) return;
        }
        const float z = static_cast<float>(s->clearDepth);
        [s->render setRenderPipelineState:pipeline];
        [s->render setDepthStencilState:depthState(depthOn, true, 0x207)];
        [s->render setViewport:MTLViewport{0, 0, static_cast<double>(color.width), static_cast<double>(color.height), 0, 1}];
        [s->render setVertexBytes:&z length:sizeof(z) atIndex:0];
        [s->render setFragmentBytes:s->clearColor.data() length:sizeof(float) * 4 atIndex:0];
        [s->render drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
        s->bound.reset();
        markWritten(fb, area, write != 0, depthOn);
    }
}

void drawArrays(GLenum, GLint first, GLsizei count)
{
    @autoreleasepool {
        const auto program = s->programs.find(s->program);
        const auto framebuffer = s->framebuffers.find(s->framebuffer);
        if (count < 3 || program == s->programs.end() || !program->second.linked || framebuffer == s->framebuffers.end()) return;
        Program& p = program->second;
        const Framebuffer fb = framebuffer->second;
        if (!fb.color || !s->textures[fb.color].texture) return;

        // Textures first: copying a feedback or depth texture needs a blit, which ends the render encoder.
        using Bound = std::vector<std::pair<const DisneyMetal::Sampler*, std::pair<id<MTLTexture>, Texture*>>>;
        const auto resolve = [&](const DisneyMetal::Stage& stage) {
            Bound bound;
            bound.reserve(stage.samplers.size());
            for (size_t i = 0; i < stage.samplers.size(); ++i) {
                const DisneyMetal::Sampler& sampler = stage.samplers[i];
                const int location = p.samplerLocations[&stage == &p.vs ? 0 : 1][i];
                const uint32_t unit = location < 0 ? 0u : p.values[location][0] & 15u;
                const GLuint name = s->units[unit];
                const auto found = s->textures.find(name);
                Texture* t = found != s->textures.end() && found->second.texture ? &found->second : nullptr;
                id<MTLTexture> texture = sampler.integer ? s->dummyUint : s->dummyFloat;
                if (t) {
                    t->usedIn = s->serial;
                    const MTLPixelFormat format = t->texture.pixelFormat;
                    const bool integer = format == MTLPixelFormatR16Uint || format == MTLPixelFormatRG16Uint;
                    if (integer == sampler.integer)
                        texture = name == fb.color || name == fb.depth || format == MTLPixelFormatDepth32Float
                                      ? snapshotOf(*t) : t->texture;
                }
                bound.push_back({&sampler, {texture, t}});
            }
            return bound;
        };
        const Bound vertexTextures = resolve(p.vs), fragmentTextures = resolve(p.fs);
        if (!beginRender()) return;
        id<MTLTexture> color = s->textures[fb.color].texture;
        id<MTLTexture> depth = fb.depth ? s->textures[fb.depth].texture : nil;
        const Rect area = applyArea(color, depth);
        if (area.empty()) return;
        const VertexArray& va = s->arrays[s->vertexArray];
        id<MTLRenderPipelineState> pipeline = pipelineFor(p, va, color.pixelFormat, depth != nil);
        if (!pipeline) return;
        Bindings& last = s->bound;
        if (last.pipeline != (__bridge const void*)pipeline) {
            [s->render setRenderPipelineState:pipeline];
            last.pipeline = (__bridge const void*)pipeline;
        }
        id<MTLDepthStencilState> depthMode = depthState(depth && s->depthTest, s->depthMask, s->depthFunc);
        if (last.depth != (__bridge const void*)depthMode) {
            [s->render setDepthStencilState:depthMode];
            last.depth = (__bridge const void*)depthMode;
        }
        const Rect v = s->viewport.empty() ? whole(color) : s->viewport;
        if (std::memcmp(&v, &last.viewport, sizeof(Rect)) != 0) {
            [s->render setViewport:MTLViewport{static_cast<double>(v.x0), static_cast<double>(v.y0),
                                               static_cast<double>(v.x1 - v.x0), static_cast<double>(v.y1 - v.y0), 0, 1}];
            last.viewport = v;
        }
        if (!last.blendColorSet || last.blendColor != s->blendColor) {
            [s->render setBlendColorRed:s->blendColor[0] green:s->blendColor[1] blue:s->blendColor[2] alpha:s->blendColor[3]];
            last.blendColor = s->blendColor;
            last.blendColorSet = true;
        }
        for (const Attribute& a : va.attributes) {
            if (!a.enabled) continue;
            const Buffer& b = s->buffers[a.buffer];
            const size_t begin = static_cast<size_t>(first) * a.stride, size = static_cast<size_t>(count) * a.stride;
            if (begin + size > b.bytes.size()) return;
            const auto [buffer, offset] = transient(b.bytes.data() + begin, size);
            [s->render setVertexBuffer:buffer offset:offset atIndex:kVertexSlot];
            break;
        }
        bindStage(p, p.vs, true, fb, vertexTextures);
        bindStage(p, p.fs, false, fb, fragmentTextures);
        const size_t needed = static_cast<size_t>(count) / 3 * 3;
        if (needed > s->indexCount) {
            const size_t size = std::max<size_t>(needed, 6144);
            s->indices = [s->device newBufferWithLength:size * 4 options:MTLResourceStorageModeShared];
            auto* out = static_cast<uint32_t*>(s->indices.contents);
            for (uint32_t i = 0; i + 2 < size; i += 3) { out[i] = i + 2; out[i + 1] = i; out[i + 2] = i + 1; }
            s->indexCount = size;
        }
        [s->render drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:needed indexType:MTLIndexTypeUInt32
                             indexBuffer:s->indices indexBufferOffset:0];
        ++stats.draws;
        markWritten(fb, area, s->colorMask != 0, depth && s->depthTest && s->depthMask);
    }
}

// Nothing to do: uDest is fetched in order by the GPU, and other feedback reads go through snapshotOf, which ends
// the render pass itself when there is something new to copy.
void textureBarrier() {}
void memoryBarrier(GLbitfield) {}

void copyImageSubData(GLuint src, GLenum, GLint, GLint sx, GLint sy, GLint, GLuint dst, GLenum, GLint, GLint dx,
                      GLint dy, GLint, GLsizei w, GLsizei h, GLsizei)
{
    @autoreleasepool {
        Texture& from = s->textures[src];
        Texture& to = s->textures[dst];
        if (!from.texture || !to.texture || w <= 0 || h <= 0) return;
        from.usedIn = to.usedIn = s->serial;
        endRender();
        id<MTLBlitCommandEncoder> blit = [commandBuffer() blitCommandEncoder];
        [blit copyFromTexture:from.texture sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(sx, sy, 0)
                   sourceSize:MTLSizeMake(w, h, 1) toTexture:to.texture destinationSlice:0 destinationLevel:0
            destinationOrigin:MTLOriginMake(dx, dy, 0)];
        [blit endEncoding];
        to.stale.add({dx, dy, dx + w, dy + h});
    }
}

void readPixels(GLint x, GLint y, GLsizei w, GLsizei h, GLenum format, GLenum, void* out)
{
    @autoreleasepool {
        const auto found = s->framebuffers.find(s->framebuffer);
        if (found == s->framebuffers.end() || w <= 0 || h <= 0) return;
        const GLuint name = format == 0x1902 ? found->second.depth : found->second.color;
        id<MTLTexture> texture = name ? s->textures[name].texture : nil;
        if (!texture) return;
        s->textures[name].usedIn = s->serial;
        const Rect r = clip({x, y, x + w, y + h}, texture);
        const size_t row = static_cast<size_t>(w) * 4u, bytes = row * h;
        id<MTLBuffer> destination = s->packBuffer ? s->buffers[s->packBuffer].pack
                                                  : [s->device newBufferWithLength:bytes options:MTLResourceStorageModeShared];
        if (!destination) return;
        const size_t base = s->packBuffer ? reinterpret_cast<size_t>(out) : 0u;
        if (!r.empty()) {
            endRender();
            id<MTLBlitCommandEncoder> blit = [commandBuffer() blitCommandEncoder];
            [blit copyFromTexture:texture sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(r.x0, r.y0, 0)
                       sourceSize:MTLSizeMake(r.x1 - r.x0, r.y1 - r.y0, 1) toBuffer:destination
                destinationOffset:base + static_cast<size_t>(r.y0 - y) * row + static_cast<size_t>(r.x0 - x) * 4u
           destinationBytesPerRow:row destinationBytesPerImage:row * (r.y1 - r.y0)];
            [blit endEncoding];
        }
        if (!s->packBuffer) {
            ++stats.syncReads;
            commit();
            waitFor(s->lastCommitted);
            std::memcpy(out, destination.contents, bytes);
        }
    }
}

void pixelStorei(GLenum name, GLint value)
{
    if (name == 0x0CF5) s->unpackAlignment = value;
    else if (name == 0x0D05) s->packAlignment = value;
}

// A fence is the command buffer that holds the work submitted so far.
GLsync fenceSync(GLenum, GLbitfield)
{
    @autoreleasepool {
        commit();
        if (!s->lastCommitted) return nullptr;
        return reinterpret_cast<GLsync>(const_cast<void*>(CFBridgingRetain(s->lastCommitted)));
    }
}
GLenum clientWaitSync(GLsync sync, GLbitfield, GLuint64 timeout)
{
    id<MTLCommandBuffer> buffer = (__bridge id<MTLCommandBuffer>)reinterpret_cast<void*>(sync);
    if (buffer.status >= MTLCommandBufferStatusCompleted) return kAlreadySignaled;
    if (timeout == 0) return kTimeoutExpired;
    waitFor(buffer);
    return kConditionSatisfied;
}
void deleteSync(GLsync sync) { if (sync) CFRelease(reinterpret_cast<void*>(sync)); }
void flush() { @autoreleasepool { commit(); reportStats(); } }
void finish() { @autoreleasepool { commit(); [s->lastCommitted waitUntilCompleted]; } }
GLenum getError() { return 0; }
const unsigned char* getString(GLenum name)
{
    static std::string device;
    device = s->device.name.UTF8String;
    return reinterpret_cast<const unsigned char*>(name == kVersion ? "Metal" : name == kVendor ? "Apple" : device.c_str());
}

bool createState(std::string& error)
{
    s = new State();
    s->device = MTLCreateSystemDefaultDevice();
    if (!s->device) { error = "no Metal device"; return false; }
    s->queue = [s->device newCommandQueue];
    static const char* clearSource = R"(
#include <metal_stdlib>
using namespace metal;
vertex float4 clearVertex(uint i [[vertex_id]], constant float& depth [[buffer(0)]])
{
    return float4(float((i << 1) & 2) * 2.0 - 1.0, float(i & 2) * 2.0 - 1.0, depth, 1.0);
}
fragment float4 clearFragment(constant float4& color [[buffer(0)]]) { return color; }
)";
    NSError* failure = nil;
    id<MTLLibrary> library = [s->device newLibraryWithSource:@(clearSource) options:nil error:&failure];
    if (!library) { error = failure.localizedDescription.UTF8String; return false; }
    s->clearVertex = [library newFunctionWithName:@"clearVertex"];
    s->clearFragment = [library newFunctionWithName:@"clearFragment"];
    s->dummyFloat = makeTexture(MTLPixelFormatRGBA8Unorm, 1, 1, false);
    s->dummyUint = makeTexture(MTLPixelFormatR16Uint, 1, 1, false);
    return true;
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
    a.orderedDestination = true;
    a.graphics = true;
}

} // namespace

namespace GSGL {

Context::~Context() { Destroy(); }

bool Context::Create(std::string& error)
{
    Destroy();
    @autoreleasepool {
        // This runs on the GPU worker thread: keep it on the performance cores.
        pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
        if (!createState(error)) { delete s; s = nullptr; return false; }
    }
    fillApi(m_api);
    m_context = s;
    m_shared = DisneySharedPresent::available();
    if (m_shared) DisneySharedPresent::activate();
    return true;
}

void Context::Destroy()
{
    if (!m_context) return;
    @autoreleasepool {
        finish();
        delete s;
        s = nullptr;
    }
    m_context = nullptr;
    m_api = {};
    m_shared = false;
}

void* Context::CreateWorker() const { return nullptr; }
bool Context::MakeWorkerCurrent(void*) const { return false; }
void Context::DestroyWorker(void*) {}

} // namespace GSGL

namespace GSGL {
bool SharedAvailable(const Api&) { return false; }
bool PublishShared(const Api&, GLuint, uint32_t, uint32_t, uint64_t, uint32_t, uint32_t, bool, bool, uint64_t, GLuint, GLint) { return false; }
bool PublishSharedTexture(const Api&, GLuint source, uint32_t width, uint32_t height, uint64_t renderSequence,
                          uint32_t displayFbp, uint32_t sourceFbp, uint64_t vsyncTick)
{
    @autoreleasepool {
        if (!s) return false;
        id<MTLTexture> texture = nil;
        if (source) {
            const auto found = s->textures.find(source);
            if (found == s->textures.end() || !found->second.texture) return false;
            found->second.usedIn = s->serial;
            texture = found->second.texture;
        }
        endRender();
        const bool published = DisneySharedPresent::publish(s->device, commandBuffer(), texture, width, height,
                                                            renderSequence, displayFbp, sourceFbp, vsyncTick);
        commit(); // the picture is shown as soon as the GPU finishes it
        reportStats();
        return published;
    }
}
// Points of the main display's mode: what a raylib window without the high-DPI flag can show.
uint32_t DisplayLines()
{
    CGDisplayModeRef mode = CGDisplayCopyDisplayMode(CGMainDisplayID());
    const uint32_t lines = mode ? static_cast<uint32_t>(CGDisplayModeGetHeight(mode)) : 0u;
    if (mode) CGDisplayModeRelease(mode);
    return lines;
}
void DestroyShared(const Api&) {}
} // namespace GSGL
