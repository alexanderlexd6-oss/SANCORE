// PC: the Metal backend's shaders (#4680), after rq/vulkan/RQVKShader.cpp (rq/es2/RQES2Shader.cpp's commands). The
// sources are the ES2 builder's (RQES2ShaderBuilder.cpp, the same feature flags, and the post effects' fixed ones),
// GLSL ES 1.00, turned into Vulkan GLSL 4.50 by rq/vulkan's RQVKGLSL.cpp, compiled to SPIR-V with shaderc (glslang),
// then to the Metal shading language with SPIRV-Cross, which Metal compiles at run time. Each source is compiled once:
// shaders of the same flags share their functions and their pipelines.
//
// SPIRV-Cross's resources: the uniforms' block (set 0, binding 0) at buffer MTL_UNIFORM_BUFFER in both stages, the
// samplers (bindings 1-3, the texture units) at texture and sampler 0-2, the attributes at their locations (the VAT_
// indices, each its own vertex buffer of that index); each vertex's y flipped (RQMTL.h).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <map>
#include <string>

#include <shaderc/shaderc.h>
#include <spirv_cross_c.h>

#include "RQMTL.h"

// defined in rq/RenderQueue.cpp
unsigned long long RQ_Nanoseconds();

MTLRQShader *MTLRQShader::activeShader;
float MTLRQShader::colorAttribute[4] = {1.0f, 1.0f, 1.0f, 1.0f};
bool MTLRQShader::colorAttributeDirty = true;

namespace {

// the uniform names of the constants (ES2Shader::InitializeAfterCompile's)
const char *const vectorNames[SCV_MAX] = {
    "AmbientLightColor", "DirLightDiffuseColor", "DirLightDirection", "DirBackLightDirection", "DirLight2DiffuseColor",
    "DirLight2Direction", "DirLight3DiffuseColor", "DirLight3Direction", "MaterialEmissive", "MaterialAmbient",
    "MaterialDiffuse", "EnvMapCoefficient", "CameraPosition", "FogDistances", "FogColor", "ContrastMult",
    "ContrastAdd", "DetailTiling", "AlphaModulate", "ColorInterp", "RedGrade", "GreenGrade", "BlueGrade",
    "WaterSpecs", "PCEnvU", "PCEnvV", "PCEnvW", "PCEnvCombine", "PCSpecDirection", "PCSpecColor", "PCSpecLight",
    "DirLight4DiffuseColor", "DirLight4Direction", "DirLight5DiffuseColor", "DirLight5Direction",
    "DirLight6DiffuseColor", "DirLight6Direction", "DirLight7DiffuseColor", "DirLight7Direction", "PCMaterialColor",
    "AlphaTestRef"};
const char *const matrixNames[SCM_MAX] = {"ProjMatrix", "ViewMatrix", "ObjMatrix", "NormalMatrix"};

std::map<std::string, id<MTLFunction>> functions;
std::map<std::pair<void *, void *>, unsigned> pairIds;
shaderc_compiler_t compiler;
unsigned compiles;
unsigned long long compileNs;

id<MTLFunction> Function(const std::string &source, bool vertex, unsigned flags)
{
    auto found = functions.find(source);
    if (found != functions.end())
        return found->second;
    id<MTLFunction> function = mtl::CompileGLSL(source, vertex, vertex ? "rq.vert" : "rq.frag", flags);
    functions[source] = function;
    return function;
}

void SpvcError(void *, const char *error) { fprintf(stderr, "renderer: Metal: SPIRV-Cross: %s\n", error); }

}  // namespace

