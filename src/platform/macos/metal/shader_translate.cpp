// GLSL -> SPIR-V (glslang) -> MSL (SPIRV-Cross).
#include "shader_translate.h"

#include <glslang/Public/ResourceLimits.h>
#include <glslang/Public/ShaderLang.h>
#include <SPIRV/GlslangToSpv.h>
#include <spirv_msl.hpp>

#include <mutex>

namespace DisneyMetal {
namespace {

// Vulkan-flavoured GLSL names the vertex counter differently.
std::string adapt(std::string source)
{
    const std::string from = "gl_VertexID", to = "gl_VertexIndex";
    for (size_t at = source.find(from); at != std::string::npos; at = source.find(from, at + to.size()))
        source.replace(at, from.size(), to);
    return source;
}

// The renderer reads the pixel it is about to write through uDest (destination blend, DATE, Z in the colour
// word). Apple GPUs hand that pixel to the shader (framebuffer fetch), so the Mac needs no copy of the target.
std::string fetchDestination(std::string source)
{
    const auto replaceAll = [&source](const std::string& from, const std::string& to) {
        for (size_t at = source.find(from); at != std::string::npos; at = source.find(from, at + to.size()))
            source.replace(at, from.size(), to);
    };
    replaceAll("uniform sampler2D uDest;", "layout(input_attachment_index = 0) uniform subpassInput uDest;");
    replaceAll("texelFetch(uDest, ivec2(gl_FragCoord.xy), 0)", "subpassLoad(uDest)");
    return source;
}

void setUp(glslang::TShader& shader, const char* const* source, EShLanguage language)
{
    shader.setStrings(source, 1);
    shader.setEnvInput(glslang::EShSourceGlsl, language, glslang::EShClientVulkan, 100);
    shader.setEnvInputVulkanRulesRelaxed(); // loose uniforms become one uniform block
    shader.setEnvClient(glslang::EShClientVulkan, glslang::EShTargetVulkan_1_1);
    shader.setEnvTarget(glslang::EShTargetSpv, glslang::EShTargetSpv_1_3);
    shader.setAutoMapBindings(true);
    shader.setAutoMapLocations(true);
}

bool toMsl(const std::vector<uint32_t>& spirv, bool vertex, Stage& out, std::string& error)
{
    try {
        spirv_cross::CompilerMSL compiler(spirv);
        spirv_cross::CompilerMSL::Options msl;
        msl.platform = spirv_cross::CompilerMSL::Options::macOS;
        msl.set_msl_version(2, 3);
        msl.use_framebuffer_fetch_subpasses = true;
        compiler.set_msl_options(msl);
        auto common = compiler.get_common_options();
        // Keep the OpenGL conventions of the source: row 0 is the first row of a texture, depth 0..1 in the buffer.
        common.vertex.flip_vert_y = vertex;
        common.vertex.fixup_clipspace = vertex;
        compiler.set_common_options(common);
        out.msl = compiler.compile();
        out.entry = compiler.get_cleansed_entry_point_name("main", vertex ? spv::ExecutionModelVertex
                                                                          : spv::ExecutionModelFragment);
        const spirv_cross::ShaderResources resources = compiler.get_shader_resources();
        for (const auto& block : resources.uniform_buffers) {
            const auto& type = compiler.get_type(block.base_type_id);
            out.uniformSize = static_cast<uint32_t>(compiler.get_declared_struct_size(type));
            out.uniformIndex = compiler.get_automatic_msl_resource_binding(block.id);
            for (uint32_t i = 0; i < type.member_types.size(); ++i)
                out.uniforms.push_back({compiler.get_member_name(block.base_type_id, i),
                                        compiler.type_struct_member_offset(type, i),
                                        static_cast<uint32_t>(compiler.get_declared_struct_member_size(type, i))});
        }
        for (const auto& image : resources.sampled_images) {
            const uint32_t texture = compiler.get_automatic_msl_resource_binding(image.id);
            if (texture == ~0u) continue; // unused by this stage
            const auto& type = compiler.get_type(image.base_type_id);
            out.samplers.push_back({compiler.get_name(image.id), texture,
                                    compiler.get_automatic_msl_resource_binding_secondary(image.id),
                                    compiler.get_type(type.image.type).basetype == spirv_cross::SPIRType::UInt});
        }
        return true;
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }
}

} // namespace

bool translateProgram(const std::string& vertexGlsl, const std::string& fragmentGlsl, Stage& vertex,
                      Stage& fragment, std::string& error)
{
    static std::once_flag once;
    std::call_once(once, [] { glslang::InitializeProcess(); });

    const std::string vs = adapt(vertexGlsl), fs = fetchDestination(adapt(fragmentGlsl));
    const char* vsText = vs.c_str();
    const char* fsText = fs.c_str();
    glslang::TShader vertexShader(EShLangVertex), fragmentShader(EShLangFragment);
    setUp(vertexShader, &vsText, EShLangVertex);
    setUp(fragmentShader, &fsText, EShLangFragment);
    const auto messages = static_cast<EShMessages>(EShMsgSpvRules | EShMsgVulkanRules);
    for (glslang::TShader* shader : {&vertexShader, &fragmentShader})
        if (!shader->parse(GetDefaultResources(), 430, false, messages)) {
            error = shader->getInfoLog();
            return false;
        }
    glslang::TProgram program;
    program.addShader(&vertexShader);
    program.addShader(&fragmentShader);
    if (!program.link(messages) || !program.mapIO()) {
        error = program.getInfoLog();
        return false;
    }
    std::vector<uint32_t> vertexSpirv, fragmentSpirv;
    glslang::GlslangToSpv(*program.getIntermediate(EShLangVertex), vertexSpirv);
    glslang::GlslangToSpv(*program.getIntermediate(EShLangFragment), fragmentSpirv);
    vertex = {};
    fragment = {};
    return toMsl(vertexSpirv, true, vertex, error) && toMsl(fragmentSpirv, false, fragment, error);
}

} // namespace DisneyMetal
