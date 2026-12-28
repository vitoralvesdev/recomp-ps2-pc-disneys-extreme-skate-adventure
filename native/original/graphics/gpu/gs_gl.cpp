// GOW-Port: adaptado de Taylor N. Albarnaz / LightVelox (GPL-3.0).
// Origen: PS2Recomp sotc-port, ac9efa070638ad3b3accd284de6f898d5ab271d1.
#include "gs_gl.h"
#include "gs_shared_present.h"

#include <array>
#include <atomic>
#include <clocale>
#include <cstdlib>
#include <cstdio>
#include <mutex>
#include <string_view>
#include <cstring>
#include <unordered_map>
#include <vector>

// GOW-Port: presentación compartida (PS2X_GS_DIRECT_PRESENT, activa por defecto): el contexto del GS comparte
// texturas con el de la ventana y entrega cada cuadro como textura, sin leerlo a la RAM. Los huecos, los fences y la
// carga de las funciones de GL son comunes; la captura del contexto de la ventana y la creación de los contextos
// dependen de la plataforma (WGL en Windows, GLFW en Linux).
namespace
{
    struct SharedSlot
    {
        GSSharedPresent::Frame frame;
        GSGL::GLsync produced = nullptr;
        GSGL::GLsync consumed = nullptr;
        GSGL::GLuint hashBuffer = 0;
        GSGL::GLuint hashDeviceBuffer = 0;
        const uint32_t *hash = nullptr;
        bool reading = false;
    };

    std::mutex s_sharedMutex;
    // Disney: four are enough (one on screen, the rest in flight); eight 4K pictures held 330 MB of video memory.
    std::array<SharedSlot, 4> s_sharedSlots;
    GSGL::Api s_hostApi;
    int s_readingSlot = -1;
    uint64_t s_sharedSequence = 0;
    std::atomic<bool> s_sharedActive{false};

    bool completed(const GSGL::Api &gl, GSGL::GLsync fence)
    {
        if (!fence)
            return true;
        const auto status = gl.ClientWaitSync(fence, 0u, 0u);
        return status == GSGL::kAlreadySignaled || status == GSGL::kConditionSatisfied;
    }

    void releaseReading()
    {
        if (s_readingSlot < 0)
            return;
        SharedSlot &slot = s_sharedSlots[s_readingSlot];
        slot.consumed = s_hostApi.FenceSync(GSGL::kSyncGpuCommandsComplete, 0u);
        s_hostApi.Flush();
        slot.reading = false;
        s_readingSlot = -1;
    }

    // GOW-Port: false = presentación por la RAM (lectura y subida de cada cuadro).
    bool directPresentEnabled()
    {
        const char *value = std::getenv("PS2X_GS_DIRECT_PRESENT");
        return !(value && *value == '0');
    }

    using ProcLoader = void *(*)(const char *);

    template <typename T>
    bool loadWith(ProcLoader proc, T &target, const char *name, std::string &missing)
    {
        target = reinterpret_cast<T>(proc(name));
        if (!target)
        {
            missing += missing.empty() ? name : std::string(", ") + name;
            return false;
        }
        return true;
    }

    // Funciones que necesita la ventana para esperar y señalar los fences de los huecos compartidos.
    bool loadHostApi(ProcLoader proc, GSGL::Api &api, std::string &missing)
    {
        loadWith(proc, api.FenceSync, "glFenceSync", missing);
        loadWith(proc, api.ClientWaitSync, "glClientWaitSync", missing);
        loadWith(proc, api.DeleteSync, "glDeleteSync", missing);
        loadWith(proc, api.Flush, "glFlush", missing);
        return missing.empty();
    }

    // ---- redundant state filter ----------------------------------------------------------------------------------------
    // The renderer sets the whole pipeline (about sixty calls: enables, masks, blend, viewport, scissor and every uniform)
    // for each batch, and consecutive batches mostly repeat the previous values. Each call costs the driver a state
    // validation even when nothing changes, and on this thread (the GPU worker) that CPU time is what limits the frame
    // rate, not the graphics card. The wrappers below remember the last value set per thread and skip repeats.
    //
    // Only state private to the GS context is filtered. Texture parameters are not: texture objects are shared with the
    // window's context, which may change them behind this thread's back (draw() keeps its own record for the textures that
    // only the renderer touches). Bindings (framebuffer, vertex array, array buffer, the 2D texture of each unit, the
    // program and the active unit) ARE context state: no other context can change them, and this Api is only used by the
    // thread that has the GS context current (the window thread has its own Api). Every Delete* of a name that may be bound
    // updates the record, because deleting a bound object unbinds it. Every place that can make another context current
    // (Create, MakeWorkerCurrent) bumps the epoch, which drops all remembered values.
    // DISNEY_GL_STATE_FILTER=0 turns the filter off.
    namespace StateFilter
    {
        using namespace GSGL;
        struct Original
        {
            void (*Enable)(GLenum) = nullptr;
            void (*Disable)(GLenum) = nullptr;
            void (*DepthFunc)(GLenum) = nullptr;
            void (*DepthMask)(GLboolean) = nullptr;
            void (*ColorMask)(GLboolean, GLboolean, GLboolean, GLboolean) = nullptr;
            void (*BlendEquationSeparate)(GLenum, GLenum) = nullptr;
            void (*BlendFuncSeparate)(GLenum, GLenum, GLenum, GLenum) = nullptr;
            void (*BlendColor)(float, float, float, float) = nullptr;
            void (*Viewport)(GLint, GLint, GLsizei, GLsizei) = nullptr;
            void (*Scissor)(GLint, GLint, GLsizei, GLsizei) = nullptr;
            void (*UseProgram)(GLuint) = nullptr;
            void (*LinkProgram)(GLuint) = nullptr;
            void (*ProgramBinary)(GLuint, GLenum, const void *, GLsizei) = nullptr;
            void (*DeleteProgram)(GLuint) = nullptr;
            void (*Uniform1i)(GLint, GLint) = nullptr;
            void (*Uniform1f)(GLint, float) = nullptr;
            void (*Uniform2f)(GLint, float, float) = nullptr;
            void (*Uniform4f)(GLint, float, float, float, float) = nullptr;
            void (*Uniform4i)(GLint, GLint, GLint, GLint, GLint) = nullptr;
            void (*Uniform1ui)(GLint, GLuint) = nullptr;
            void (*Uniform4ui)(GLint, GLuint, GLuint, GLuint, GLuint) = nullptr;
            void (*Uniform1uiv)(GLint, GLsizei, const GLuint *) = nullptr;
            void (*ActiveTexture)(GLenum) = nullptr;
            void (*BindTexture)(GLenum, GLuint) = nullptr;
            void (*DeleteTextures)(GLsizei, const GLuint *) = nullptr;
            void (*BindFramebuffer)(GLenum, GLuint) = nullptr;
            void (*DeleteFramebuffers)(GLsizei, const GLuint *) = nullptr;
            void (*BindVertexArray)(GLuint) = nullptr;
            void (*DeleteVertexArrays)(GLsizei, const GLuint *) = nullptr;
            void (*BindBuffer)(GLenum, GLuint) = nullptr;
            void (*DeleteBuffers)(GLsizei, const GLuint *) = nullptr;
        };
        Original orig;
        constexpr GLenum kFirstTextureUnit = 0x84C0; // GL_TEXTURE0
        constexpr GLenum kArrayBufferTarget = 0x8892; // GL_ARRAY_BUFFER
        constexpr int kTrackedUnits = 16;
        constexpr GLuint kUnknownName = 0xFFFFFFFFu;
        std::atomic<uint32_t> epoch{1};