namespace mtl {

// GLSL to SPIR-V (shaderc), to MSL (SPIRV-Cross), to a Metal function
id<MTLFunction> CompileGLSL(const std::string &source, bool vertex, const char *name, unsigned flags)
{
    unsigned long long start = RQ_Nanoseconds();
    if (!compiler)
        compiler = shaderc_compiler_initialize();
    shaderc_compile_options_t options = shaderc_compile_options_initialize();
    shaderc_compile_options_set_target_env(options, shaderc_target_env_vulkan, shaderc_env_version_vulkan_1_1);
    shaderc_compilation_result_t result =
        shaderc_compile_into_spv(compiler, source.c_str(), source.size(),
                                 vertex ? shaderc_vertex_shader : shaderc_fragment_shader, name, "main", options);
    shaderc_compile_options_release(options);
    if (shaderc_result_get_compilation_status(result) != shaderc_compilation_status_success)
    {
        fprintf(stderr, "renderer: Metal: %s (flags 0x%08x) doesn't compile to SPIR-V: %s\n%s\n", name, flags,
                shaderc_result_get_error_message(result), source.c_str());
        shaderc_result_release(result);
        return nil;
    }

    std::string msl;
    spvc_context context = NULL;
    spvc_context_create(&context);
    spvc_context_set_error_callback(context, SpvcError, NULL);
    spvc_parsed_ir ir = NULL;
    spvc_compiler crossCompiler = NULL;
    spvc_compiler_options crossOptions = NULL;
    bool ok = spvc_context_parse_spirv(context, (const SpvId *)shaderc_result_get_bytes(result),
                                       shaderc_result_get_length(result) / 4, &ir) == SPVC_SUCCESS &&
              spvc_context_create_compiler(context, SPVC_BACKEND_MSL, ir, SPVC_CAPTURE_MODE_TAKE_OWNERSHIP,
                                           &crossCompiler) == SPVC_SUCCESS &&
              spvc_compiler_create_compiler_options(crossCompiler, &crossOptions) == SPVC_SUCCESS;
    shaderc_result_release(result);
    if (ok)
    {
        spvc_compiler_options_set_uint(crossOptions, SPVC_COMPILER_OPTION_MSL_PLATFORM, SPVC_MSL_PLATFORM_MACOS);
        spvc_compiler_options_set_uint(crossOptions, SPVC_COMPILER_OPTION_MSL_VERSION, SPVC_MAKE_MSL_VERSION(2, 1, 0));
        spvc_compiler_options_set_bool(crossOptions, SPVC_COMPILER_OPTION_FLIP_VERTEX_Y, vertex ? SPVC_TRUE : SPVC_FALSE);
        spvc_compiler_install_compiler_options(crossCompiler, crossOptions);
        SpvExecutionModel model = vertex ? SpvExecutionModelVertex : SpvExecutionModelFragment;
        for (unsigned binding = 0; binding < 4; binding++)
        {
            spvc_msl_resource_binding resource;
            spvc_msl_resource_binding_init(&resource);
            resource.stage = model;
            resource.desc_set = 0;
            resource.binding = binding;
            resource.msl_buffer = binding == 0 ? MTL_UNIFORM_BUFFER : 0;
            resource.msl_texture = binding ? binding - 1 : 0;
            resource.msl_sampler = binding ? binding - 1 : 0;
            spvc_compiler_msl_add_resource_binding(crossCompiler, &resource);
        }
        const char *text = NULL;
        ok = spvc_compiler_compile(crossCompiler, &text) == SPVC_SUCCESS && text;
        if (ok)
            msl = text;
    }
    spvc_context_destroy(context);
    if (!ok)
    {
        fprintf(stderr, "renderer: Metal: %s (flags 0x%08x) doesn't translate to MSL\n%s\n", name, flags,
                source.c_str());
        return nil;
    }

    NSError *error = nil;
    MTLCompileOptions *compileOptions = [[MTLCompileOptions alloc] init];
    // as the other backends: no fast-math reassociation of the game's lighting and fog
    if (@available(macOS 15.0, *))
        compileOptions.mathMode = MTLMathModeSafe;
    else
        compileOptions.fastMathEnabled = NO;
    id<MTLLibrary> library = [device newLibraryWithSource:[NSString stringWithUTF8String:msl.c_str()]
                                                  options:compileOptions
                                                    error:&error];
    id<MTLFunction> function = library ? [library newFunctionWithName:@"main0"] : nil;
    if (!function)
        fprintf(stderr, "renderer: Metal: %s (flags 0x%08x) doesn't compile: %s\n%s\n", name, flags,
                error ? error.localizedDescription.UTF8String : "no main0", msl.c_str());
    compiles++;
    compileNs += RQ_Nanoseconds() - start;
    if (trace && (compiles % 10) == 0)
        fprintf(stderr, "renderer: Metal: %u shaders compiled, %.1f ms\n", compiles, compileNs / 1e6);
    return function;
}

}  // namespace mtl

