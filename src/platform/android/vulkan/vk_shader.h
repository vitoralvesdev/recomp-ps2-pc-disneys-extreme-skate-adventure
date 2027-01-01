// Turns the renderer's GLSL 430 programs into SPIR-V for Vulkan, so Android runs the same shader sources as
// Windows (native/original/graphics/gpu/gs_hw_backend.cpp). Counterpart of src/platform/macos/metal/shader_translate.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace DisneyVk {

struct UniformMember { std::string name; uint32_t offset = 0, size = 0; };
struct Sampler { std::string name; uint32_t binding = 0; bool integer = false; };

struct Stage {
    std::vector<uint32_t> spirv;
    std::vector<UniformMember> uniforms; // the loose uniforms, gathered into one block
    uint32_t uniformSize = 0, uniformBinding = 0;
    std::vector<Sampler> samplers;
    int destinationBinding = -1; // input attachment that replaces uDest
};

// What the fragment stage writes. The GS blend factor is a second colour output (dual source blending); drivers
// without it (many Mali GPUs) get two programs instead, each with a single output.
enum class Output {
    DualSource,   // as the renderer wrote it
    StoredAlpha,  // the second output is dropped
    BlendFactor,  // alpha carries the blend factor
};

// The vertex stage uses descriptor set 0 and the fragment stage set 1. remapDepth converts the OpenGL clip range.
bool translateProgram(const std::string& vertexGlsl, const std::string& fragmentGlsl, Stage& vertex,
                      Stage& fragment, std::string& error, bool remapDepth = true,
                      Output output = Output::DualSource);

} // namespace DisneyVk