        struct Slot
        {
            uint32_t kind = 0; // 0 = never set since the last reset
            uint32_t v[4] = {};
        };
        struct Thread
        {
            uint32_t epoch = 0;
            struct Cap
            {
                GLenum cap;
                int8_t on;
            };
            Cap caps[16];
            int capCount = 0;
            GLenum depthFunc = 0;
            int8_t depthMask = -1;
            uint8_t colorMask[4] = {2, 2, 2, 2};
            GLenum blendEq[2] = {0, 0};
            GLenum blendFunc[4] = {0, 0, 0, 0};
            uint32_t blendColor[4] = {0, 0, 0, 0};
            bool blendColorSet = false;
            int32_t viewport[4] = {};
            bool viewportSet = false;
            int32_t scissor[4] = {};
            bool scissorSet = false;
            GLuint program = 0;
            bool programSet = false;
            GLenum activeUnit = 0; // 0 = unknown
            GLuint tex2D[kTrackedUnits];
            GLuint fbo = kUnknownName, vao = kUnknownName, arrayBuffer = kUnknownName;
            std::vector<Slot> *slots = nullptr;
            std::unordered_map<GLuint, std::vector<Slot>> uniforms;

            void reset()
            {
                programSet = false;
                activeUnit = 0;
                for (GLuint &name : tex2D)
                    name = kUnknownName;
                fbo = vao = arrayBuffer = kUnknownName;
                capCount = 0;
                depthFunc = 0;
                depthMask = -1;
                for (auto &m : colorMask)
                    m = 2;
                blendEq[0] = blendEq[1] = 0;
                blendFunc[0] = blendFunc[1] = blendFunc[2] = blendFunc[3] = 0;
                blendColorSet = viewportSet = scissorSet = false;
                program = 0;
                slots = nullptr;
                uniforms.clear();
            }
        };
        bool enabled()
        {
            static const bool on = []
            {
                const char *value = std::getenv("DISNEY_GL_STATE_FILTER");
                return !(value && *value == '0');
            }();
            return on;
        }
        Thread &state()
        {
            thread_local Thread t;
            const uint32_t now = epoch.load(std::memory_order_relaxed);
            if (t.epoch != now)
            {
                t.reset();
                t.epoch = now;
            }
            return t;
        }
        void invalidate() { epoch.fetch_add(1, std::memory_order_relaxed); }