MTLRQShader::MTLRQShader()
{
    for (int i = 0; i < SCV_MAX; i++)
    {
        vectorOffsets[i] = -2;  // not known yet: sent (ES2's uniformID -2)
        vectorSizes[i] = 0;
    }
    for (int i = 0; i < SCM_MAX; i++)
    {
        matrixOffsets[i] = -2;
        matrixSizes[i] = 0;
    }
}

MTLRQShader::~MTLRQShader()
{
    if (activeShader == this)
        activeShader = NULL;
}

bool MTLRQShader::Build(const char *pCode, const char *vCode)
{
    VKGLSL glsl;
    vk::TranslateGLSL(pCode, vCode, glsl);
    uniforms = glsl.uniforms;
    attributeMask = glsl.attributeMask;
    samplerMask = glsl.samplerMask;
    unsigned offset = glsl.blockSize;
    vertexFunction = Function(glsl.vertex, true, flags);
    pixelFunction = Function(glsl.pixel, false, flags);
    if (!vertexFunction || !pixelFunction)
        return false;
    std::pair<void *, void *> pair((__bridge void *)vertexFunction, (__bridge void *)pixelFunction);
    auto found = pairIds.find(pair);
    if (found == pairIds.end())
        found = pairIds.insert(std::make_pair(pair, (unsigned)pairIds.size() + 1)).first;
    shaderId = found->second;

    // the constants' places in the block
    block.assign(offset ? (offset + 15) & ~15u : 0, 0);
    blockDirty = true;
    for (int i = 0; i < SCV_MAX; i++)
    {
        vectorOffsets[i] = -1;
        for (size_t u = 0; u < uniforms.size(); u++)
        {
            if (uniforms[u].name != vectorNames[i] || uniforms[u].arraySize)
                continue;
            const std::string &type = uniforms[u].type;
            vectorSizes[i] = type == "float" ? 1 : type == "vec2" ? 2 : type == "vec3" ? 3 : type == "vec4" ? 4 : 0;
            if (vectorSizes[i])
                vectorOffsets[i] = uniforms[u].offset;
        }
    }
    for (int i = 0; i < SCM_MAX; i++)
    {
        matrixOffsets[i] = -1;
        for (size_t u = 0; u < uniforms.size(); u++)
        {
            if (uniforms[u].name != matrixNames[i] || uniforms[u].arraySize)
                continue;
            matrixSizes[i] = uniforms[u].type == "mat3" ? 9 : uniforms[u].type == "mat4" ? 16 : 0;
            if (matrixSizes[i])
                matrixOffsets[i] = uniforms[u].offset;
        }
    }
    bonesOffset = -1;
    for (size_t u = 0; u < uniforms.size(); u++)
    {
        if (uniforms[u].name == "Bones" && uniforms[u].type == "vec4" && uniforms[u].arraySize)
        {
            bonesOffset = uniforms[u].offset;
            bonesCapacity = uniforms[u].arraySize;
        }
    }
    return true;
}

// ---- the main thread's side: ES2Shader's (RQES2Shader.cpp), the constants sent when they've changed ----

void MTLRQShader::SetVectorConstant(RQShaderVectorConstantID which, const float *val, int numVals)
{
    MTLVectorBinding &binding = vBindings[which];
    if (binding.numVals != (unsigned)numVals || memcmp(binding.value, val, numVals * sizeof(float)) != 0)
    {
        memcpy(binding.value, val, numVals * sizeof(float));
        binding.isDirty = true;
    }
    binding.numVals = numVals;
}

void MTLRQShader::SetMatrixConstant(RQShaderMatrixConstantID which, const float *val)
{
    MTLMatrixBinding &binding = mBindings[which];
    if (memcmp(binding.value, val, sizeof(binding.value)) != 0)
    {
        memcpy(binding.value, val, sizeof(binding.value));
        binding.isDirty = true;
    }
}

