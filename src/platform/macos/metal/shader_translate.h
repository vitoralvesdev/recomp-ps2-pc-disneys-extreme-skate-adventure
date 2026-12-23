#pragma once
// Turns one of the renderer's GLSL 430 programs into Metal Shading Language, so the Mac port runs the same
// shader sources as Windows (native/original/graphics/gpu/gs_hw_backend.cpp). Plain C++: no Apple headers.
#include <cstdint>
#include <string>
#include <vector>

namespace DisneyMetal {

struct UniformMember { std::string name; uint32_t offset = 0, size = 0; };

struct Sampler
{
    std::string name;
    uint32_t texture = 0, sampler = 0; // Metal argument indices
    bool integer = false;              // usampler2D
};

struct Stage
{
    std::string msl, entry;
    std::vector<UniformMember> uniforms; // the loose uniforms, gathered into one buffer
    uint32_t uniformSize = 0, uniformIndex = 0;
    std::vector<Sampler> samplers;
};

bool translateProgram(const std::string& vertexGlsl, const std::string& fragmentGlsl, Stage& vertex,
                      Stage& fragment, std::string& error);

} // namespace DisneyMetal