        void setCap(GLenum cap, bool on, void (*call)(GLenum))
        {
            Thread &t = state();
            for (int i = 0; i < t.capCount; ++i)
                if (t.caps[i].cap == cap)
                {
                    if (t.caps[i].on == (on ? 1 : 0))
                        return;
                    t.caps[i].on = on ? 1 : 0;
                    call(cap);
                    return;
                }
            if (t.capCount < 16)
                t.caps[t.capCount++] = {cap, static_cast<int8_t>(on ? 1 : 0)};
            call(cap);
        }
        void fEnable(GLenum cap) { setCap(cap, true, orig.Enable); }
        void fDisable(GLenum cap) { setCap(cap, false, orig.Disable); }
        void fDepthFunc(GLenum f)
        {
            Thread &t = state();
            if (t.depthFunc == f)
                return;
            t.depthFunc = f;
            orig.DepthFunc(f);
        }
        void fDepthMask(GLboolean m)
        {
            Thread &t = state();
            if (t.depthMask == static_cast<int8_t>(m ? 1 : 0))
                return;
            t.depthMask = m ? 1 : 0;
            orig.DepthMask(m);
        }
        void fColorMask(GLboolean r, GLboolean g, GLboolean b, GLboolean a)
        {
            Thread &t = state();
            const uint8_t v[4] = {static_cast<uint8_t>(r ? 1 : 0), static_cast<uint8_t>(g ? 1 : 0), static_cast<uint8_t>(b ? 1 : 0),
                                  static_cast<uint8_t>(a ? 1 : 0)};
            if (std::memcmp(t.colorMask, v, 4) == 0)
                return;
            std::memcpy(t.colorMask, v, 4);
            orig.ColorMask(r, g, b, a);
        }
        void fBlendEquationSeparate(GLenum rgb, GLenum alpha)
        {
            Thread &t = state();
            if (t.blendEq[0] == rgb && t.blendEq[1] == alpha)
                return;
            t.blendEq[0] = rgb;
            t.blendEq[1] = alpha;
            orig.BlendEquationSeparate(rgb, alpha);
        }
        void fBlendFuncSeparate(GLenum a, GLenum b, GLenum c, GLenum d)
        {
            Thread &t = state();
            if (t.blendFunc[0] == a && t.blendFunc[1] == b && t.blendFunc[2] == c && t.blendFunc[3] == d)
                return;
            t.blendFunc[0] = a;
            t.blendFunc[1] = b;
            t.blendFunc[2] = c;
            t.blendFunc[3] = d;
            orig.BlendFuncSeparate(a, b, c, d);
        }
        void fBlendColor(float r, float g, float b, float a)
        {
            Thread &t = state();
            uint32_t v[4];
            std::memcpy(&v[0], &r, 4);
            std::memcpy(&v[1], &g, 4);
            std::memcpy(&v[2], &b, 4);
            std::memcpy(&v[3], &a, 4);
            if (t.blendColorSet && std::memcmp(t.blendColor, v, 16) == 0)
                return;
            t.blendColorSet = true;
            std::memcpy(t.blendColor, v, 16);
            orig.BlendColor(r, g, b, a);
        }
        void fViewport(GLint x, GLint y, GLsizei w, GLsizei h)
        {
            Thread &t = state();
            const int32_t v[4] = {x, y, w, h};
            if (t.viewportSet && std::memcmp(t.viewport, v, 16) == 0)
                return;
            t.viewportSet = true;
            std::memcpy(t.viewport, v, 16);
            orig.Viewport(x, y, w, h);
        }
        void fScissor(GLint x, GLint y, GLsizei w, GLsizei h)
        {
            Thread &t = state();
            const int32_t v[4] = {x, y, w, h};
            if (t.scissorSet && std::memcmp(t.scissor, v, 16) == 0)
                return;
            t.scissorSet = true;
            std::memcpy(t.scissor, v, 16);
            orig.Scissor(x, y, w, h);
        }
        void fUseProgram(GLuint program)
        {
            Thread &t = state();
            const bool same = t.programSet && t.program == program;
            t.program = program;
            t.programSet = true;
            t.slots = program ? &t.uniforms[program] : nullptr; // the program decides which uniforms the cache holds
            if (!same)
                orig.UseProgram(program);
        }
        void forgetProgram(GLuint program)
        {
            Thread &t = state();
            if (t.program == program)
            {
                t.slots = nullptr;
                t.programSet = false; // relinked or deleted while current: the next UseProgram is a real call
            }
            t.uniforms.erase(program);
            if (t.program == program && program)
                t.slots = &t.uniforms[program];
        }
        void fLinkProgram(GLuint program)
        {
            forgetProgram(program);
            orig.LinkProgram(program);
            invalidate(); // other threads may hold values for the old link
        }
        void fProgramBinary(GLuint program, GLenum format, const void *binary, GLsizei length)
        {
            forgetProgram(program);
            orig.ProgramBinary(program, format, binary, length);
            invalidate();
        }
        void fDeleteProgram(GLuint program)
        {
            forgetProgram(program);
            orig.DeleteProgram(program);
            invalidate();
        }
        // true = the same value is already set for this location of the current program
        bool sameUniform(GLint location, uint32_t kind, const uint32_t *value)
        {
            Thread &t = state();
            if (location < 0 || !t.slots || location > 4096)
                return false;
            std::vector<Slot> &slots = *t.slots;
            if (slots.size() <= static_cast<size_t>(location))
                slots.resize(static_cast<size_t>(location) + 16u);
            Slot &slot = slots[static_cast<size_t>(location)];
            const size_t words = kind == 1 || kind == 2 ? 1u : kind == 3 ? 2u : 4u;
            if (slot.kind == kind && std::memcmp(slot.v, value, words * 4u) == 0)
                return true;
            slot.kind = kind;
            std::memcpy(slot.v, value, words * 4u);
            return false;
        }
        void fUniform1i(GLint l, GLint x)
        {
            const uint32_t v[1] = {static_cast<uint32_t>(x)};
            if (!sameUniform(l, 1, v))
                orig.Uniform1i(l, x);
        }
        void fUniform1f(GLint l, float x)
        {
            uint32_t v[1];
            std::memcpy(v, &x, 4);
            if (!sameUniform(l, 2, v))
                orig.Uniform1f(l, x);
        }
        void fUniform2f(GLint l, float x, float y)
        {
            uint32_t v[2];
            std::memcpy(&v[0], &x, 4);
            std::memcpy(&v[1], &y, 4);
            if (!sameUniform(l, 3, v))
                orig.Uniform2f(l, x, y);
        }
        void fUniform4f(GLint l, float x, float y, float z, float w)
        {
            uint32_t v[4];
            std::memcpy(&v[0], &x, 4);
            std::memcpy(&v[1], &y, 4);
            std::memcpy(&v[2], &z, 4);
            std::memcpy(&v[3], &w, 4);
            if (!sameUniform(l, 4, v))
                orig.Uniform4f(l, x, y, z, w);
        }
        void fUniform4i(GLint l, GLint x, GLint y, GLint z, GLint w)
        {
            const uint32_t v[4] = {static_cast<uint32_t>(x), static_cast<uint32_t>(y), static_cast<uint32_t>(z), static_cast<uint32_t>(w)};
            if (!sameUniform(l, 5, v))
                orig.Uniform4i(l, x, y, z, w);
        }
        // unsigned uniforms (compute programs) are not cached; they only make sure nothing stale survives
        void fUniform1ui(GLint l, GLuint x)
        {
            state().uniforms.clear();
            state().slots = state().program ? &state().uniforms[state().program] : nullptr;
            orig.Uniform1ui(l, x);
        }
        void fUniform4ui(GLint l, GLuint x, GLuint y, GLuint z, GLuint w)
        {
            state().uniforms.clear();
            state().slots = state().program ? &state().uniforms[state().program] : nullptr;
            orig.Uniform4ui(l, x, y, z, w);
        }
        void fUniform1uiv(GLint l, GLsizei count, const GLuint *values)
        {
            state().uniforms.clear();
            state().slots = state().program ? &state().uniforms[state().program] : nullptr;
            orig.Uniform1uiv(l, count, values);
        }

        // ---- bindings -----------------------------------------------------------------------------------------------
        int unitIndex(const Thread &t)
        {
            if (t.activeUnit < kFirstTextureUnit || t.activeUnit - kFirstTextureUnit >= static_cast<GLenum>(kTrackedUnits))
                return -1;
            return static_cast<int>(t.activeUnit - kFirstTextureUnit);
        }
        void fActiveTexture(GLenum unit)
        {
            Thread &t = state();
            if (t.activeUnit == unit)
                return;
            t.activeUnit = unit;
            orig.ActiveTexture(unit);
        }
        void fBindTexture(GLenum target, GLuint texture)
        {
            Thread &t = state();
            const int unit = unitIndex(t);
            if (target == kTexture2D && unit >= 0)
            {
                if (t.tex2D[unit] == texture)
                    return;
                t.tex2D[unit] = texture;
            }
            orig.BindTexture(target, texture);
        }
        void fDeleteTextures(GLsizei count, const GLuint *names)
        {
            Thread &t = state();
            for (GLsizei i = 0; i < count; ++i)
                for (GLuint &bound : t.tex2D)
                    if (bound == names[i])
                        bound = 0; // deleting a bound texture binds texture 0 in its place
            orig.DeleteTextures(count, names);
        }
        void fBindFramebuffer(GLenum target, GLuint framebuffer)
        {
            Thread &t = state();
            if (target == kFramebuffer)
            {
                if (t.fbo == framebuffer)
                    return;
                t.fbo = framebuffer;
            }
            else
                t.fbo = kUnknownName; // a READ or DRAW only binding leaves the combined one unknown
            orig.BindFramebuffer(target, framebuffer);
        }
        void fDeleteFramebuffers(GLsizei count, const GLuint *names)
        {
            Thread &t = state();
            for (GLsizei i = 0; i < count; ++i)
                if (t.fbo == names[i])
                    t.fbo = 0;
            orig.DeleteFramebuffers(count, names);
        }
        void fBindVertexArray(GLuint array)
        {
            Thread &t = state();
            if (t.vao == array)
                return;
            t.vao = array;
            orig.BindVertexArray(array);
        }
        void fDeleteVertexArrays(GLsizei count, const GLuint *names)
        {
            Thread &t = state();
            for (GLsizei i = 0; i < count; ++i)
                if (t.vao == names[i])
                    t.vao = 0;
            orig.DeleteVertexArrays(count, names);
        }
        void fBindBuffer(GLenum target, GLuint buffer)
        {
            Thread &t = state();
            if (target == kArrayBufferTarget)
            {
                if (t.arrayBuffer == buffer)
                    return;
                t.arrayBuffer = buffer;
            }
            orig.BindBuffer(target, buffer);
        }
        void fDeleteBuffers(GLsizei count, const GLuint *names)
        {
            Thread &t = state();
            for (GLsizei i = 0; i < count; ++i)
                if (t.arrayBuffer == names[i])
                    t.arrayBuffer = 0;
            orig.DeleteBuffers(count, names);
        }

