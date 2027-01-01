// GLSL -> SPIR-V (glslang), reflected with SPIRV-Cross.
#include "vk_shader.h"

#include <glslang/Public/ResourceLimits.h>
#include <glslang/Public/ShaderLang.h>
#include <SPIRV/GlslangToSpv.h>
#include <spirv_cross.hpp>

#include <mutex>

namespace DisneyVk {
namespace {

void replaceAll(std::string& source, const std::string& from, const std::string& to)
{
    for (size_t at = source.find(from); at != std::string::npos; at = source.find(from, at + to.size()))
        source.replace(at, from.size(), to);
}

// OpenGL clip space has z in -w..w, Vulkan in 0..w. y needs nothing: in both, clip y = -1 is the first row in memory.
std::string adaptVertex(std::string source, bool remapDepth)
{
    replaceAll(source, "gl_VertexID", "gl_VertexIndex");
    if (remapDepth) {
        replaceAll(source, "void main()", "void disneyMain()");
        source += "\nvoid main() { disneyMain(); gl_Position.z = (gl_Position.z + gl_Position.w) * 0.5; }\n";
    }
    return source;
}

// The renderer reads the pixel it is about to write through uDest (destination blend, DATE, Z in the colour word):
// in Vulkan that is the colour attachment read as an input attachment.
std::string adaptFragment(std::string source, Output output)
{
    const std::string second = "layout(location = 0, index = 1) out vec4 oBlend;";
    if (output != Output::DualSource && source.find(second) != std::string::npos) {
        replaceAll(source, second, "vec4 oBlend;");
        if (output == Output::BlendFactor) {
            replaceAll(source, "void main()", "void disneyMain()");
            source += "\nvoid main() { disneyMain(); oColor.a = oBlend.a; }\n";
        }
    }
    replaceAll(source, "uniform sampler2D uDest;", "layout(input_attachment_index = 0) uniform subpassInput uDest;");
    replaceAll(source, "texelFetch(uDest, ivec2(gl_FragCoord.xy), 0)", "subpassLoad(uDest)");
    return source;
}

void setUp(glslang::TShader& shader, const char* const* source, EShLanguage language)
{
    shader.setStrings(source, 1);
    shader.setEnvInput(glslang::EShSourceGlsl, language, glslang::EShClientVulkan, 100);
    shader.setEnvInputVulkanRulesRelaxed(); // loose uniforms become one uniform block
    shader.setEnvClient(glslang::EShClientVulkan, glslang::EShTargetVulkan_1_0);
    shader.setEnvTarget(glslang::EShTargetSpv, glslang::EShTargetSpv_1_0);
    shader.setAutoMapBindings(true);
    shader.setAutoMapLocations(true);
}

bool reflect(Stage& stage, uint32_t set, std::string& error)
{
    try {
        spirv_cross::Compiler compiler(stage.spirv);
        const spirv_cross::ShaderResources resources = compiler.get_shader_resources();
        const auto assign = [&](const spirv_cross::Resource& resource) {
            uint32_t at = 0;
            if (compiler.get_binary_offset_for_decoration(resource.id, spv::DecorationDescriptorSet, at))
                stage.spirv[at] = set;
        };
        for (const auto& block : resources.uniform_buffers) {
            const auto& type = compiler.get_type(block.base_type_id);
            stage.uniformSize = static_cast<uint32_t>(compiler.get_declared_struct_size(type));
            stage.uniformBinding = compiler.get_decoration(block.id, spv::DecorationBinding);
            for (uint32_t i = 0; i < type.member_types.size(); ++i)
                stage.uniforms.push_back({compiler.get_member_name(block.base_type_id, i),
                                          compiler.type_struct_member_offset(type, i),
                                          static_cast<uint32_t>(compiler.get_declared_struct_member_size(type, i))});
            assign(block);
        }
        for (const auto& image : resources.sampled_images) {
            const auto& type = compiler.get_type(image.base_type_id);
            stage.samplers.push_back({compiler.get_name(image.id),
                                      compiler.get_decoration(image.id, spv::DecorationBinding),
                                      compiler.get_type(type.image.type).basetype == spirv_cross::SPIRType::UInt});
            assign(image);
        }
        for (const auto& input : resources.subpass_inputs) {
            stage.destinationBinding = static_cast<int>(compiler.get_decoration(input.id, spv::DecorationBinding));
            assign(input);
        }
        return true;
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }
}

} // namespace

bool translateProgram(const std::string& vertexGlsl, const std::string& fragmentGlsl, Stage& vertex,
                      Stage& fragment, std::string& error, bool remapDepth, Output output)
{
    static std::once_flag once;
    std::call_once(once, [] { glslang::InitializeProcess(); });

    const std::string vs = adaptVertex(vertexGlsl, remapDepth), fs = adaptFragment(fragmentGlsl, output);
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
    vertex = {};
    fragment = {};
    glslang::GlslangToSpv(*program.getIntermediate(EShLangVertex), vertex.spirv);
    glslang::GlslangToSpv(*program.getIntermediate(EShLangFragment), fragment.spirv);
    return reflect(vertex, 0, error) && reflect(fragment, 1, error);
}

} // namespace DisneyVk
