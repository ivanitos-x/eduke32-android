// Original Android Classic cold setup. All dispatch and resource handles are caller-owned.
static bool LoadPaletteGL(AndroidPaletteGL &gles)
{
#define LOAD_GLES(name) \
        gles.name = reinterpret_cast<decltype(gles.name)>(SDL_GL_GetProcAddress("gl" #name)); \
        if (!gles.name) { SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Classic surface: missing gl" #name); return false; }
        LOAD_GLES(ActiveTexture)
        LOAD_GLES(AttachShader)
        LOAD_GLES(BindAttribLocation)
        LOAD_GLES(BindBuffer)
        LOAD_GLES(BindFramebuffer)
        LOAD_GLES(BindTexture)
        LOAD_GLES(BufferData)
        LOAD_GLES(ColorMask)
        LOAD_GLES(CompileShader)
        LOAD_GLES(CreateProgram)
        LOAD_GLES(CreateShader)
        LOAD_GLES(DeleteBuffers)
        LOAD_GLES(DeleteProgram)
        LOAD_GLES(DeleteShader)
        LOAD_GLES(DeleteTextures)
        LOAD_GLES(Disable)
        LOAD_GLES(DisableVertexAttribArray)
        LOAD_GLES(DrawArrays)
        LOAD_GLES(Enable)
        LOAD_GLES(EnableVertexAttribArray)
        LOAD_GLES(GenBuffers)
        LOAD_GLES(GenTextures)
        LOAD_GLES(GetBooleanv)
        LOAD_GLES(GetIntegerv)
        LOAD_GLES(GetProgramiv)
        LOAD_GLES(GetProgramInfoLog)
        LOAD_GLES(GetShaderiv)
        LOAD_GLES(GetShaderInfoLog)
        LOAD_GLES(GetString)
        LOAD_GLES(GetUniformLocation)
        LOAD_GLES(GetVertexAttribiv)
        LOAD_GLES(GetVertexAttribPointerv)
        LOAD_GLES(IsEnabled)
        LOAD_GLES(LinkProgram)
        LOAD_GLES(PixelStorei)
        LOAD_GLES(ShaderSource)
        LOAD_GLES(TexImage2D)
        LOAD_GLES(TexParameteri)
        LOAD_GLES(TexSubImage2D)
        LOAD_GLES(Uniform1i)
        LOAD_GLES(Uniform3f)
        LOAD_GLES(UseProgram)
        LOAD_GLES(VertexAttribPointer)
        LOAD_GLES(Viewport)
#undef LOAD_GLES

        auto const version = reinterpret_cast<char const *>(gles.GetString(GL_VERSION));
        bool const coreArrays = version && Bstrncmp(version, "OpenGL ES 3", 11) == 0;
        auto const extensions = coreArrays ? nullptr : reinterpret_cast<char const *>(gles.GetString(GL_EXTENSIONS));
        if (coreArrays || (extensions && Bstrstr(extensions, "GL_OES_vertex_array_object")))
        {
            gles.BindVertexArray = reinterpret_cast<decltype(gles.BindVertexArray)>(
                SDL_GL_GetProcAddress(coreArrays ? "glBindVertexArray" : "glBindVertexArrayOES"));
            gles.DeleteVertexArrays = reinterpret_cast<decltype(gles.DeleteVertexArrays)>(
                SDL_GL_GetProcAddress(coreArrays ? "glDeleteVertexArrays" : "glDeleteVertexArraysOES"));
            gles.GenVertexArrays = reinterpret_cast<decltype(gles.GenVertexArrays)>(
                SDL_GL_GetProcAddress(coreArrays ? "glGenVertexArrays" : "glGenVertexArraysOES"));
        }
        return true;
    }

static GLuint CompileShader(AndroidPaletteGL &gles, GLenum type, char const *source)
{
    GLuint const shader = gles.CreateShader(type);
    gles.ShaderSource(shader, 1, &source, nullptr);
    gles.CompileShader(shader);
    GLint compiled = 0;
    gles.GetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (compiled)
        return shader;

    char message[512] = {};
    gles.GetShaderInfoLog(shader, sizeof(message), nullptr, message);
    SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Classic GLES shader: %s", message);
    gles.DeleteShader(shader);
    return 0;
}

static GLuint CreatePaletteProgram(AndroidPaletteGL &gles)
{
    static constexpr char vertex[] = R"(
        attribute vec2 position;
        attribute vec2 coordinate;
        varying vec2 uv;
        void main() {
            gl_Position = vec4(position, 0.0, 1.0);
            uv = coordinate;
        }
    )";
    static constexpr char fragment[] = R"(
        precision mediump float;
        varying vec2 uv;
        uniform sampler2D indices;
        uniform sampler2D colors;
        uniform vec3 correction;
        void main() {
            float index = texture2D(indices, uv).r;
            vec3 rgb = texture2D(colors, vec2((index * 255.0 + 0.5) / 256.0, 0.5)).rgb;
            float luma = dot(rgb, vec3(0.2126, 0.7152, 0.0722));
            rgb = mix(vec3(luma), rgb, correction.z);
            gl_FragColor = vec4((rgb - 0.5) * correction.y + correction.x - 0.5, 1.0);
        }
    )";
    GLuint const vs = CompileShader(gles, GL_VERTEX_SHADER, vertex);
    GLuint const fs = vs ? CompileShader(gles, GL_FRAGMENT_SHADER, fragment) : 0;
    if (!fs)
    {
        gles.DeleteShader(vs);
        return 0;
    }

    GLuint const result = gles.CreateProgram();
    gles.AttachShader(result, vs);
    gles.AttachShader(result, fs);
    gles.BindAttribLocation(result, 0, "position");
    gles.BindAttribLocation(result, 1, "coordinate");
    gles.LinkProgram(result);
    gles.DeleteShader(vs);
    gles.DeleteShader(fs);

    GLint linked = 0;
    gles.GetProgramiv(result, GL_LINK_STATUS, &linked);
    if (linked)
        return result;

    char message[512] = {};
    gles.GetProgramInfoLog(result, sizeof(message), nullptr, message);
    SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Classic GLES program: %s", message);
    gles.DeleteProgram(result);
    return 0;
}

static void AllocateTexture(AndroidPaletteGL &gles, GLuint texture, GLenum format, int width, int height)
{
    gles.BindTexture(GL_TEXTURE_2D, texture);
    gles.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    gles.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    gles.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    gles.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    gles.TexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, nullptr);
}