        void install(Api &a)
        {
            invalidate();
            if (!enabled() || !a.Enable || !a.Uniform1i || !a.UseProgram)
                return;
            if (!orig.Enable) // first context: remember the driver's own entry points
            {
                orig.Enable = a.Enable;
                orig.Disable = a.Disable;
                orig.DepthFunc = a.DepthFunc;
                orig.DepthMask = a.DepthMask;
                orig.ColorMask = a.ColorMask;
                orig.BlendEquationSeparate = a.BlendEquationSeparate;
                orig.BlendFuncSeparate = a.BlendFuncSeparate;
                orig.BlendColor = a.BlendColor;
                orig.Viewport = a.Viewport;
                orig.Scissor = a.Scissor;
                orig.UseProgram = a.UseProgram;
                orig.LinkProgram = a.LinkProgram;
                orig.ProgramBinary = a.ProgramBinary;
                orig.DeleteProgram = a.DeleteProgram;
                orig.Uniform1i = a.Uniform1i;
                orig.Uniform1f = a.Uniform1f;
                orig.Uniform2f = a.Uniform2f;
                orig.Uniform4f = a.Uniform4f;
                orig.Uniform4i = a.Uniform4i;
                orig.Uniform1ui = a.Uniform1ui;
                orig.Uniform4ui = a.Uniform4ui;
                orig.Uniform1uiv = a.Uniform1uiv;
                orig.ActiveTexture = a.ActiveTexture;
                orig.BindTexture = a.BindTexture;
                orig.DeleteTextures = a.DeleteTextures;
                orig.BindFramebuffer = a.BindFramebuffer;
                orig.DeleteFramebuffers = a.DeleteFramebuffers;
                orig.BindVertexArray = a.BindVertexArray;
                orig.DeleteVertexArrays = a.DeleteVertexArrays;
                orig.BindBuffer = a.BindBuffer;
                orig.DeleteBuffers = a.DeleteBuffers;
            }
            // not installed when the classic raster entry points are incomplete (the filter needs all of them)
            if (!orig.Disable || !orig.DepthFunc || !orig.DepthMask || !orig.ColorMask || !orig.BlendEquationSeparate ||
                !orig.BlendFuncSeparate || !orig.BlendColor || !orig.Viewport || !orig.Scissor || !orig.Uniform1f ||
                !orig.Uniform2f || !orig.Uniform4f || !orig.Uniform4i || !orig.ActiveTexture || !orig.BindTexture || !orig.DeleteTextures ||
                !orig.BindFramebuffer || !orig.DeleteFramebuffers || !orig.BindVertexArray || !orig.DeleteVertexArrays || !orig.BindBuffer ||
                !orig.DeleteBuffers)
                return;
            a.Enable = fEnable;
            a.Disable = fDisable;
            a.DepthFunc = fDepthFunc;
            a.DepthMask = fDepthMask;
            a.ColorMask = fColorMask;
            a.BlendEquationSeparate = fBlendEquationSeparate;
            a.BlendFuncSeparate = fBlendFuncSeparate;
            a.BlendColor = fBlendColor;
            a.Viewport = fViewport;
            a.Scissor = fScissor;
            a.UseProgram = fUseProgram;
            a.LinkProgram = fLinkProgram;
            a.ProgramBinary = fProgramBinary;
            a.DeleteProgram = fDeleteProgram;
            a.Uniform1i = fUniform1i;
            a.Uniform1f = fUniform1f;
            a.Uniform2f = fUniform2f;
            a.Uniform4f = fUniform4f;
            a.Uniform4i = fUniform4i;
            a.Uniform1ui = fUniform1ui;
            a.Uniform4ui = fUniform4ui;
            a.Uniform1uiv = fUniform1uiv;
            a.ActiveTexture = fActiveTexture;
            a.BindTexture = fBindTexture;
            a.DeleteTextures = fDeleteTextures;
            a.BindFramebuffer = fBindFramebuffer;
            a.DeleteFramebuffers = fDeleteFramebuffers;
            a.BindVertexArray = fBindVertexArray;
            a.DeleteVertexArrays = fDeleteVertexArrays;
            a.BindBuffer = fBindBuffer;
            a.DeleteBuffers = fDeleteBuffers;
        }
    }

