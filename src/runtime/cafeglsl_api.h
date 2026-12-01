#pragma once

#include <gx2/shaders.h>

// ABI declarations for the CafeGLSL RPL. The compiler is a runtime dependency
// loaded through OSDynLoad, so the Wii U build does not need to link against
// or vendor the proprietary compiler implementation.
enum GLSL_COMPILER_FLAG {
    GLSL_COMPILER_FLAG_NONE = 0,
    GLSL_COMPILER_FLAG_GENERATE_DISASSEMBLY = 1 << 0,
    GLSL_COMPILER_FLAG_PRINT_DISASSEMBLY_TO_STDERR = 1 << 0
};

enum GLSLCompileMode {
    GLSL_COMPILE_AUTO = 0,
    GLSL_COMPILE_REGISTER = 1,
    GLSL_COMPILE_BLOCK = 2
};

constexpr GX2ShaderMode GLSL_SHADER_MODE_ERROR =
    static_cast<GX2ShaderMode>(-1);

using CafeGLSLCompileShaderPair = GX2ShaderMode (*)(
    const char* vertexSource,
    const char* pixelSource,
    GLSLCompileMode requestedMode,
    GX2VertexShader** vertexOut,
    GX2PixelShader** pixelOut,
    char* infoLogOut,
    int infoLogMaxLength,
    GLSL_COMPILER_FLAG flags);

using CafeGLSLInit = void (*)();
using CafeGLSLShutdown = void (*)();
using CafeGLSLFreeShaders = void (*)(GX2VertexShader*, GX2PixelShader*);