void MTLRQShader::SetColorAttribute(const float *val)
{
    memcpy(colorAttribute, val, sizeof(colorAttribute));
    colorAttributeDirty = true;
}

void MTLRQShader::SetBonesConstant(int boneCount, const float *val)
{
    renderQueue->PrepareFor(boneCount * 4 * sizeof(float) + 64);
    renderQueue->QueueCommand(rqSelectShader);
    {
        const RQShader *send = this;
        renderQueue->QueueData(&send, sizeof(send));
    }
    {
        const unsigned int send = RQCT_Bones;
        renderQueue->QueueData(&send, sizeof(send));
    }
    renderQueue->QueueData(&boneCount, sizeof(boneCount));
    renderQueue->QueueDataAligned(val, boneCount * 4 * sizeof(float));
    {
        const unsigned int send = RQCT_MAX;
        renderQueue->QueueData(&send, sizeof(send));
    }
    renderQueue->ApplyQueued();
}

void MTLRQShader::Select()
{
    renderQueue->PrepareFor(1024);
    renderQueue->QueueCommand(rqSelectShader);
    {
        const RQShader *send = this;
        renderQueue->QueueData(&send, sizeof(send));
    }
    // ES2VectorBinding::Apply: what's changed and the shader may have (its offset unknown yet, or known)
    for (unsigned int i = 0; i < SCV_MAX; i++)
    {
        MTLVectorBinding &binding = vBindings[i];
        if (!binding.isDirty || vectorOffsets[i] == -1)
            continue;
        const unsigned int send = RQCT_Float + binding.numVals - 1;
        renderQueue->QueueData(&send, sizeof(send));
        renderQueue->QueueData(&i, sizeof(i));
        renderQueue->QueueDataAligned(binding.value, binding.numVals * sizeof(float));
        binding.isDirty = false;
    }
    for (unsigned int i = 0; i < SCM_MAX; i++)
    {
        MTLMatrixBinding &binding = mBindings[i];
        if (!binding.isDirty || matrixOffsets[i] == -1)
            continue;
        const unsigned int send = i == SCM_NormalMatrix ? RQCT_Mat33 : RQCT_Mat44;
        renderQueue->QueueData(&send, sizeof(send));
        renderQueue->QueueData(&i, sizeof(i));
        renderQueue->QueueDataAligned(binding.value, sizeof(binding.value));
        binding.isDirty = false;
    }
    if (colorAttributeDirty)
    {
        const unsigned int send = RQCT_Attribute, index = 0;
        renderQueue->QueueData(&send, sizeof(send));
        renderQueue->QueueData(&index, sizeof(index));
        renderQueue->QueueDataAligned(colorAttribute, sizeof(colorAttribute));
        colorAttributeDirty = false;
    }
    {
        const unsigned int send = RQCT_MAX;
        renderQueue->QueueData(&send, sizeof(send));
    }
    renderQueue->ApplyQueued();
}

RQShader *RQCreateShader(const char *pSource, const char *vSource, unsigned int flags)
{
    RQShader *ret = new MTLRQShader();
    renderQueue->QueueCommand(rqBuildShader);
    {
        const void *send = ret;
        renderQueue->QueueData(&send, sizeof(send));
    }
    {
        const char *send = pSource;
        renderQueue->QueueData(&send, sizeof(send));
    }
    {
        const char *send = vSource;
        renderQueue->QueueData(&send, sizeof(send));
    }
    {
        const unsigned int send = flags;
        renderQueue->QueueData(&send, sizeof(send));
    }
    renderQueue->ApplyQueued();
    return ret;
}

void RQDeleteShader(RQShader *toDelete)
{
    renderQueue->QueueCommand(rqDeleteShader);
    {
        const RQShader *send = toDelete;
        renderQueue->QueueData(&send, sizeof(send));
    }
    renderQueue->ApplyQueued();
}

// ---- the render queue's ----