    // Todas las funciones del contexto del GS; missing recoge solo las obligatorias.
    void loadContextApi(ProcLoader proc, GSGL::Api &a, std::string &missing)
    {
        const auto load = [proc](auto &target, const char *name, std::string &list) { return loadWith(proc, target, name, list); };
        load(a.GenBuffers, "glGenBuffers", missing);
        load(a.DeleteBuffers, "glDeleteBuffers", missing);
        load(a.BindBuffer, "glBindBuffer", missing);
        load(a.BufferData, "glBufferData", missing);
        load(a.BufferSubData, "glBufferSubData", missing);
        load(a.GetBufferSubData, "glGetBufferSubData", missing);
        load(a.BindBufferBase, "glBindBufferBase", missing);
        load(a.BindBufferRange, "glBindBufferRange", missing);
        load(a.ClearBufferData, "glClearBufferData", missing);
        load(a.CopyBufferSubData, "glCopyBufferSubData", missing);
        load(a.BufferStorage, "glBufferStorage", missing);
        load(a.MapBufferRange, "glMapBufferRange", missing);
        load(a.UnmapBuffer, "glUnmapBuffer", missing);
        load(a.GenQueries, "glGenQueries", missing);
        load(a.DeleteQueries, "glDeleteQueries", missing);
        load(a.BeginQuery, "glBeginQuery", missing);
        load(a.EndQuery, "glEndQuery", missing);
        load(a.GetQueryObjectui64v, "glGetQueryObjectui64v", missing);
        load(a.QueryCounter, "glQueryCounter", missing);
        load(a.CreateShader, "glCreateShader", missing);
        load(a.ShaderSource, "glShaderSource", missing);
        load(a.CompileShader, "glCompileShader", missing);
        load(a.GetShaderiv, "glGetShaderiv", missing);
        load(a.GetShaderInfoLog, "glGetShaderInfoLog", missing);
        load(a.DeleteShader, "glDeleteShader", missing);
        load(a.CreateProgram, "glCreateProgram", missing);
        load(a.AttachShader, "glAttachShader", missing);
        load(a.LinkProgram, "glLinkProgram", missing);
        load(a.GetProgramiv, "glGetProgramiv", missing);
        load(a.GetProgramInfoLog, "glGetProgramInfoLog", missing);
        load(a.ProgramParameteri, "glProgramParameteri", missing);
        load(a.GetProgramBinary, "glGetProgramBinary", missing);
        load(a.ProgramBinary, "glProgramBinary", missing);
        load(a.DeleteProgram, "glDeleteProgram", missing);
        load(a.UseProgram, "glUseProgram", missing);
        load(a.GetUniformLocation, "glGetUniformLocation", missing);
        load(a.Uniform1ui, "glUniform1ui", missing);
        load(a.Uniform4ui, "glUniform4ui", missing);
        load(a.Uniform1uiv, "glUniform1uiv", missing);
        load(a.DispatchCompute, "glDispatchCompute", missing);
        load(a.MemBarrier, "glMemoryBarrier", missing);
        load(a.FenceSync, "glFenceSync", missing);
        load(a.ClientWaitSync, "glClientWaitSync", missing);
        load(a.DeleteSync, "glDeleteSync", missing);
        load(a.Finish, "glFinish", missing);
        load(a.Flush, "glFlush", missing);
        load(a.GetError, "glGetError", missing);
        load(a.GetString, "glGetString", missing);
        load(a.GenTextures, "glGenTextures", missing);
        load(a.DeleteTextures, "glDeleteTextures", missing);
        load(a.BindTexture, "glBindTexture", missing);
        load(a.TexParameteri, "glTexParameteri", missing);
        load(a.TexImage2D, "glTexImage2D", missing);
        load(a.TexSubImage2D, "glTexSubImage2D", missing);

        std::string graphicsMissing;
        load(a.GenFramebuffers, "glGenFramebuffers", graphicsMissing);
        load(a.DeleteFramebuffers, "glDeleteFramebuffers", graphicsMissing);
        load(a.BindFramebuffer, "glBindFramebuffer", graphicsMissing);
        load(a.FramebufferParameteri, "glFramebufferParameteri", graphicsMissing);
        load(a.Viewport, "glViewport", graphicsMissing);
        load(a.DrawArrays, "glDrawArrays", graphicsMissing);
        load(a.GenVertexArrays, "glGenVertexArrays", graphicsMissing);
        load(a.DeleteVertexArrays, "glDeleteVertexArrays", graphicsMissing);
        load(a.BindVertexArray, "glBindVertexArray", graphicsMissing);
        load(a.Enable, "glEnable", graphicsMissing);
        load(a.Disable, "glDisable", graphicsMissing);
        std::string hwMissing;
        load(a.ActiveTexture, "glActiveTexture", hwMissing);
        load(a.FramebufferTexture2D, "glFramebufferTexture2D", hwMissing);
        load(a.CheckFramebufferStatus, "glCheckFramebufferStatus", hwMissing);
        load(a.BlendFuncSeparate, "glBlendFuncSeparate", hwMissing);
        load(a.BlendEquationSeparate, "glBlendEquationSeparate", hwMissing);
        load(a.BlendColor, "glBlendColor", hwMissing);
        load(a.ColorMask, "glColorMask", hwMissing);
        load(a.DepthMask, "glDepthMask", hwMissing);
        load(a.DepthFunc, "glDepthFunc", hwMissing);
        load(a.ClearColor, "glClearColor", hwMissing);
        load(a.ClearDepth, "glClearDepth", hwMissing);
        load(a.Clear, "glClear", hwMissing);
        load(a.Scissor, "glScissor", hwMissing);
        load(a.Uniform1i, "glUniform1i", hwMissing);
        load(a.Uniform1f, "glUniform1f", hwMissing);
        load(a.Uniform2f, "glUniform2f", hwMissing);
        load(a.Uniform4f, "glUniform4f", hwMissing);
        load(a.Uniform4i, "glUniform4i", hwMissing);
        load(a.VertexAttribPointer, "glVertexAttribPointer", hwMissing);
        load(a.VertexAttribIPointer, "glVertexAttribIPointer", hwMissing);
        load(a.EnableVertexAttribArray, "glEnableVertexAttribArray", hwMissing);
        load(a.DrawBuffers, "glDrawBuffers", hwMissing);
        load(a.ReadPixels, "glReadPixels", hwMissing);
        load(a.BlitFramebuffer, "glBlitFramebuffer", hwMissing);
        load(a.PixelStorei, "glPixelStorei", hwMissing);
        load(a.TextureBarrier, "glTextureBarrier", hwMissing);
        std::string copyMissing;
        load(a.CopyImageSubData, "glCopyImageSubData", copyMissing);
        a.hwRaster = graphicsMissing.empty() && hwMissing.empty();
        if (!a.hwRaster)
            std::fprintf(stderr, "[gs-gl] classic raster entry points missing: %s (graphics=%d)\n", hwMissing.c_str(), graphicsMissing.empty() ? 1 : 0);
        std::string parallelMissing;
        load(a.MaxShaderCompilerThreads, "glMaxShaderCompilerThreadsARB", parallelMissing);
        if (!a.MaxShaderCompilerThreads)
            load(a.MaxShaderCompilerThreads, "glMaxShaderCompilerThreadsKHR", parallelMissing);
        a.graphics = graphicsMissing.empty();
        if (a.hwRaster)
            StateFilter::install(a);
    }
}

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace
{
    constexpr int kContextMajorVersion = 0x2091;
    constexpr int kContextMinorVersion = 0x2092;
    constexpr int kContextFlags = 0x2094;
    constexpr int kContextProfileMask = 0x9126;
    constexpr int kContextCoreProfileBit = 0x0001;

    using CreateContextAttribs = HGLRC(WINAPI *)(HDC, HGLRC, const int *);

    HGLRC s_hostContext = nullptr;
    HDC s_hostDc = nullptr;
    PIXELFORMATDESCRIPTOR s_hostFormat{};
    int s_hostFormatIndex = 0;

    HMODULE openGlModule()
    {
        static HMODULE module = LoadLibraryA("opengl32.dll");
        return module;
    }

    void *loadProc(const char *name)
    {
        void *proc = reinterpret_cast<void *>(wglGetProcAddress(name));
        const auto value = reinterpret_cast<intptr_t>(proc);
        if (value == 0 || value == 1 || value == 2 || value == 3 || value == -1)
            proc = reinterpret_cast<void *>(GetProcAddress(openGlModule(), name));
        return proc;
    }

    LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
    {
        return DefWindowProcA(window, message, wparam, lparam);
    }
}

namespace GSSharedPresent
{
    void CaptureHostContext()
    {
        // GOW-Port: on by default; PS2X_GS_DIRECT_PRESENT=0 keeps the RAM (readback + upload) presentation.
        if (!directPresentEnabled())
            return;
        const HDC dc = wglGetCurrentDC();
        const HGLRC context = wglGetCurrentContext();
        if (!dc || !context)
            return;
        std::string missing;
        GSGL::Api api;
        if (!loadHostApi(loadProc, api, missing))
        {
            std::fprintf(stderr, "[gs-present] shared presentation unavailable: %s\n", missing.c_str());
            return;
        }
        std::lock_guard<std::mutex> lock(s_sharedMutex);
        s_hostFormatIndex = GetPixelFormat(dc);
        if (!DescribePixelFormat(dc, s_hostFormatIndex, sizeof(s_hostFormat), &s_hostFormat))
            return;
        s_hostApi = api;
        s_hostContext = context;
        s_hostDc = dc;
        wglMakeCurrent(nullptr, nullptr);
    }