static bool InitializePaletteGL(AndroidPaletteGL &gles, int width, int height,
                                GLuint &program, GLuint &quad, GLuint &vertexArray,
                                GLuint *textures, GLint &correction,
                                void (*bindVertices)(), void (*setPalette)(void *), void *colors)
{
    if (!LoadPaletteGL(gles) || !(program = CreatePaletteProgram(gles)))
        return false;

    GLint previousProgram, previousBuffer, previousTexture;
    gles.GetIntegerv(GL_CURRENT_PROGRAM, &previousProgram);
    gles.GetIntegerv(GL_ARRAY_BUFFER_BINDING, &previousBuffer);
    gles.GetIntegerv(GL_TEXTURE_BINDING_2D, &previousTexture);

    gles.UseProgram(program);
    gles.Uniform1i(gles.GetUniformLocation(program, "indices"), 0);
    gles.Uniform1i(gles.GetUniformLocation(program, "colors"), 1);
    correction = gles.GetUniformLocation(program, "correction");

    static constexpr GLfloat vertices[] = {
        -1,  1, 0, 0, -1, -1, 0, 1,
         1,  1, 1, 0,  1, -1, 1, 1,
    };
    gles.GenBuffers(1, &quad);
    gles.BindBuffer(GL_ARRAY_BUFFER, quad);
    gles.BufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    if (gles.GenVertexArrays && gles.BindVertexArray && gles.DeleteVertexArrays)
    {
        GLint previousArray;
        gles.GetIntegerv(GL_VERTEX_ARRAY_BINDING, &previousArray);
        gles.GenVertexArrays(1, &vertexArray);
        if (vertexArray)
        {
            gles.BindVertexArray(vertexArray);
            bindVertices();
            gles.BindVertexArray(previousArray);
        }
    }
    gles.GenTextures(2, textures);
    AllocateTexture(gles, textures[0], GL_LUMINANCE, width, height);
    AllocateTexture(gles, textures[1], GL_RGBA, 256, 1);
    setPalette(colors);

    gles.BindTexture(GL_TEXTURE_2D, previousTexture);
    gles.BindBuffer(GL_ARRAY_BUFFER, previousBuffer);
    gles.UseProgram(previousProgram);
    return true;
}