void RQ_Command_rqBuildShader(char *&qData)
{
    MTLRQShader *shad = RQ_PopFromQueue<MTLRQShader *>(qData);
    const char *p = RQ_PopFromQueue<const char *>(qData);
    const char *v = RQ_PopFromQueue<const char *>(qData);
    unsigned int flags = RQ_PopFromQueue<unsigned int>(qData);
    shad->flags = flags;  // before Build: a function that can't be made names its shader's flags
    if (!shad->Build(p, v))
        fprintf(stderr, "renderer: Metal: shader of flags 0x%x not built: its draws are skipped\n", flags);
    free((void *)p);
    free((void *)v);
}

// the shader and its constants, each a type, an index (none for RQCT_Bones, which has its count) and its data, up to
// RQCT_MAX (MTLRQShader::Select, SetBonesConstant), into the shader's block. As GL's glUniform*, a constant of another
// type than the uniform's is not set
void RQ_Command_rqSelectShader(char *&qData)
{
    MTLRQShader *shad = RQ_PopFromQueue<MTLRQShader *>(qData);
    MTLRQShader::activeShader = shad;
    unsigned char *block = MTLData(shad->block);
    RQConstantType ct = (RQConstantType)RQ_PopFromQueue<unsigned int>(qData);
    while (ct != RQCT_MAX)
    {
        switch (ct)
        {
        case RQCT_Float:
        case RQCT_Vec2:
        case RQCT_Vec3:
        case RQCT_Vec4:
        {
            unsigned int index = RQ_PopFromQueue<unsigned int>(qData);
            int count = ct - RQCT_Float + 1;
            const float *data = (const float *)RQ_GetDataQueue(qData, count * sizeof(float));
            if (index < SCV_MAX && shad->vectorOffsets[index] >= 0 && shad->vectorSizes[index] == count &&
                memcmp(block + shad->vectorOffsets[index], data, count * sizeof(float)) != 0)
            {
                memcpy(block + shad->vectorOffsets[index], data, count * sizeof(float));
                shad->blockDirty = true;
            }
            break;
        }
        case RQCT_Mat33:
        case RQCT_Mat44:
        {
            unsigned int index = RQ_PopFromQueue<unsigned int>(qData);
            const float *data = (const float *)RQ_GetDataQueue(qData, sizeof(float) * 16);
            int size = ct == RQCT_Mat33 ? 9 : 16;
            if (index < SCM_MAX && shad->matrixOffsets[index] >= 0 && shad->matrixSizes[index] == size)
            {
                float *to = (float *)(block + shad->matrixOffsets[index]);
                if (size == 16)
                    memcpy(to, data, sizeof(float) * 16);
                else
                {
                    // RQES2Shader.cpp's 3x3 of the 4x4, a column a vec4 in std140
                    for (int c = 0; c < 3; c++)
                        for (int r = 0; r < 3; r++)
                            to[c * 4 + r] = data[c * 4 + r];
                }
                shad->blockDirty = true;
            }
            break;
        }
        case RQCT_Bones:
        {
            int boneCount = RQ_PopFromQueue<int>(qData);
            const float *data = (const float *)RQ_GetDataQueue(qData, boneCount * 4 * sizeof(float));
            if (shad->bonesOffset >= 0)
            {
                unsigned count = (unsigned)boneCount < shad->bonesCapacity ? boneCount : shad->bonesCapacity;
                memcpy(block + shad->bonesOffset, data, count * 4 * sizeof(float));
                shad->blockDirty = true;
            }
            break;
        }
        case RQCT_Attribute:
        {
            RQ_PopFromQueue<unsigned int>(qData);
            memcpy(mtlConstantColor, RQ_GetDataQueue(qData, sizeof(float) * 4), sizeof(mtlConstantColor));
            break;
        }
        default:
            break;
        }
        ct = (RQConstantType)RQ_PopFromQueue<unsigned int>(qData);
    }
}

void RQ_Command_rqDeleteShader(char *&qData)
{
    MTLRQShader *shader = RQ_PopFromQueue<MTLRQShader *>(qData);
    delete shader;
}