    void RestoreHostContext()
    {
        if (s_hostDc && s_hostContext)
            wglMakeCurrent(s_hostDc, s_hostContext);
    }

    void ShutdownHost()
    {
        std::lock_guard<std::mutex> lock(s_sharedMutex);
        releaseReading();
        s_sharedActive.store(false, std::memory_order_release);
        s_hostContext = nullptr;
        s_hostDc = nullptr;
    }
}

namespace GSGL
{
    uint32_t DisplayLines()
    {
        DEVMODEW mode{};
        mode.dmSize = sizeof(mode);
        return EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &mode) ? mode.dmPelsHeight : 0u;
    }

    bool Context::Create(std::string &error)
    {
        Destroy();
        WNDCLASSA windowClass{};
        windowClass.style = CS_OWNDC;
        windowClass.lpfnWndProc = windowProc;
        windowClass.hInstance = GetModuleHandleA(nullptr);
        windowClass.lpszClassName = "PS2XGSGpuContext";
        RegisterClassA(&windowClass);
        HWND window = CreateWindowExA(0, windowClass.lpszClassName, "gs", WS_OVERLAPPEDWINDOW, 0, 0, 16, 16, nullptr, nullptr,
                                      windowClass.hInstance, nullptr);
        if (!window)
        {
            error = "CreateWindowEx failed";
            return false;
        }
        HDC dc = GetDC(window);
        PIXELFORMATDESCRIPTOR descriptor{};
        descriptor.nSize = sizeof(descriptor);
        descriptor.nVersion = 1;
        descriptor.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
        descriptor.iPixelType = PFD_TYPE_RGBA;
        descriptor.cColorBits = 32;
        const int format = s_hostContext ? s_hostFormatIndex : ChoosePixelFormat(dc, &descriptor);
        if (s_hostContext)
            descriptor = s_hostFormat;
        if (format == 0 || !SetPixelFormat(dc, format, &descriptor))
        {
            ReleaseDC(window, dc);
            DestroyWindow(window);
            error = "no pixel format";
            return false;
        }
        HGLRC legacy = wglCreateContext(dc);
        if (!legacy || !wglMakeCurrent(dc, legacy))
        {
            if (legacy)
                wglDeleteContext(legacy);
            ReleaseDC(window, dc);
            DestroyWindow(window);
            error = "wglCreateContext failed";
            return false;
        }
        const auto createAttribs = reinterpret_cast<CreateContextAttribs>(wglGetProcAddress("wglCreateContextAttribsARB"));
        HGLRC context = nullptr;
        if (createAttribs)
        {
            const int attributes[] = {kContextMajorVersion, 4, kContextMinorVersion, 6, kContextProfileMask, kContextCoreProfileBit,
                                      kContextFlags, 0, 0};
            context = createAttribs(dc, s_hostContext, attributes);
            m_shared = context && s_hostContext;
            if (!context && s_hostContext)
            {
                std::fprintf(stderr, "[gs-present] WGL sharing failed (%lu); using RAM presentation\n", GetLastError());
                context = createAttribs(dc, nullptr, attributes);
            }
        }
        wglMakeCurrent(nullptr, nullptr);
        wglDeleteContext(legacy);
        if (!context || !wglMakeCurrent(dc, context))
        {
            if (context)
                wglDeleteContext(context);
            ReleaseDC(window, dc);
            DestroyWindow(window);
            error = "OpenGL 4.6 core context unavailable";
            return false;
        }
        m_window = window;
        m_dc = dc;
        m_context = context;

        std::string missing;
        loadContextApi(loadProc, m_api, missing);
        if (!missing.empty())
        {
            error = "missing GL functions: " + missing;
            Destroy();
            return false;
        }
        if (m_shared)
        {
            s_sharedActive.store(true, std::memory_order_release);
            std::fprintf(stderr, "[gs-present] shared GPU textures active\n");
        }
        return true;
    }

    void *Context::CreateWorker() const
    {
        const auto createAttribs = reinterpret_cast<CreateContextAttribs>(wglGetProcAddress("wglCreateContextAttribsARB"));
        if (!createAttribs || !m_context || !m_dc)
            return nullptr;
        const int attributes[] = {kContextMajorVersion, 4, kContextMinorVersion, 6, kContextProfileMask, kContextCoreProfileBit,
                                  kContextFlags, 0, 0};
        return createAttribs(static_cast<HDC>(m_dc), static_cast<HGLRC>(m_context), attributes);
    }

    bool Context::MakeWorkerCurrent(void *worker) const
    {
        StateFilter::invalidate();
        return worker && m_dc && wglMakeCurrent(static_cast<HDC>(m_dc), static_cast<HGLRC>(worker));
    }

    void Context::DestroyWorker(void *worker)
    {
        if (!worker)
            return;
        if (wglGetCurrentContext() == static_cast<HGLRC>(worker))
            wglMakeCurrent(nullptr, nullptr);
        wglDeleteContext(static_cast<HGLRC>(worker));
    }

    void Context::Destroy()
    {
        if (m_context)
        {
            wglMakeCurrent(nullptr, nullptr);
            wglDeleteContext(static_cast<HGLRC>(m_context));
            m_context = nullptr;
        }
        if (m_dc && m_window)
            ReleaseDC(static_cast<HWND>(m_window), static_cast<HDC>(m_dc));
        m_dc = nullptr;
        if (m_window)
            DestroyWindow(static_cast<HWND>(m_window));
        m_window = nullptr;
        m_api = {};
        m_shared = false;
    }
}
#else
// GOW-Port (Linux): contextos de GLFW (la misma biblioteca que usa raylib para la ventana). El contexto del GS es una
// ventana oculta que comparte objetos con la del juego; los contextos de los hilos auxiliares comparten con el del GS.
#include <GLFW/glfw3.h>

namespace
{
    // GOW-Port: ventana del juego (raylib), cuyo contexto comparte texturas con el del GS.
    GLFWwindow *s_hostWindow = nullptr;

    void *loadProc(const char *name)
    {
        return reinterpret_cast<void *>(glfwGetProcAddress(name));
    }

    void contextHints(int minor)
    {
        glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, minor);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    }
}

namespace GSSharedPresent
{
    void CaptureHostContext()
    {
        if (!directPresentEnabled())
            return;
        GLFWwindow *window = glfwGetCurrentContext();
        if (!window)
            return;
        std::string missing;
        GSGL::Api api;
        if (!loadHostApi(loadProc, api, missing))
        {
            std::fprintf(stderr, "[gs-present] shared presentation unavailable: %s\n", missing.c_str());
            return;
        }
        std::lock_guard<std::mutex> lock(s_sharedMutex);
        s_hostApi = api;
        s_hostWindow = window;
    }

