// See shared_present.h. This file uses the system OpenGL headers, so it must not include gs_gl.h.
#define GL_SILENCE_DEPRECATION 1
#include "shared_present.h"
#include "gs_shared_present.h"

#import <IOSurface/IOSurface.h>
#include <OpenGL/OpenGL.h>
#include <OpenGL/CGLIOSurface.h>
#include <OpenGL/gl3.h>

#include <array>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <mutex>

namespace {

struct Slot
{
    IOSurfaceRef surface = nullptr;
    id<MTLTexture> texture = nil;
    uint32_t width = 0, height = 0; // of the surface; the picture may be blank
    GSSharedPresent::Frame frame;
    // False while the GPU is still writing; set by the command buffer's completion handler.
    std::shared_ptr<std::atomic<bool>> ready = std::make_shared<std::atomic<bool>>(true);
};

std::mutex mutex;
std::array<Slot, 4> slots; // one on screen, the rest in flight
int reading = -1;          // the slot the host copied last; the renderer leaves it alone
uint64_t sequence = 0;
std::atomic<bool> captured{false}, active{false};

// Host context objects (main thread only).
GLuint rectangle = 0, picture = 0, readFbo = 0, drawFbo = 0;
uint32_t pictureW = 0, pictureH = 0;
uint64_t copied = 0;

// Copies the slot's IOSurface into the 2D texture raylib draws (GPU only). The bytes are RGBA in a surface that
// OpenGL reads as BGRA, so `picture` swaps red and blue back when sampled.
bool copyToPicture(const Slot& slot)
{
    CGLContextObj context = CGLGetCurrentContext();
    if (!context) return false;
    GLint oldRead = 0, oldDraw = 0, oldTexture = 0, oldRectangle = 0;
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &oldRead);
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &oldDraw);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &oldTexture);
    glGetIntegerv(GL_TEXTURE_BINDING_RECTANGLE, &oldRectangle);
    const GLboolean scissor = glIsEnabled(GL_SCISSOR_TEST);
    if (!rectangle) {
        glGenTextures(1, &rectangle);
        glGenFramebuffers(1, &readFbo);
        glGenFramebuffers(1, &drawFbo);
    }
    if (!picture || pictureW != slot.frame.width || pictureH != slot.frame.height) {
        if (picture) glDeleteTextures(1, &picture);
        glGenTextures(1, &picture);
        glBindTexture(GL_TEXTURE_2D, picture);
        pictureW = slot.frame.width;
        pictureH = slot.frame.height;
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, pictureW, pictureH, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_R, GL_BLUE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_B, GL_RED);
    }
    glBindTexture(GL_TEXTURE_RECTANGLE, rectangle);
    const CGLError error = CGLTexImageIOSurface2D(context, GL_TEXTURE_RECTANGLE, GL_RGBA8, slot.width, slot.height,
                                                  GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, slot.surface, 0);
    if (error == kCGLNoError) {
        glBindFramebuffer(GL_READ_FRAMEBUFFER, readFbo);
        glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_RECTANGLE, rectangle, 0);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, drawFbo);
        glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, picture, 0);
        if (scissor) glDisable(GL_SCISSOR_TEST);
        glBlitFramebuffer(0, 0, pictureW, pictureH, 0, 0, pictureW, pictureH, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        if (scissor) glEnable(GL_SCISSOR_TEST);
        glFlush();
    } else {
        std::fprintf(stderr, "[gs-present] CGLTexImageIOSurface2D failed: %s\n", CGLErrorString(error));
    }
    glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(oldRead));
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(oldDraw));
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(oldTexture));
    glBindTexture(GL_TEXTURE_RECTANGLE, static_cast<GLuint>(oldRectangle));
    return error == kCGLNoError;
}

} // namespace

