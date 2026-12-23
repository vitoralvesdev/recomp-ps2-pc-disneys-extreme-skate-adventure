// Translates the renderer's four shader programs, taken from gs_hw_backend.cpp, to Metal.
#include "shader_translate.h"

#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

namespace {

std::string shader(const std::string& source, const std::string& name)
{
    const size_t at = source.find("const char *" + name + " = R\"(");
    if (at == std::string::npos) return {};
    const size_t begin = source.find("R\"(", at) + 3;
    return source.substr(begin, source.find(")\";", begin) - begin);
}

} // namespace

int main(int argc, char** argv)
{
    if (argc < 2) return 2;
    std::ifstream file(argv[1], std::ios::binary);
    std::string source((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    std::erase(source, '\r');
    const struct { const char* name; std::string vs, fs; } programs[] = {
        {"draw", shader(source, "kVsSource"),
         shader(source, "kFsSource") + shader(source, "kReinterpretSource") + shader(source, "kFsTail")},
        {"shuffle", shader(source, "kShuffleVs"), shader(source, "kShuffleFs")},
        {"present", shader(source, "kPresentVs"), shader(source, "kPresentFs")},
        {"clut", shader(source, "kPresentVs"),
         shader(source, "kClutFsHead") + shader(source, "kReinterpretSource") + shader(source, "kClutFsMain")},
    };
    int failures = 0;
    for (const auto& program : programs) {
        DisneyMetal::Stage vertex, fragment;
        std::string error;
        if (program.vs.empty() || program.fs.empty() ||
            !DisneyMetal::translateProgram(program.vs, program.fs, vertex, fragment, error)) {
            std::printf("FAIL %s: %s\n", program.name, error.c_str());
            ++failures;
            continue;
        }
        std::printf("ok %s\n", program.name);
        for (const auto* stage : {&vertex, &fragment}) {
            std::printf("  %s: %u uniform bytes at %u:", stage == &vertex ? "vs" : "fs", stage->uniformSize, stage->uniformIndex);
            for (const auto& u : stage->uniforms) std::printf(" %s", u.name.c_str());
            std::printf(" | samplers:");
            for (const auto& s : stage->samplers) std::printf(" %s=%u/%u%s", s.name.c_str(), s.texture, s.sampler, s.integer ? "u" : "");
            std::printf("\n");
            if (argc > 2)
                std::ofstream(std::string(argv[2]) + "/" + program.name + (stage == &vertex ? ".vs.metal" : ".fs.metal")) << stage->msl;
        }
    }
    return failures;
}
