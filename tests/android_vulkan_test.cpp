// Draws the same synthetic GS batches with the software rasterizer and with the GPU renderer on this device's Vulkan
// driver and compares the pictures. No game and no game data involved (scripts/android/test-renderer.sh).
#include "ps2_runtime.h"
#include "gs_hw_backend.h"
#include "runtime/gs/gs_cpu_backend.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <vector>

const uint32_t g_ps2RecompiledFunctionTableBase = 0;
const uint32_t g_ps2RecompiledFunctionTableEnd = 0;
const uint32_t g_ps2RecompiledFunctionTableSlotCount = 0;
PS2Runtime::RecompiledFunction g_ps2RecompiledFunctionTable[1] = {};

namespace {

struct Case {
    const char* name;
    unsigned channelTolerance;
    unsigned maxDifferent; // pixels outside the tolerance that still pass (triangle edges)
};

const Case kCases[] = {
    {"flat sprite", 0, 0},          {"point RGBA texture", 0, 0},     {"linear RGBA texture", 2, 0},
    {"indexed PSMT8 texture", 0, 0}, {"framebuffer alpha bit", 0, 0}, {"alpha blend", 2, 0},
    {"subtractive blend", 2, 0},     {"fixed alpha blend", 2, 0},     {"flat triangle colour", 1, 96},
    {"depth test", 1, 96},           {"frame used as texture", 1, 0},
    {"destination alpha test", 0, 0}, {"wrapping blend", 2, 576}, // the software rasterizer ignores COLCLAMP: checked by value below
};

using Backends = std::vector<GSRasterBackend*>;

void quad(GSPrimitiveBatch& batch, float from, float to, uint8_t r, uint8_t g, uint8_t b, uint8_t a)
{
    batch.vertexCount = 2;
    batch.state.prim.type = static_cast<GSPrimType>(6);
    batch.vertices[0].x = batch.vertices[0].y = from;
    batch.vertices[1].x = batch.vertices[1].y = to;
    for (int i = 0; i < 2; ++i) {
        auto& v = batch.vertices[i];
        v.r = r; v.g = g; v.b = b; v.a = a; v.q = 1;
    }
}

void triangle(GSPrimitiveBatch& batch, float x0, float y0, float x1, float y1, float x2, float y2, uint32_t z)
{
    batch.vertexCount = 3;
    batch.state.prim.type = static_cast<GSPrimType>(3);
    const float x[3] = {x0, x1, x2}, y[3] = {y0, y1, y2};
    for (int i = 0; i < 3; ++i) {
        auto& v = batch.vertices[i];
        v.x = x[i]; v.y = y[i]; v.z = z; v.q = 1; v.a = 128;
    }
}

void run(unsigned test, const Backends& backends)
{
    GSPrimitiveBatch batch{};
    auto& s = batch.state;
    auto& c = s.context;
    s.prim.fst = true;
    s.colclamp = 1;
    s.textureWidth = s.textureHeight = 8;
    c.frame.fbw = 1;
    c.scissor.x1 = c.scissor.y1 = 63;
    c.zbuf.zmask = true;
    c.test = 0x30000;
    c.tex0.tbp0 = 0x1000; c.tex0.tbw = 1; c.tex0.tw = c.tex0.th = 3; c.tex0.tcc = 1; c.tex0.tfx = 1;
    s.texa.ta0 = s.texa.ta1 = 128;
    const auto submit = [&] { for (GSRasterBackend* b : backends) b->Submit(batch); };
    const auto texels = [&] {
        for (unsigned y = 0; y < 8; ++y)
            for (unsigned x = 0; x < 8; ++x)
                for (GSRasterBackend* b : backends)
                    b->WriteVram(0, 0x1000, 1, x, y, 0x80000000u | (x * 32u) | ((y * 32u) << 8) | (80u << 16));
    };

    quad(batch, 8, 56, 100, 150, 200, 128);
    batch.vertices[1].u = batch.vertices[1].v = 8u << 4;

    if (test >= 1 && test <= 3) {
        s.prim.tme = true;
        s.linearFilter = test == 2;
        texels();
    }
    if (test == 3) {
        c.tex0.psm = 0x13; c.tex0.cbp = 0x1800; c.tex0.cld = 1; c.tex0.csm = 1;
        s.texclut.cbw = 1;
        for (GSRasterBackend* b : backends) {
            for (unsigned x = 0; x < 256; ++x)
                b->WriteVram(0, 0x1800, 1, x, 0, 0x80400000u | (x & 255u) | (((255u - x) & 255u) << 8));
            for (unsigned y = 0; y < 8; ++y)
                for (unsigned x = 0; x < 8; ++x) b->WriteVram(0x13, 0x1000, 1, x, y, x + y * 8u);
            b->LoadClut(c.tex0, s.texclut);
        }
    }
    if (test == 4) {
        c.fba = 1;
        for (auto& v : batch.vertices) v.a = 0;
    }
    if (test >= 5 && test <= 7) { // an opaque picture first, then a second one blended over it
        submit();
        quad(batch, 20, 44, 220, 40, 90, 64);
        s.prim.abe = true;
        // ALPHA: A,B,C,D selectors two bits each, FIX in bits 32..39
        c.alpha = test == 5 ? 0x44u : test == 6 ? 0x42u : (0x64u | (32ull << 32));
    }
    if (test == 8) {
        triangle(batch, 4, 4, 60, 10, 20, 58, 0);
        batch.vertices[0].r = 255; batch.vertices[1].g = 255; batch.vertices[2].b = 255; // flat: the last vertex wins
    }
    if (test == 9) {
        c.zbuf.zmask = false;
        c.zbuf.zbp = 2;
        c.test = (1ull << 16) | (2ull << 17); // GEQUAL
        triangle(batch, 4, 4, 60, 4, 4, 60, 100);
        for (auto& v : batch.vertices) { v.r = 200; v.g = 10; v.b = 10; }
        submit();
        triangle(batch, 4, 4, 60, 60, 60, 4, 50); // behind: only visible where the first one is absent
        for (auto& v : batch.vertices) { v.r = 10; v.g = 200; v.b = 10; }
    }
    if (test == 10) { // draw, then sample the frame just drawn into another part of itself
        s.prim.tme = true;
        texels();
        quad(batch, 0, 32, 128, 128, 128, 128);
        batch.vertices[1].u = batch.vertices[1].v = 8u << 4;
        submit();
        c.tex0.tbp0 = 0; c.tex0.tw = c.tex0.th = 6;
        s.textureWidth = s.textureHeight = 64;
        quad(batch, 32, 64, 128, 128, 128, 128);
        batch.vertices[0].u = batch.vertices[0].v = 0;
        batch.vertices[1].u = batch.vertices[1].v = 32u << 4;
    }
    if (test == 11) { // alpha 128 stored, then a draw that only passes where bit 7 is set
        submit();
        c.test |= (1ull << 14) | (1ull << 15);
        for (auto& v : batch.vertices) { v.r = 20; v.g = 240; v.b = 40; }
    }
    if (test == 12) { // COLCLAMP off: the blend is computed in the shader from the pixel underneath
        submit();
        quad(batch, 20, 44, 220, 140, 190, 128);
        batch.vertices[0].r = 90; // not one colour, so the blend constant shortcut does not apply
        s.prim.abe = true;
        s.colclamp = 0;
        c.alpha = 0x48; // Cs*As + Cd
    }
    submit();
    if (test == 4) { // observe the stored bit 7 through a destination-alpha-tested second draw
        c.fba = 0;
        c.test |= (1ull << 14) | (1ull << 15);
        for (auto& v : batch.vertices) { v.r = 20; v.g = 240; v.b = 40; v.a = 128; }
        submit();
    }
}

} // namespace

