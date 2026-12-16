using WglGetProcAddressFn = PROC(WINAPI*)(const char*);
using GlGetStringFn = const unsigned char*(WINAPI*)(unsigned int);
using GlGetErrorFn = unsigned int(WINAPI*)();
using GlUintFn = void(WINAPI*)(unsigned int);
using GlBlendFuncFn = void(WINAPI*)(unsigned int, unsigned int);
using GlBlendFuncSeparateFn = void(WINAPI*)(unsigned int, unsigned int, unsigned int, unsigned int);
using GlViewportFn = void(WINAPI*)(int, int, int, int);
using GlDrawArraysFn = void(WINAPI*)(unsigned int, int, int);
using GlCreateShaderFn = unsigned int(WINAPI*)(unsigned int);
using GlShaderSourceFn = void(WINAPI*)(unsigned int, int, const char* const*, const int*);
using GlGetivFn = void(WINAPI*)(unsigned int, unsigned int, int*);
using GlInfoLogFn = void(WINAPI*)(unsigned int, int, int*, char*);
using GlCreateProgramFn = unsigned int(WINAPI*)();
using GlAttachShaderFn = void(WINAPI*)(unsigned int, unsigned int);
using GlBindAttribLocationFn = void(WINAPI*)(unsigned int, unsigned int, const char*);
using GlGetUniformLocationFn = int(WINAPI*)(unsigned int, const char*);
using GlUniform2fFn = void(WINAPI*)(int, float, float);
using GlGenFn = void(WINAPI*)(int, unsigned int*);
using GlBindBufferFn = void(WINAPI*)(unsigned int, unsigned int);
using GlBufferDataFn = void(WINAPI*)(unsigned int, std::intptr_t, const void*, unsigned int);
using GlVertexAttribPointerFn = void(WINAPI*)(unsigned int, int, unsigned int, unsigned char, int, const void*);
using GlUniform1iFn = void(WINAPI*)(int, int);
using GlBindTextureFn = void(WINAPI*)(unsigned int, unsigned int);
using GlTexImage2DFn = void(WINAPI*)(unsigned int, int, int, int, int, int, unsigned int,
                                     unsigned int, const void*);
using GlTexParameteriFn = void(WINAPI*)(unsigned int, unsigned int, int);
using GlPixelStoreiFn = void(WINAPI*)(unsigned int, int);
struct GlShaderFns {
    GlGetStringFn get_string;
    GlGetErrorFn get_error;
    GlBlendFuncFn blend_func;
    GlBlendFuncSeparateFn blend_func_separate;
    GlUintFn blend_equation, use_program, active_texture, compile_shader, link_program,
        bind_vertex_array, enable_attrib, disable_attrib;
    GlViewportFn viewport;
    GlDrawArraysFn draw_arrays;
    GlCreateShaderFn create_shader;
    GlShaderSourceFn shader_source;
    GlGetivFn get_shader_iv, get_program_iv, get_attrib_iv;
    GlInfoLogFn shader_log;
    GlCreateProgramFn create_program;
    GlAttachShaderFn attach_shader;
    GlBindAttribLocationFn bind_attrib_location;
    GlGetUniformLocationFn get_uniform_location;
    GlUniform2fFn uniform2f;
    GlGenFn gen_buffers, gen_vertex_arrays;
    GlBindBufferFn bind_buffer;
    GlBufferDataFn buffer_data;
    GlVertexAttribPointerFn attrib_pointer;
    GlUniform1iFn uniform1i;
    GlGenFn gen_textures;
    GlBindTextureFn bind_texture;
    GlTexImage2DFn tex_image_2d;
    GlTexParameteriFn tex_parameteri;
    GlPixelStoreiFn pixel_storei;
    GlUintFn generate_mipmap;
    unsigned int program, vao, vbo;
    int u_screen, u_tex;
    unsigned int white_texture;
    bool tried, ok, broken;
};
GlShaderFns g_sh = {};
constexpr unsigned int kGlTexture2D = 0x0DE1;
constexpr unsigned int kGlTextureBinding2D = 0x8069;

void ShaderLayerFail(const char* step, unsigned int code) {
    g_sh.broken = true;
    char text[200];
    wsprintfA(text, "overlay: shader layer off (%s, GL error 0x%X)", step, code);
    Log(kOwner, text);
}

int g_gl_step_logs = 0;
bool g_gl_frame_bad = false;

void GlStep(const char* step) {
    const unsigned int error = g_sh.get_error();
    if (!error) {
        return;
    }
    g_gl_frame_bad = true;
    if (g_gl_step_logs < 24) {
        ++g_gl_step_logs;
        char text[160];
        wsprintfA(text, "overlay: GL error 0x%X after step '%s'", error, step);
        Log(kOwner, text);
    }
}

unsigned int CompileOverlayShader(unsigned int type, const char* version, const char* body) {
    const char* parts[2] = {version, body};
    const unsigned int shader = g_sh.create_shader(type);
    g_sh.shader_source(shader, 2, parts, nullptr);
    g_sh.compile_shader(shader);
    int ok = 0;
    g_sh.get_shader_iv(shader, 0x8B81, &ok);
    if (!ok) {
        char text[300] = "overlay: shader compile failed: ";
        int len = 0;
        g_sh.shader_log(shader, 200, &len, text + 32);
        Log(kOwner, text);
        return 0;
    }
    return shader;
}