    void RestoreHostContext()
    {
        if (s_hostWindow && glfwGetCurrentContext() != s_hostWindow)
            glfwMakeContextCurrent(s_hostWindow);
    }

    void ShutdownHost()
    {
        std::lock_guard<std::mutex> lock(s_sharedMutex);
        releaseReading();
        s_sharedActive.store(false, std::memory_order_release);
        s_hostWindow = nullptr;
    }
}

namespace GSGL
{
    uint32_t DisplayLines()
    {
        const GLFWvidmode *mode = glfwInit() ? glfwGetVideoMode(glfwGetPrimaryMonitor()) : nullptr;
        return mode ? static_cast<uint32_t>(mode->height) : 0u;
    }

    bool Context::Create(std::string &error)
    {
        Destroy();
        if (!glfwInit())
        {
            error = "Failed to initialize GLFW";
            return false;
        }
        // GOW-Port: glfwInit pone LC_CTYPE del sistema (tr_TR rompe tolower/toupper ASCII de 'I'/'i'); se restaura "C".
        std::setlocale(LC_CTYPE, "C");
        contextHints(6);
        GLFWwindow *window = glfwCreateWindow(16, 16, "gs", nullptr, s_hostWindow);
        m_shared = window && s_hostWindow;
        if (!window && s_hostWindow)
        {
            std::fprintf(stderr, "[gs-present] GLX/EGL sharing failed; using RAM presentation\n");
            window = glfwCreateWindow(16, 16, "gs", nullptr, nullptr);
        }
        if (!window)
        {
            error = "OpenGL 4.6 core context unavailable";
            return false;
        }
        glfwMakeContextCurrent(window);
        m_window = window;
        m_context = window;

        std::string missing;
        loadContextApi(loadProc, m_api, missing);
        if (!missing.empty())
        {
            error = "missing GL functions: " + missing;
            Destroy();
            return false;
        }
        if (m_shared)
        {
            s_sharedActive.store(true, std::memory_order_release);
            std::fprintf(stderr, "[gs-present] shared GPU textures active\n");
        }
        return true;
    }

    void *Context::CreateWorker() const
    {
        if (!m_window)
            return nullptr;
        contextHints(6);
        return glfwCreateWindow(16, 16, "gs-worker", nullptr, static_cast<GLFWwindow *>(m_window));
    }

    bool Context::MakeWorkerCurrent(void *worker) const
    {
        StateFilter::invalidate();
        if (!worker)
            return false;
        glfwMakeContextCurrent(static_cast<GLFWwindow *>(worker));
        return glfwGetCurrentContext() == static_cast<GLFWwindow *>(worker);
    }

    void Context::DestroyWorker(void *worker)
    {
        if (!worker)
            return;
        if (glfwGetCurrentContext() == static_cast<GLFWwindow *>(worker))
            glfwMakeContextCurrent(nullptr);
        glfwDestroyWindow(static_cast<GLFWwindow *>(worker));
    }

    void Context::Destroy()
    {
        if (m_window)
        {
            if (glfwGetCurrentContext() == static_cast<GLFWwindow *>(m_window))
                glfwMakeContextCurrent(nullptr);
            glfwDestroyWindow(static_cast<GLFWwindow *>(m_window));
        }
        m_window = nullptr;
        m_context = nullptr;
        m_dc = nullptr;
        m_api = {};
        m_shared = false;
    }
}
#endif

namespace GSSharedPresent
{
    bool Active()
    {
        return s_sharedActive.load(std::memory_order_acquire);
    }

    bool Acquire(Frame &frame)
    {
        if (!Active())
            return false;
        std::lock_guard<std::mutex> lock(s_sharedMutex);
        int newest = -1;
        uint64_t sequence = s_readingSlot >= 0 ? s_sharedSlots[s_readingSlot].frame.sequence : 0u;
        for (int i = 0; i < static_cast<int>(s_sharedSlots.size()); ++i)
        {
            const SharedSlot &slot = s_sharedSlots[i];
            if (!slot.reading && slot.frame.sequence > sequence && slot.produced && completed(s_hostApi, slot.produced))
            {
                newest = i;
                sequence = slot.frame.sequence;
            }
        }
        if (newest >= 0)
        {
            releaseReading();
            SharedSlot &slot = s_sharedSlots[newest];
            s_hostApi.DeleteSync(slot.produced);
            slot.produced = nullptr;
            if (slot.frame.hashValid)
                slot.frame.contentHash = static_cast<uint64_t>(slot.hash[0]) | (static_cast<uint64_t>(slot.hash[1]) << 32u);
            slot.reading = true;
            s_readingSlot = newest;
        }
        if (s_readingSlot < 0)
            return false;
        frame = s_sharedSlots[s_readingSlot].frame;
        return true;
    }
}

namespace GSGL
{
    bool SharedAvailable(const Api &gl)
    {
        std::lock_guard<std::mutex> lock(s_sharedMutex);
        for (const SharedSlot &slot : s_sharedSlots)
            if (!slot.reading && completed(gl, slot.produced) && completed(gl, slot.consumed))
                return true;
        return false;
    }