int main()
{
    setenv("PS2X_GS_HW_SCALE", "1", 1);
    setenv("PS2X_GS_HW_VSCALE", "1", 1);
    unsigned failures = 0;
    for (unsigned test = 0; test < sizeof(kCases) / sizeof(kCases[0]); ++test) {
        std::vector<uint8_t> cpuMemory(4u * 1024u * 1024u), gpuMemory(cpuMemory.size());
        GSCpuBackend cpu;
        GSHwBackend gpu;
        cpu.Initialize(cpuMemory.data(), static_cast<uint32_t>(cpuMemory.size()));
        gpu.Initialize(gpuMemory.data(), static_cast<uint32_t>(gpuMemory.size()));
        run(test, {&cpu, &gpu});
        GSPresentationRequest request{};
        request.pmode = 1;
        request.smode2 = 3;
        request.dispfb1 = 1ull << 9;
        request.display1 = (63ull << 32) | (63ull << 44);
        const auto a = cpu.Present(request), b = gpu.Present(request);
        if (!a || !b || a.width != 64 || b.width != 64 || a.height != 64 || b.height != 64) {
            std::cout << kCases[test].name << ": no picture\n";
            ++failures;
            continue;
        }
        unsigned different = 0, worst = 0, drawn = 0, first = ~0u;
        for (unsigned y = 0; y < 64; ++y)
            for (unsigned x = 0; x < 64; ++x) {
                bool off = false;
                for (unsigned channel = 0; channel < 3; ++channel) {
                    const unsigned at = (y * 640u + x) * 4u + channel;
                    const unsigned delta = static_cast<unsigned>(std::abs(int(a.pixels[at]) - int(b.pixels[at])));
                    off |= delta > kCases[test].channelTolerance;
                    worst = std::max(worst, delta);
                    drawn += b.pixels[at] != 0;
                }
                if (off && first == ~0u) first = y * 64 + x;
                different += off;
            }
        bool ok = different <= kCases[test].maxDifferent && drawn != 0;
        if (test == 12) { // (220,140,190) added to (100,150,200) and wrapped to 8 bits
            const unsigned at = (32u * 640u + 32u) * 4u;
            ok = ok && b.pixels[at] == 64 && b.pixels[at + 1] == 34 && b.pixels[at + 2] == 134;
        }
        std::cout << (ok ? "ok   " : "FAIL ") << kCases[test].name << ": differing pixels=" << different
                  << " worst channel error=" << worst;
        if (!ok && first != ~0u) {
            const unsigned at = ((first / 64) * 640u + first % 64) * 4u;
            std::cout << " first at (" << first % 64 << ',' << first / 64 << ") software="
                      << int(a.pixels[at]) << ',' << int(a.pixels[at + 1]) << ',' << int(a.pixels[at + 2])
                      << " vulkan=" << int(b.pixels[at]) << ',' << int(b.pixels[at + 1]) << ',' << int(b.pixels[at + 2]);
        }
        std::cout << std::endl;
        failures += !ok;
    }
    std::cout << (failures ? "FAIL" : "PASS") << ": " << failures << " case(s) failed" << std::endl;
    return failures ? 1 : 0;
}