namespace DisneySharedPresent {

bool available() { return captured.load(); }

void activate()
{
    if (!active.exchange(true))
        std::fprintf(stderr, "[gs-present] shared GPU textures active (IOSurface)\n");
}

bool publish(id<MTLDevice> device, id<MTLCommandBuffer> commands, id<MTLTexture> source, uint32_t width,
             uint32_t height, uint64_t renderSequence, uint32_t displayFbp, uint32_t sourceFbp, uint64_t vsyncTick)
{
    std::lock_guard<std::mutex> lock(mutex);
    int free = -1;
    for (int i = 0; i < static_cast<int>(slots.size()); ++i) {
        if (i == reading || !slots[i].ready->load()) continue;
        if (free < 0 || slots[i].frame.sequence < slots[free].frame.sequence) free = i;
    }
    if (free < 0) return false;
    Slot& slot = slots[free];
    if (source && (slot.width != width || slot.height != height)) {
        if (slot.surface) CFRelease(slot.surface);
        NSDictionary* properties = @{
            (id)kIOSurfaceWidth : @(width),
            (id)kIOSurfaceHeight : @(height),
            (id)kIOSurfaceBytesPerElement : @4,
            (id)kIOSurfacePixelFormat : @((uint32_t)'BGRA'),
        };
        slot.surface = IOSurfaceCreate((__bridge CFDictionaryRef)properties);
        MTLTextureDescriptor* d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
                                                                                     width:width
                                                                                    height:height
                                                                                 mipmapped:NO];
        d.storageMode = MTLStorageModeShared;
        slot.texture = slot.surface ? [device newTextureWithDescriptor:d iosurface:slot.surface plane:0] : nil;
        slot.width = slot.texture ? width : 0;
        slot.height = slot.texture ? height : 0;
        if (!slot.texture) {
            std::fprintf(stderr, "[gs-present] could not create a %ux%u IOSurface\n", width, height);
            return false;
        }
    }
    slot.frame = {};
    slot.frame.width = width;
    slot.frame.height = height;
    slot.frame.sequence = ++sequence;
    slot.frame.renderSequence = renderSequence;
    slot.frame.displayFbp = displayFbp;
    slot.frame.sourceFbp = sourceFbp;
    slot.frame.vsyncTick = vsyncTick;
    slot.frame.blank = !source;
    if (!source) return true;
    id<MTLBlitCommandEncoder> blit = [commands blitCommandEncoder];
    [blit copyFromTexture:source sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0)
               sourceSize:MTLSizeMake(width, height, 1) toTexture:slot.texture destinationSlice:0
         destinationLevel:0 destinationOrigin:MTLOriginMake(0, 0, 0)];
    [blit endEncoding];
    const std::shared_ptr<std::atomic<bool>> ready = slot.ready;
    ready->store(false);
    [commands addCompletedHandler:^(id<MTLCommandBuffer>) { ready->store(true); }];
    return true;
}

} // namespace DisneySharedPresent

namespace GSSharedPresent {

void CaptureHostContext()
{
    const char* value = std::getenv("PS2X_GS_DIRECT_PRESENT");
    captured.store(CGLGetCurrentContext() != nullptr && !(value && *value == '0'));
}

// Metal does not use the window's context, so there is nothing to give back.
void RestoreHostContext() {}

bool Active() { return active.load(); }

bool Acquire(Frame& frame)
{
    if (!Active()) return false;
    std::lock_guard<std::mutex> lock(mutex);
    int newest = -1;
    uint64_t latest = copied;
    for (int i = 0; i < static_cast<int>(slots.size()); ++i)
        if (slots[i].frame.sequence > latest && slots[i].ready->load()) {
            newest = i;
            latest = slots[i].frame.sequence;
        }
    if (newest >= 0 && (slots[newest].frame.blank || copyToPicture(slots[newest]))) {
        reading = newest;
        copied = latest;
    }
    if (reading < 0) return false;
    frame = slots[reading].frame;
    frame.texture = picture;
    return true;
}

void ShutdownHost()
{
    std::lock_guard<std::mutex> lock(mutex);
    active.store(false);
    captured.store(false);
    if (CGLGetCurrentContext() && rectangle) {
        glDeleteTextures(1, &rectangle);
        glDeleteTextures(1, &picture);
        glDeleteFramebuffers(1, &readFbo);
        glDeleteFramebuffers(1, &drawFbo);
        rectangle = picture = readFbo = drawFbo = 0;
        pictureW = pictureH = 0;
    }
    reading = -1;
}

} // namespace GSSharedPresent