    bool PublishShared(const Api &gl, GLuint buffer, uint32_t width, uint32_t height, uint64_t renderSequence,
                       uint32_t displayFbp, uint32_t sourceFbp, bool usedPreferred, bool blank,
                       uint64_t vsyncTick, GLuint hashProgram, GLint hashLocation)
    {
        std::lock_guard<std::mutex> lock(s_sharedMutex);
        if (!s_sharedActive.load(std::memory_order_relaxed))
            return false;
        SharedSlot *available = nullptr;
        for (SharedSlot &slot : s_sharedSlots)
        {
            if (slot.reading || !completed(gl, slot.produced) || !completed(gl, slot.consumed))
                continue;
            if (!available || slot.frame.sequence < available->frame.sequence)
                available = &slot;
        }
        if (!available)
            return false;
        SharedSlot &slot = *available;
        if (slot.produced)
            gl.DeleteSync(slot.produced);
        if (slot.consumed)
            gl.DeleteSync(slot.consumed);
        slot.produced = slot.consumed = nullptr;
        slot.frame.hashValid = false;
        if (hashProgram)
        {
            if (!slot.hashBuffer)
            {
                gl.GenBuffers(1, &slot.hashBuffer);
                gl.BindBuffer(kShaderStorageBuffer, slot.hashBuffer);
                const GLbitfield flags = kMapReadBit | kMapPersistentBit | kMapCoherentBit;
                gl.BufferStorage(kShaderStorageBuffer, 8, nullptr, flags);
                slot.hash = static_cast<const uint32_t *>(gl.MapBufferRange(kShaderStorageBuffer, 0, 8, flags));
            }
            if (slot.hash)
            {
                static const bool deviceHash = [] {
                    const char *setting = std::getenv("PS2X_FRAME_HASH_DEVICE");
                    return !setting || std::string_view(setting) != "0";
                }();
                if (deviceHash && !slot.hashDeviceBuffer)
                {
                    gl.GenBuffers(1, &slot.hashDeviceBuffer);
                    gl.BindBuffer(kShaderStorageBuffer, slot.hashDeviceBuffer);
                    gl.BufferData(kShaderStorageBuffer, 8, nullptr, kDynamicDraw);
                }
                const GLuint output = deviceHash ? slot.hashDeviceBuffer : slot.hashBuffer;
                const uint32_t zero = 0u;
                gl.BindBuffer(kShaderStorageBuffer, output);
                gl.ClearBufferData(kShaderStorageBuffer, kR32UI, kRedInteger, kUnsignedInt, &zero);
                gl.BindBufferBase(kShaderStorageBuffer, 7u, buffer);
                gl.BindBufferBase(kShaderStorageBuffer, 10u, output);
                gl.MemBarrier(kAllBarrierBits);
                gl.UseProgram(hashProgram);
                gl.Uniform1ui(hashLocation, width * height);
                gl.DispatchCompute((width * height + 255u) / 256u, 1u, 1u);
                gl.MemBarrier(kAllBarrierBits);
                if (deviceHash)
                {
                    gl.BindBuffer(kCopyReadBuffer, output);
                    gl.BindBuffer(kCopyWriteBuffer, slot.hashBuffer);
                    gl.CopyBufferSubData(kCopyReadBuffer, kCopyWriteBuffer, 0, 0, 8);
                    gl.MemBarrier(kAllBarrierBits);
                }
                slot.frame.hashValid = true;
            }
        }
        gl.BindBuffer(kPixelUnpackBuffer, 0u);
        if (!slot.frame.texture)
            gl.GenTextures(1, &slot.frame.texture);
        gl.BindTexture(kTexture2D, slot.frame.texture);
        if (slot.frame.width != width || slot.frame.height != height)
        {
            gl.TexImage2D(kTexture2D, 0, kRgba8, width, height, 0, kRgba, kUnsignedByte, nullptr);
            // GOW-Port: igualar el filtrado por defecto de la textura CPU de raylib.
            gl.TexParameteri(kTexture2D, kTextureMinFilter, kNearest);
            gl.TexParameteri(kTexture2D, kTextureMagFilter, kNearest);
            gl.TexParameteri(kTexture2D, kTextureWrapS, kClampToEdge);
            gl.TexParameteri(kTexture2D, kTextureWrapT, kClampToEdge);
        }
        gl.MemBarrier(kAllBarrierBits);
        gl.BindBuffer(kPixelUnpackBuffer, buffer);
        gl.TexSubImage2D(kTexture2D, 0, 0, 0, width, height, kRgba, kUnsignedByte, nullptr);
        gl.MemBarrier(kAllBarrierBits);
        gl.BindBuffer(kPixelUnpackBuffer, 0u);
        gl.BindTexture(kTexture2D, 0u);
        slot.frame.width = width;
        slot.frame.height = height;
        slot.frame.sequence = ++s_sharedSequence;
        slot.frame.renderSequence = renderSequence;
        slot.frame.displayFbp = displayFbp;
        slot.frame.sourceFbp = sourceFbp;
        slot.frame.usedPreferred = usedPreferred;
        slot.frame.blank = blank;
        slot.frame.vsyncTick = vsyncTick;
        slot.produced = gl.FenceSync(kSyncGpuCommandsComplete, 0u);
        gl.Flush();
        return true;
    }

    bool PublishSharedTexture(const Api &gl, GLuint source, uint32_t width, uint32_t height, uint64_t renderSequence,
                              uint32_t displayFbp, uint32_t sourceFbp, uint64_t vsyncTick)
    {
        std::lock_guard<std::mutex> lock(s_sharedMutex);
        if (!s_sharedActive.load(std::memory_order_relaxed) || !gl.CopyImageSubData)
            return false;
        SharedSlot *available = nullptr;
        for (SharedSlot &slot : s_sharedSlots)
        {
            if (slot.reading || !completed(gl, slot.produced) || !completed(gl, slot.consumed))
                continue;
            if (!available || slot.frame.sequence < available->frame.sequence)
                available = &slot;
        }
        if (!available)
            return false;
        SharedSlot &slot = *available;
        if (slot.produced)
            gl.DeleteSync(slot.produced);
        if (slot.consumed)
            gl.DeleteSync(slot.consumed);
        slot.produced = slot.consumed = nullptr;
        slot.frame.hashValid = false;
        const bool blank = source == 0u || width == 0u || height == 0u;
        if (!blank)
        {
            if (!slot.frame.texture)
                gl.GenTextures(1, &slot.frame.texture);
            if (slot.frame.width != width || slot.frame.height != height)
            {
                gl.BindTexture(kTexture2D, slot.frame.texture);
                gl.TexImage2D(kTexture2D, 0, kRgba8, width, height, 0, kRgba, kUnsignedByte, nullptr);
                gl.TexParameteri(kTexture2D, kTextureMinFilter, kLinear);
                gl.TexParameteri(kTexture2D, kTextureMagFilter, kLinear);
                gl.TexParameteri(kTexture2D, kTextureWrapS, kClampToEdge);
                gl.TexParameteri(kTexture2D, kTextureWrapT, kClampToEdge);
                gl.BindTexture(kTexture2D, 0u);
                slot.frame.width = width;
                slot.frame.height = height;
            }
            gl.CopyImageSubData(source, kTexture2D, 0, 0, 0, 0, slot.frame.texture, kTexture2D, 0, 0, 0, 0,
                                static_cast<GLsizei>(width), static_cast<GLsizei>(height), 1);
        }
        slot.frame.sequence = ++s_sharedSequence;
        slot.frame.renderSequence = renderSequence;
        slot.frame.displayFbp = displayFbp;
        slot.frame.sourceFbp = sourceFbp;
        slot.frame.usedPreferred = false;
        slot.frame.blank = blank;
        slot.frame.vsyncTick = vsyncTick;
        slot.produced = gl.FenceSync(kSyncGpuCommandsComplete, 0u);
        gl.Flush();
        return true;
    }

    void DestroyShared(const Api &gl)
    {
        std::lock_guard<std::mutex> lock(s_sharedMutex);
        s_sharedActive.store(false, std::memory_order_release);
        for (SharedSlot &slot : s_sharedSlots)
        {
            if (slot.produced)
                gl.DeleteSync(slot.produced);
            if (slot.consumed)
                gl.DeleteSync(slot.consumed);
            if (slot.frame.texture)
                gl.DeleteTextures(1, &slot.frame.texture);
            if (slot.hashBuffer)
                gl.DeleteBuffers(1, &slot.hashBuffer);
            if (slot.hashDeviceBuffer)
                gl.DeleteBuffers(1, &slot.hashDeviceBuffer);
            slot = {};
        }
        s_readingSlot = -1;
    }

    Context::~Context()
    {
        Destroy();
    }
}