bool PrepareShaderLayer() {
    if (!g_setting_shader_ui) {
        return false;
    }
    if (g_sh.tried) {
        return g_sh.ok && !g_sh.broken;
    }
    g_sh.tried = true;
    HMODULE gl = GetModuleHandleA("opengl32.dll");
    if (!gl || !LoadGlFns()) {
        return false;
    }
    auto wgl = reinterpret_cast<WglGetProcAddressFn>(GetProcAddress(gl, "wglGetProcAddress"));
    if (!wgl) {
        return false;
    }
    auto get = [gl, wgl](const char* name) -> void* {
        void* fn = reinterpret_cast<void*>(GetProcAddress(gl, name));
        return fn ? fn : reinterpret_cast<void*>(wgl(name));
    };
    g_sh.get_string = reinterpret_cast<GlGetStringFn>(get("glGetString"));
    g_sh.get_error = reinterpret_cast<GlGetErrorFn>(get("glGetError"));
    g_sh.blend_func = reinterpret_cast<GlBlendFuncFn>(get("glBlendFunc"));
    g_sh.blend_func_separate = reinterpret_cast<GlBlendFuncSeparateFn>(get("glBlendFuncSeparate"));
    g_sh.blend_equation = reinterpret_cast<GlUintFn>(get("glBlendEquation"));
    g_sh.use_program = reinterpret_cast<GlUintFn>(get("glUseProgram"));
    g_sh.active_texture = reinterpret_cast<GlUintFn>(get("glActiveTexture"));
    g_sh.compile_shader = reinterpret_cast<GlUintFn>(get("glCompileShader"));
    g_sh.link_program = reinterpret_cast<GlUintFn>(get("glLinkProgram"));
    g_sh.bind_vertex_array = reinterpret_cast<GlUintFn>(get("glBindVertexArray"));
    g_sh.enable_attrib = reinterpret_cast<GlUintFn>(get("glEnableVertexAttribArray"));
    g_sh.disable_attrib = reinterpret_cast<GlUintFn>(get("glDisableVertexAttribArray"));
    g_sh.viewport = reinterpret_cast<GlViewportFn>(get("glViewport"));
    g_sh.draw_arrays = reinterpret_cast<GlDrawArraysFn>(get("glDrawArrays"));
    g_sh.create_shader = reinterpret_cast<GlCreateShaderFn>(get("glCreateShader"));
    g_sh.shader_source = reinterpret_cast<GlShaderSourceFn>(get("glShaderSource"));
    g_sh.get_shader_iv = reinterpret_cast<GlGetivFn>(get("glGetShaderiv"));
    g_sh.get_program_iv = reinterpret_cast<GlGetivFn>(get("glGetProgramiv"));
    g_sh.get_attrib_iv = reinterpret_cast<GlGetivFn>(get("glGetVertexAttribiv"));
    g_sh.shader_log = reinterpret_cast<GlInfoLogFn>(get("glGetShaderInfoLog"));
    g_sh.create_program = reinterpret_cast<GlCreateProgramFn>(get("glCreateProgram"));
    g_sh.attach_shader = reinterpret_cast<GlAttachShaderFn>(get("glAttachShader"));
    g_sh.bind_attrib_location = reinterpret_cast<GlBindAttribLocationFn>(get("glBindAttribLocation"));
    g_sh.get_uniform_location = reinterpret_cast<GlGetUniformLocationFn>(get("glGetUniformLocation"));
    g_sh.uniform2f = reinterpret_cast<GlUniform2fFn>(get("glUniform2f"));
    g_sh.gen_buffers = reinterpret_cast<GlGenFn>(get("glGenBuffers"));
    g_sh.gen_vertex_arrays = reinterpret_cast<GlGenFn>(get("glGenVertexArrays"));
    g_sh.bind_buffer = reinterpret_cast<GlBindBufferFn>(get("glBindBuffer"));
    g_sh.buffer_data = reinterpret_cast<GlBufferDataFn>(get("glBufferData"));
    g_sh.attrib_pointer = reinterpret_cast<GlVertexAttribPointerFn>(get("glVertexAttribPointer"));
    g_sh.uniform1i = reinterpret_cast<GlUniform1iFn>(get("glUniform1i"));
    g_sh.gen_textures = reinterpret_cast<GlGenFn>(get("glGenTextures"));
    g_sh.bind_texture = reinterpret_cast<GlBindTextureFn>(get("glBindTexture"));
    g_sh.tex_image_2d = reinterpret_cast<GlTexImage2DFn>(get("glTexImage2D"));
    g_sh.tex_parameteri = reinterpret_cast<GlTexParameteriFn>(get("glTexParameteri"));
    g_sh.pixel_storei = reinterpret_cast<GlPixelStoreiFn>(get("glPixelStorei"));
    g_sh.generate_mipmap = reinterpret_cast<GlUintFn>(get("glGenerateMipmap"));
    if (!g_sh.uniform1i || !g_sh.gen_textures || !g_sh.bind_texture || !g_sh.tex_image_2d ||
        !g_sh.tex_parameteri || !g_sh.pixel_storei ||
!g_sh.get_string || !g_sh.get_error || !g_sh.blend_func || !g_sh.use_program ||
        !g_sh.compile_shader || !g_sh.link_program || !g_sh.enable_attrib ||
        !g_sh.disable_attrib || !g_sh.viewport || !g_sh.draw_arrays || !g_sh.create_shader ||
        !g_sh.shader_source || !g_sh.get_shader_iv || !g_sh.get_program_iv ||
        !g_sh.get_attrib_iv || !g_sh.shader_log || !g_sh.create_program ||
        !g_sh.attach_shader || !g_sh.bind_attrib_location || !g_sh.get_uniform_location ||
        !g_sh.uniform2f || !g_sh.gen_buffers || !g_sh.bind_buffer || !g_sh.buffer_data ||
        !g_sh.attrib_pointer) {
        Log(kOwner, "overlay: shader layer off (missing GL entry points)");
        return false;
    }
    {
        char text[300];
        int profile = 0;
        g_gl.get_integerv(0x9126, &profile);
        const unsigned char* version = g_sh.get_string(0x1F02);
        const unsigned char* glsl = g_sh.get_string(0x8B8C);
        wsprintfA(text, "overlay: GL %s, GLSL %s, profile mask %d",
                  version ? reinterpret_cast<const char*>(version) : "?",
                  glsl ? reinterpret_cast<const char*>(glsl) : "?", profile);
        Log(kOwner, text);
    }
    for (int i = 0; i < 16 && g_sh.get_error() != 0; ++i) {
    }
    static const char kVertex[] =
        "in vec2 a_pos;\nin vec2 a_uv;\nin vec4 a_col;\nout vec2 v_uv;\nout vec4 v_col;\n"
        "uniform vec2 u_screen;\n"
        "void main() {\n  v_uv = a_uv;\n  v_col = a_col;\n"
        "  gl_Position = vec4(a_pos.x / u_screen.x * 2.0 - 1.0,\n"
        "                     1.0 - a_pos.y / u_screen.y * 2.0, 0.0, 1.0);\n}\n";
    static const char kFragment[] =
        "in vec2 v_uv;\nin vec4 v_col;\nout vec4 o_col;\nuniform sampler2D u_tex;\n"
        "void main() { o_col = texture(u_tex, v_uv) * v_col; }\n";
    static const char* const kVersions[2] = {"#version 150\n", "#version 130\n"};
    unsigned int vs = 0;
    unsigned int fs = 0;
    for (const char* version : kVersions) {
        vs = CompileOverlayShader(0x8B31, version, kVertex);
        fs = vs ? CompileOverlayShader(0x8B30, version, kFragment) : 0;
        if (vs && fs) {
            break;
        }
    }
    if (!vs || !fs) {
        g_sh.broken = true;
        return false;
    }
    g_sh.program = g_sh.create_program();
    g_sh.attach_shader(g_sh.program, vs);
    g_sh.attach_shader(g_sh.program, fs);
    g_sh.bind_attrib_location(g_sh.program, 0, "a_pos");
    g_sh.bind_attrib_location(g_sh.program, 1, "a_col");
    g_sh.bind_attrib_location(g_sh.program, 2, "a_uv");
    g_sh.link_program(g_sh.program);
    int linked = 0;
    g_sh.get_program_iv(g_sh.program, 0x8B82, &linked);
    if (!linked) {
        Log(kOwner, "overlay: shader layer off (link failed)");
        g_sh.broken = true;
        return false;
    }
    g_sh.u_screen = g_sh.get_uniform_location(g_sh.program, "u_screen");
    g_sh.u_tex = g_sh.get_uniform_location(g_sh.program, "u_tex");
    g_sh.gen_buffers(1, &g_sh.vbo);
    if (g_sh.gen_vertex_arrays && g_sh.bind_vertex_array) {
        g_sh.gen_vertex_arrays(1, &g_sh.vao);
    }
    {
        int saved_texture = 0;
        g_gl.get_integerv(kGlTextureBinding2D, &saved_texture);
        static const unsigned char kWhite[4] = {255, 255, 255, 255};
        g_sh.gen_textures(1, &g_sh.white_texture);
        g_sh.bind_texture(kGlTexture2D, g_sh.white_texture);
        g_sh.tex_parameteri(kGlTexture2D, 0x2801, 0x2600);
        g_sh.tex_parameteri(kGlTexture2D, 0x2800, 0x2600);
        g_sh.tex_image_2d(kGlTexture2D, 0, 0x8058, 1, 1, 0, 0x1908, 0x1401, kWhite);
        g_sh.bind_texture(kGlTexture2D, static_cast<unsigned int>(saved_texture));
    }
    const unsigned int error = g_sh.get_error();
    if (error) {
        ShaderLayerFail("setup", error);
        return false;
    }
    g_sh.ok = true;
    return true;
}
