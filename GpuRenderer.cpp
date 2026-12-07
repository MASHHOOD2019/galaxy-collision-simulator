// GpuRenderer.cpp
// The single shared OpenGL renderer. See GpuRenderer.h for the design.
// The pipeline is the Phase 1 verified one (proof_compute2.cpp):
// photographic picture quads + compute-shader SSBO particles, HDR
// framebuffer, Gaussian bloom, exponential filmic tone mapping.
// The UI machinery (font atlas, rects, text) is the Phase 1
// GLRenderer code, kept because it was already working.
// Author: Mashhood Ali
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_TRUETYPE_IMPLEMENTATION
#include "GpuRenderer.h"
#include "StarParticle.h"
#include "Physics.h"
#include "stb_image.h"
#include "stb_image_write.h"
#include "stb_truetype.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

GpuRenderer g_renderer;

GpuRenderer::GpuRenderer()
    : width(0), height(0),
      vpX(0.0f), vpY(0.0f), vpW(0.0f), vpH(0.0f),
      bgBuiltW(-1.0f), bgBuiltH(-1.0f),
      viewScale(1.0f), camZoom(1.0f),
      compProg(0), galaxyProg(0), picProg(0), brightProg(0),
      blurProg(0), compositeProg(0), solidProg(0), textProg(0),
      vao(0), quadVAO(0), quadVBO(0),
      picVAO(0), picVBO(0), uiVAO(0), uiVBO(0),
      sceneFBO(0), sceneTex(0),
      brightFBO(0), brightTex(0), pingFBO(0), pingTex(0),
      pongFBO(0), pongTex(0),
      ssbo(0), field(NULL), initialField(NULL), fieldCount(0),
      starPercent(100), activeParticles(0),
      bridgeStart(0), bgStart(0),
      rangeStart(), rangeCount(), rangeNum(0), intruderActive(false),
      blueTex(0), goldTex(0),
      fontTexReg(0), fontTexBold(0),
      glyphRegAscii(NULL), glyphBoldAscii(NULL),
      glyphRegSym(NULL), glyphBoldSym(NULL),
      atlasReg(NULL), atlasBold(NULL),
      ready(false)
{
    camPan.x = 0.0f;
    camPan.y = 0.0f;
}

// ---- small helpers (file-local) ----

static char* ReadWholeFile(const char* path, long* outSize)
{
    FILE* f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    char* buf = (char*)malloc((size_t)size + 1);
    if (!buf) { fclose(f); return NULL; }
    if (fread(buf, 1, (size_t)size, f) != (size_t)size)
    {
        free(buf);
        fclose(f);
        return NULL;
    }
    buf[size] = '\0';
    fclose(f);
    if (outSize) *outSize = size;
    return buf;
}

void GpuRenderer::ResolvePath(const char* sub, char* out, int outSize)
{
    // The exe may run from the project root ("shaders/...") or from
    // x64/Release ("../shaders/..."). Take the first one that exists.
    FILE* f = fopen(sub, "rb");
    if (f)
    {
        fclose(f);
        int i = 0;
        while (sub[i] != '\0' && i < outSize - 1)
        {
            out[i] = sub[i];
            i++;
        }
        out[i] = '\0';
        return;
    }
    char second[512];
    snprintf(second, sizeof(second), "../%s", sub);
    f = fopen(second, "rb");
    if (f)
    {
        fclose(f);
        int i = 0;
        while (second[i] != '\0' && i < outSize - 1)
        {
            out[i] = second[i];
            i++;
        }
        out[i] = '\0';
        return;
    }
    // Neither exists: return the first path so the error message
    // names the file the code wanted.
    int i = 0;
    while (sub[i] != '\0' && i < outSize - 1)
    {
        out[i] = sub[i];
        i++;
    }
    out[i] = '\0';
}

GLuint GpuRenderer::LoadCompute(const char* path)
{
    char full[512];
    ResolvePath(path, full, sizeof(full));
    char* src = ReadWholeFile(full, NULL);
    if (!src)
    {
        printf("GpuRenderer: cannot read %s\n", full);
        return 0;
    }
    GLuint sh = glCreateShader(GL_COMPUTE_SHADER);
    glShaderSource(sh, 1, (const char**)&src, NULL);
    glCompileShader(sh);
    GLint ok = 0;
    glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok)
    {
        char log[2048];
        glGetShaderInfoLog(sh, 2048, NULL, log);
        printf("GpuRenderer: compute shader %s failed:\n%s\n", full, log);
        free(src);
        return 0;
    }
    GLuint prog = glCreateProgram();
    glAttachShader(prog, sh);
    glLinkProgram(prog);
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok)
    {
        char log[2048];
        glGetProgramInfoLog(prog, 2048, NULL, log);
        printf("GpuRenderer: compute program %s failed to link:\n%s\n",
               full, log);
        free(src);
        return 0;
    }
    glDeleteShader(sh);
    free(src);
    return prog;
}

GLuint GpuRenderer::LoadProgram(const char* vsPath, const char* fsPath)
{
    char vsFull[512], fsFull[512];
    ResolvePath(vsPath, vsFull, sizeof(vsFull));
    ResolvePath(fsPath, fsFull, sizeof(fsFull));
    char* vsSrc = ReadWholeFile(vsFull, NULL);
    char* fsSrc = ReadWholeFile(fsFull, NULL);
    if (!vsSrc || !fsSrc)
    {
        printf("GpuRenderer: could not read shader %s or %s\n",
               vsFull, fsFull);
        free(vsSrc);
        free(fsSrc);
        return 0;
    }
    GLuint vs = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vs, 1, (const char**)&vsSrc, NULL);
    glCompileShader(vs);
    GLint ok = 0;
    glGetShaderiv(vs, GL_COMPILE_STATUS, &ok);
    if (!ok)
    {
        char log[2048];
        glGetShaderInfoLog(vs, 2048, NULL, log);
        printf("GpuRenderer: vertex shader %s failed:\n%s\n", vsFull, log);
        free(vsSrc); free(fsSrc);
        return 0;
    }
    GLuint fs = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fs, 1, (const char**)&fsSrc, NULL);
    glCompileShader(fs);
    glGetShaderiv(fs, GL_COMPILE_STATUS, &ok);
    if (!ok)
    {
        char log[2048];
        glGetShaderInfoLog(fs, 2048, NULL, log);
        printf("GpuRenderer: fragment shader %s failed:\n%s\n", fsFull, log);
        free(vsSrc); free(fsSrc);
        return 0;
    }
    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok)
    {
        char log[2048];
        glGetProgramInfoLog(prog, 2048, NULL, log);
        printf("GpuRenderer: program %s + %s failed to link:\n%s\n",
               vsFull, fsFull, log);
        free(vsSrc); free(fsSrc);
        return 0;
    }
    glDeleteShader(vs);
    glDeleteShader(fs);
    free(vsSrc);
    free(fsSrc);
    return prog;
}

GLuint GpuRenderer::MakeFBO(GLuint& texOut)
{
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    // RGBA16F: a 16-bit float per channel, so bright values above 1.0
    // (HDR) are stored without clipping. A normal 8-bit texture would
    // clip every bright core to white.
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, width, height, 0,
                 GL_RGBA, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    GLuint fbo = 0;
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                           GL_TEXTURE_2D, tex, 0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
    {
        printf("GpuRenderer: framebuffer incomplete\n");
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    texOut = tex;
    return fbo;
}

GLuint GpuRenderer::LoadTexture(const char* path)
{
    char full[512];
    ResolvePath(path, full, sizeof(full));
    int w = 0, h = 0, channels = 0;
    unsigned char* data = stbi_load(full, &w, &h, &channels, 4);
    if (!data)
    {
        printf("GpuRenderer: could not load texture %s\n", full);
        return 0;
    }
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    // GL_SRGB8_ALPHA8: the picture is stored in sRGB, so OpenGL
    // converts it to linear light when it reads it. That keeps the
    // picture's contrast: without it the picture is washed out, and
    // the filmic pass would then double-correct it.
    glTexImage2D(GL_TEXTURE_2D, 0, GL_SRGB8_ALPHA8, w, h, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, data);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    stbi_image_free(data);
    printf("GpuRenderer: loaded texture %s (%dx%d)\n", full, w, h);
    return tex;
}

bool GpuRenderer::BakeFont(bool bold)
{
    char full[512];
    ResolvePath(bold ? "assets/fonts/DejaVuSans-Bold.ttf"
                     : "assets/fonts/DejaVuSans.ttf", full, sizeof(full));
    long fontSize = 0;
    unsigned char* fontData = (unsigned char*)ReadWholeFile(full, &fontSize);
    if (!fontData)
    {
        printf("GpuRenderer: could not read font %s\n", full);
        return false;
    }
    // One atlas bitmap per weight.
    unsigned char* atlas = (unsigned char*)calloc(
        (size_t)FONT_ATLAS_SIZE * (size_t)FONT_ATLAS_SIZE, 1);
    if (!atlas) { free(fontData); return false; }

    // Glyph storage: 95 printable ASCII + 5 symbols.
    stbtt_packedchar* asciiGlyphs =
        (stbtt_packedchar*)calloc(95, sizeof(stbtt_packedchar));
    stbtt_packedchar* symGlyphs =
        (stbtt_packedchar*)calloc(5, sizeof(stbtt_packedchar));
    if (!asciiGlyphs || !symGlyphs)
    {
        free(fontData); free(atlas);
        free(asciiGlyphs); free(symGlyphs);
        return false;
    }
    const int syms[5] = { SYM_BULLET, SYM_PLAY, SYM_RESET,
                          SYM_CHECK, SYM_PAUSE };
    stbtt_pack_range ranges[6];
    memset(ranges, 0, sizeof(ranges));
    ranges[0].font_size = FONT_BAKE_SIZE;
    ranges[0].first_unicode_codepoint_in_range = 32;
    ranges[0].num_chars = 95;
    ranges[0].chardata_for_range = asciiGlyphs;
    for (int i = 0; i < 5; i++)
    {
        ranges[1 + i].font_size = FONT_BAKE_SIZE;
        ranges[1 + i].first_unicode_codepoint_in_range = syms[i];
        ranges[1 + i].num_chars = 1;
        ranges[1 + i].chardata_for_range = &symGlyphs[i];
    }
    stbtt_pack_context pc;
    stbtt_PackBegin(&pc, atlas, FONT_ATLAS_SIZE, FONT_ATLAS_SIZE,
                    0, 1, NULL);
    stbtt_PackSetOversampling(&pc, 2, 2);
    stbtt_PackFontRanges(&pc, fontData, 0, ranges, 6);
    stbtt_PackEnd(&pc);
    free(fontData);

    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, FONT_ATLAS_SIZE,
                 FONT_ATLAS_SIZE, 0, GL_RED, GL_UNSIGNED_BYTE, atlas);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    if (bold)
    {
        fontTexBold = tex;
        glyphBoldAscii = asciiGlyphs;
        glyphBoldSym = symGlyphs;
        atlasBold = atlas;
    }
    else
    {
        fontTexReg = tex;
        glyphRegAscii = asciiGlyphs;
        glyphRegSym = symGlyphs;
        atlasReg = atlas;
    }
    return true;
}

const void* GpuRenderer::FindGlyph(int codepoint, bool bold) const
{
    if (codepoint >= 32 && codepoint <= 126)
    {
        const stbtt_packedchar* arr = bold
            ? (const stbtt_packedchar*)glyphBoldAscii
            : (const stbtt_packedchar*)glyphRegAscii;
        if (!arr) return NULL;
        return &arr[codepoint - 32];
    }
    const int syms[5] = { SYM_BULLET, SYM_PLAY, SYM_RESET,
                          SYM_CHECK, SYM_PAUSE };
    for (int i = 0; i < 5; i++)
    {
        if (codepoint == syms[i])
        {
            const stbtt_packedchar* arr = bold
                ? (const stbtt_packedchar*)glyphBoldSym
                : (const stbtt_packedchar*)glyphRegSym;
            if (!arr) return NULL;
            return &arr[i];
        }
    }
    return NULL;
}

int GpuRenderer::DecodeUTF8(const char*& p)
{
    unsigned char c = (unsigned char)*p;
    if (c == 0) return 0;
    if (c < 0x80) { p += 1; return c; }
    if ((c & 0xE0) == 0xC0)
    {
        int cp = (c & 0x1F) << 6;
        cp |= ((unsigned char)p[1] & 0x3F);
        p += 2;
        return cp;
    }
    if ((c & 0xF0) == 0xE0)
    {
        int cp = (c & 0x0F) << 12;
        cp |= ((unsigned char)p[1] & 0x3F) << 6;
        cp |= ((unsigned char)p[2] & 0x3F);
        p += 3;
        return cp;
    }
    if ((c & 0xF8) == 0xF0)
    {
        int cp = (c & 0x07) << 18;
        cp |= ((unsigned char)p[1] & 0x3F) << 12;
        cp |= ((unsigned char)p[2] & 0x3F) << 6;
        cp |= ((unsigned char)p[3] & 0x3F);
        p += 4;
        return cp;
    }
    p += 1;
    return (int)'?';
}

bool GpuRenderer::Init(int w, int h)
{
    width = w;
    height = h;

    compProg = LoadCompute("shaders/galaxy_sim.comp");
    galaxyProg = LoadProgram("shaders/galaxy.vert", "shaders/galaxy.frag");
    picProg = LoadProgram("shaders/galaxy_quad.vs", "shaders/galaxy_quad.fs");
    brightProg = LoadProgram("shaders/quad.vs", "shaders/bright.fs");
    blurProg = LoadProgram("shaders/quad.vs", "shaders/blur.fs");
    compositeProg = LoadProgram("shaders/quad.vs", "shaders/composite.fs");
    solidProg = LoadProgram("shaders/galaxy_quad.vs", "shaders/solid.fs");
    textProg = LoadProgram("shaders/text.vs", "shaders/text.fs");
    if (!compProg || !galaxyProg || !picProg || !brightProg ||
        !blurProg || !compositeProg || !solidProg || !textProg)
    {
        printf("GpuRenderer: a shader failed to load\n");
        return false;
    }

    // Compute shader uniforms that never change (set once).
    glUseProgram(compProg);
    glUniform1f(glGetUniformLocation(compProg, "uG"), GRAVITY);
    glUniform1f(glGetUniformLocation(compProg, "uSoftening"), SOFTENING);
    glUniform1f(glGetUniformLocation(compProg, "uDt"), FIXED_DT);

    // Empty VAO: the galaxy vertex shader reads the SSBO by
    // gl_VertexID, so no VBO is needed.
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);

    // Fullscreen quad (NDC, for bright/blur/composite).
    float quadVerts[16] = {
        -1.0f, -1.0f, 0.0f, 0.0f,
         1.0f, -1.0f, 1.0f, 0.0f,
         1.0f,  1.0f, 1.0f, 1.0f,
        -1.0f,  1.0f, 0.0f, 1.0f
    };
    glGenVertexArrays(1, &quadVAO);
    glGenBuffers(1, &quadVBO);
    glBindVertexArray(quadVAO);
    glBindBuffer(GL_ARRAY_BUFFER, quadVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quadVerts), quadVerts,
                 GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 4,
                          (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 4,
                          (void*)(sizeof(float) * 2));
    glBindVertexArray(0);

    // Picture quad: 4 corners, each (x, y, u, v). Dynamic.
    glGenVertexArrays(1, &picVAO);
    glGenBuffers(1, &picVBO);
    glBindVertexArray(picVAO);
    glBindBuffer(GL_ARRAY_BUFFER, picVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(float) * 4 * 4, NULL,
                 GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 4,
                          (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 4,
                          (void*)(sizeof(float) * 2));
    glBindVertexArray(0);

    // UI quad: same layout as the picture quad, dynamic, reused for
    // rectangles and for text glyphs. Sized for the longest text
    // (1024 glyphs x 24 floats), so no text can overflow it.
    glGenVertexArrays(1, &uiVAO);
    glGenBuffers(1, &uiVBO);
    glBindVertexArray(uiVAO);
    glBindBuffer(GL_ARRAY_BUFFER, uiVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(float) * 24 * 1024, NULL,
                 GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 4,
                          (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 4,
                          (void*)(sizeof(float) * 2));
    glBindVertexArray(0);

    // Framebuffers (all RGBA16F).
    sceneFBO = MakeFBO(sceneTex);
    brightFBO = MakeFBO(brightTex);
    pingFBO = MakeFBO(pingTex);
    pongFBO = MakeFBO(pongTex);

    // Galaxy pictures (sRGB).
    blueTex = LoadTexture("assets/galaxy_blue.png");
    goldTex = LoadTexture("assets/galaxy_gold.png");
    if (!blueTex || !goldTex)
    {
        printf("GpuRenderer: a galaxy texture failed to load\n");
        return false;
    }

    // Fonts (regular + bold, with the five UI symbols).
    if (!BakeFont(false) || !BakeFont(true))
    {
        printf("GpuRenderer: a font failed to bake\n");
        return false;
    }

    // The SSBO particle field (allocated once, filled by the engine).
    glGenBuffers(1, &ssbo);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, ssbo);
    glBufferData(GL_SHADER_STORAGE_BUFFER,
                 sizeof(GpuParticle) * (size_t)SSBO_TOTAL,
                 NULL, GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, ssbo);
    field = (GpuParticle*)calloc((size_t)SSBO_TOTAL, sizeof(GpuParticle));
    initialField = (GpuParticle*)calloc((size_t)SSBO_TOTAL,
                                        sizeof(GpuParticle));
    if (!field || !initialField)
    {
        printf("GpuRenderer: could not allocate the particle field\n");
        return false;
    }
    fieldCount = 0;
    bridgeStart = 0;
    bgStart = 0;

    // Stars are round glows: the point size comes from the shader.
    glEnable(GL_PROGRAM_POINT_SIZE);
    glDepthMask(GL_FALSE);
    glDisable(GL_DEPTH_TEST);
    // UI text and rectangles use normal (non-additive) blending.
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    ready = true;
    return true;
}

void GpuRenderer::Resize(int w, int h)
{
    width = w;
    height = h;
    // Recreate the four framebuffers at the new size.
    GLuint oldTex[4] = { sceneTex, brightTex, pingTex, pongTex };
    GLuint oldFbo[4] = { sceneFBO, brightFBO, pingFBO, pongFBO };
    glDeleteFramebuffers(4, oldFbo);
    glDeleteTextures(4, oldTex);
    sceneFBO = MakeFBO(sceneTex);
    brightFBO = MakeFBO(brightTex);
    pingFBO = MakeFBO(pingTex);
    pongFBO = MakeFBO(pongTex);
    // The background stars live in viewport pixels, so rebuild them
    // for the new viewport size.
    BuildBackgroundStars();
}

void GpuRenderer::Shutdown()
{
    if (!ready) return;
    glDeleteProgram(compProg);
    glDeleteProgram(galaxyProg);
    glDeleteProgram(picProg);
    glDeleteProgram(brightProg);
    glDeleteProgram(blurProg);
    glDeleteProgram(compositeProg);
    glDeleteProgram(solidProg);
    glDeleteProgram(textProg);
    glDeleteVertexArrays(1, &vao);
    glDeleteVertexArrays(1, &quadVAO);
    glDeleteBuffers(1, &quadVBO);
    glDeleteVertexArrays(1, &picVAO);
    glDeleteBuffers(1, &picVBO);
    glDeleteVertexArrays(1, &uiVAO);
    glDeleteBuffers(1, &uiVBO);
    GLuint fbos[4] = { sceneFBO, brightFBO, pingFBO, pongFBO };
    GLuint texs[4] = { sceneTex, brightTex, pingTex, pongTex };
    glDeleteFramebuffers(4, fbos);
    glDeleteTextures(4, texs);
    glDeleteBuffers(1, &ssbo);
    glDeleteTextures(1, &blueTex);
    glDeleteTextures(1, &goldTex);
    glDeleteTextures(1, &fontTexReg);
    glDeleteTextures(1, &fontTexBold);
    free(glyphRegAscii); free(glyphBoldAscii);
    free(glyphRegSym); free(glyphBoldSym);
    free(atlasReg); free(atlasBold);
    free(field); free(initialField);
    field = NULL;
    initialField = NULL;
    ready = false;
}

// ---- view transform ----

void GpuRenderer::SetViewport(float x, float y, float w, float h)
{
    vpX = x;
    vpY = y;
    vpW = w;
    vpH = h;
    // The 1920x1080 world is scaled to FIT inside the viewport,
    // centred, so the whole collision is always visible.
    float sx = vpW / (float)WORLD_WIDTH;
    float sy = vpH / (float)WORLD_HEIGHT;
    viewScale = (sx < sy) ? sx : sy;
    // The background stars live in viewport pixels, so they must be
    // rebuilt when the viewport size changes (menu = full window,
    // workspace = centre column). They are also NOT built at
    // startup: BuildField runs before the first SetViewport, when
    // the viewport is still 0x0, so this is where they first get
    // built. Rebuild only when the size actually changed.
    if ((vpW != bgBuiltW || vpH != bgBuiltH) && BuildBackgroundStars())
    {
        bgBuiltW = vpW;
        bgBuiltH = vpH;
    }
}

void GpuRenderer::SetCamera(float zoom, Vec2 panWorld)
{
    camZoom = zoom;
    camPan = panWorld;
}

Vec2 GpuRenderer::WorldToScreen(float wx, float wy) const
{
    // World -> view (zoom about the world centre, then pan) ->
    // window (scale to fit the viewport, centred).
    Vec2 out;
    float vx = (wx - (float)WORLD_CX) * camZoom + (float)WORLD_CX + camPan.x;
    float vy = (wy - (float)WORLD_CY) * camZoom + (float)WORLD_CY + camPan.y;
    out.x = vpX + vpW * 0.5f + (vx - (float)WORLD_CX) * viewScale;
    out.y = vpY + vpH * 0.5f + (vy - (float)WORLD_CY) * viewScale;
    return out;
}

// ---- the GPU particle field ----
// A tiny local random generator (LCG) for the bridge and background
// stars, so they never disturb the global rand() state the galaxies
// use for their generation.
static unsigned int lcgState = 1234567u;
static float Lcg01()
{
    lcgState = lcgState * 1664525u + 1013904223u;
    return (float)((lcgState >> 8) & 0xFFFFFF) / 16777216.0f;
}
static float LcgGaussian()
{
    float u1 = Lcg01();
    float u2 = Lcg01();
    if (u1 < 1e-6f) u1 = 1e-6f;
    return sqrtf(-2.0f * logf(u1)) * cosf(2.0f * (float)M_PI * u2);
}

int GpuRenderer::AddGalaxyField(const StarParticle* stars, int count)
{
    if (!field || count <= 0) return -1;
    int start = fieldCount;
    if (start + count > SSBO_TOTAL)
    {
        printf("GpuRenderer: particle field is full\n");
        return -1;
    }
    // Convert each StarParticle (the class-side model) into the
    // SSBO layout. The colour is already linear HDR (the galaxy
    // generation converts its hex palettes), so it is copied as-is.
    for (int i = 0; i < count; i++)
    {
        GpuParticle& p = field[start + i];
        const StarParticle& s = stars[i];
        ColorF c = s.GetColor();
        p.px = s.GetX(); p.py = s.GetY(); p.pz = 0.0f;
        p.psize = s.GetSize();
        p.vx = s.GetVx(); p.vy = s.GetVy(); p.vz = 0.0f;
        p.lum = s.GetLum();
        p.r = c.r; p.g = c.g; p.b = c.b;
        p.layer = (float)s.GetLayer();
    }
    // Remember this range (0 = Milky Way, 1 = Andromeda, 2 = intruder)
    // so StepPhysics can dispatch the compute shader per galaxy.
    if (rangeNum < 3)
    {
        rangeStart[rangeNum] = start;
        rangeCount[rangeNum] = count;
        rangeNum++;
    }
    fieldCount = start + count;
    return start;
}

void GpuRenderer::UploadRange(int start, const StarParticle* stars, int count)
{
    if (!field || start < 0 || count <= 0) return;
    if (start + count > SSBO_TOTAL) return;
    // Same conversion as AddGalaxyField, but in place: the range was
    // already reserved (with invisible dummy stars), and the real
    // stars replace them. The CPU copy is updated too, so a later
    // ResetField restores these stars.
    for (int i = 0; i < count; i++)
    {
        GpuParticle& p = field[start + i];
        const StarParticle& s = stars[i];
        ColorF c = s.GetColor();
        p.px = s.GetX(); p.py = s.GetY(); p.pz = 0.0f;
        p.psize = s.GetSize();
        p.vx = s.GetVx(); p.vy = s.GetVy(); p.vz = 0.0f;
        p.lum = s.GetLum();
        p.r = c.r; p.g = c.g; p.b = c.b;
        p.layer = (float)s.GetLayer();
    }
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, ssbo);
    glBufferSubData(GL_SHADER_STORAGE_BUFFER,
                    sizeof(GpuParticle) * (size_t)start,
                    sizeof(GpuParticle) * (size_t)count,
                    &field[start]);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, ssbo);
}

int GpuRenderer::ReserveTailRanges()
{
    // After the galaxies are added, the tail of the field holds the
    // bridge (8000 gas particles) and the background stars (2500).
    bridgeStart = fieldCount;
    bgStart = bridgeStart + BRIDGE_COUNT;
    fieldCount = bgStart + BG_COUNT;
    return bridgeStart;
}

void GpuRenderer::ReseedBridge(float core0x, float core0y,
                               float core1x, float core1y)
{
    if (!field || bridgeStart == 0) return;
    // A gentle CURVED stream, not a straight bar: a quadratic Bezier
    // from core 0 to core 1, bowed sideways by 12% of the separation
    // (the goal picture's bridge curves like a wispy stream). The
    // particles stream along the curve, brightest in the middle,
    // fading toward each core so neither core turns pink.
    float mx = (core0x + core1x) * 0.5f;
    float my = (core0y + core1y) * 0.5f;
    float dx = core1x - core0x;
    float dy = core1y - core0y;
    float sep = sqrtf(dx * dx + dy * dy);
    if (sep < 1.0f) sep = 1.0f;
    // Perpendicular unit vector (the bow direction).
    float px = -dy / sep;
    float py = dx / sep;
    float bow = sep * 0.12f;
    float cx = mx + px * bow;
    float cy = my + py * bow;
    // Pink / gold / violet gas (linear HDR, from the proof palette).
    // 0xEC4899 pink, 0xF59E0B gold, violet-rose.
    float pkR = 0.93f, pkG = 0.10f, pkB = 0.45f;   // pink (linear)
    float gdR = 0.97f, gdG = 0.55f, gdB = 0.02f;   // gold (linear)
    float viR = 0.55f, viG = 0.35f, viB = 0.75f;   // violet
    for (int i = 0; i < BRIDGE_COUNT; i++)
    {
        float t = Lcg01();
        float mt = 1.0f - t;
        // Bezier point.
        float x = mt * mt * core0x + 2.0f * mt * t * cx + t * t * core1x;
        float y = mt * mt * core0y + 2.0f * mt * t * cy + t * t * core1y;
        // Thin stream (sigma 10), a few with a wider faint halo.
        float spread = (Lcg01() < 0.85f) ? 10.0f : 26.0f;
        float nx = -py; // normal to the curve (approx. the chord normal)
        float ny = px;
        x += nx * LcgGaussian() * spread;
        y += ny * LcgGaussian() * spread;
        // Tangent of the Bezier (for the streaming velocity).
        float tx = 2.0f * mt * (cx - core0x) + 2.0f * t * (core1x - cx);
        float ty = 2.0f * mt * (cy - core0y) + 2.0f * t * (core1y - cy);
        float tl = sqrtf(tx * tx + ty * ty);
        if (tl < 1e-6f) { tx = 1.0f; ty = 0.0f; tl = 1.0f; }
        tx /= tl; ty /= tl;
        // Streaming: near core 0 the gas moves toward core 1, near
        // core 1 it moves toward core 0, still in the middle.
        float stream = 22.0f - 44.0f * t;
        float vx = tx * stream + LcgGaussian() * 3.0f;
        float vy = ty * stream + LcgGaussian() * 3.0f;
        int roll = (int)(Lcg01() * 100.0f);
        float cr, cg, cb;
        if (roll < 60) { cr = pkR; cg = pkG; cb = pkB; }
        else if (roll < 85) { cr = gdR; cg = gdG; cb = gdB; }
        else { cr = viR; cg = viG; cb = viB; }
        float size = (24.0f + Lcg01() * 34.0f) * GAS_SCALE;
        // Taper the ends so the bridge joins the cores without
        // painting them pink. Clumpy so it reads as a wispy stream.
        float taper = t / 0.15f;
        if (taper > 1.0f) taper = 1.0f;
        float taper2 = (1.0f - t) / 0.15f;
        if (taper2 > 1.0f) taper2 = 1.0f;
        if (taper2 < taper) taper = taper2;
        float clump = 0.6f + Lcg01() * 0.4f;
        GpuParticle& p = field[bridgeStart + i];
        p.px = x; p.py = y; p.pz = (Lcg01() - 0.5f) * 4.0f;
        p.psize = size;
        p.vx = vx; p.vy = vy; p.vz = 0.0f;
        p.lum = (0.16f + Lcg01() * 0.12f) * (0.35f + 0.65f * taper) * clump;
        p.r = cr; p.g = cg; p.b = cb;
        p.layer = 0.0f;
    }
    // Push just the bridge range to the GPU.
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, ssbo);
    glBufferSubData(GL_SHADER_STORAGE_BUFFER,
                    sizeof(GpuParticle) * (size_t)bridgeStart,
                    sizeof(GpuParticle) * (size_t)BRIDGE_COUNT,
                    &field[bridgeStart]);
}

bool GpuRenderer::BuildBackgroundStars()
{
    if (!field || bgStart == 0 || vpW <= 0.0f || vpH <= 0.0f) return false;
    // The goal pictures have MANY tiny sharp stars across the whole
    // frame, on a pure black sky. 2500 stars, 2-3 px, lum 1.2-2.5
    // (clearly visible at phone size), mostly white with pale blue
    // and pale gold mixed in, a few slightly brighter for depth.
    // (1-2 px at lum 0.8-1.8 was still invisible in the corners:
    // the viewport scales them down, so they need to be bigger and
    // brighter than the proof's values to read on screen.)
    // A fixed LCG seed, so the sky is the same every time.
    unsigned int saved = lcgState;
    lcgState = 777001u;
    for (int i = 0; i < BG_COUNT; i++)
    {
        float x = Lcg01() * vpW;
        float y = Lcg01() * vpH;
        float w = Lcg01();
        float cr, cg, cb;
        if (w < 0.6f) { cr = 0.9f; cg = 0.9f; cb = 0.95f; }
        else if (w < 0.85f) { cr = 0.6f; cg = 0.75f; cb = 1.0f; }
        else { cr = 1.0f; cg = 0.85f; cb = 0.6f; }
        float blum = 1.2f + Lcg01() * 1.3f;
        if (Lcg01() < 0.05f) blum = 2.0f + Lcg01() * 0.5f;
        GpuParticle& p = field[bgStart + i];
        p.px = x; p.py = y; p.pz = 0.0f;
        p.psize = 2.0f + Lcg01() * 1.0f;
        p.vx = 0.0f; p.vy = 0.0f; p.vz = 0.0f;
        p.lum = blum;
        p.r = cr; p.g = cg; p.b = cb;
        p.layer = 3.0f;
    }
    lcgState = saved;
    // Push just the background range to the GPU.
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, ssbo);
    glBufferSubData(GL_SHADER_STORAGE_BUFFER,
                    sizeof(GpuParticle) * (size_t)bgStart,
                    sizeof(GpuParticle) * (size_t)BG_COUNT,
                    &field[bgStart]);
    return true;
}

void GpuRenderer::UploadField()
{
    if (!field) return;
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, ssbo);
    glBufferData(GL_SHADER_STORAGE_BUFFER,
                 sizeof(GpuParticle) * (size_t)SSBO_TOTAL,
                 field, GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, ssbo);
    // Keep the starting copy so Reset can restore the exact field.
    memcpy(initialField, field,
           sizeof(GpuParticle) * (size_t)SSBO_TOTAL);
    SetStarPercent(starPercent);
}

void GpuRenderer::ResetField()
{
    if (!field || !initialField) return;
    memcpy(field, initialField,
           sizeof(GpuParticle) * (size_t)SSBO_TOTAL);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, ssbo);
    glBufferData(GL_SHADER_STORAGE_BUFFER,
                 sizeof(GpuParticle) * (size_t)SSBO_TOTAL,
                 field, GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, ssbo);
    // The ranges are rebuilt from scratch by the engine after a
    // reset (BuildField re-adds every galaxy), so the counters go
    // back to zero too. Without this, re-adding would append after
    // the old fieldCount and the ranges would be wrong.
    fieldCount = 0;
    rangeNum = 0;
    bridgeStart = 0;
    bgStart = 0;
}

void GpuRenderer::SetStarPercent(int percent)
{
    if (percent < 25) percent = 25;
    if (percent > 100) percent = 100;
    starPercent = percent;
    // The HUD number is the REAL simulated count: the active prefix
    // of every galaxy range, plus the bridge. (The background stars
    // are decoration, not simulated, so they are not counted. The
    // intruder's range only counts once it holds real stars.)
    int galaxyActive = 0;
    for (int i = 0; i < rangeNum; i++)
    {
        if (i == 2 && !intruderActive) continue;
        galaxyActive += rangeCount[i] * starPercent / 100;
    }
    activeParticles = galaxyActive + BRIDGE_COUNT;
}

// ---- simulation passes ----

void GpuRenderer::StepPhysics(float core0x, float core0y, float mass0,
                              float core1x, float core1y, float mass1,
                              float core2x, float core2y, float mass2,
                              float haloMass, float gravity,
                              float dissipation)
{
    glUseProgram(compProg);
    glUniform1f(glGetUniformLocation(compProg, "uG"), GRAVITY * gravity);
    glUniform1f(glGetUniformLocation(compProg, "uDissipation"), dissipation);
    glUniform1f(glGetUniformLocation(compProg, "uHaloMass"), haloMass);
    glUniform2f(glGetUniformLocation(compProg, "uCore0Pos"), core0x, core0y);
    glUniform1f(glGetUniformLocation(compProg, "uCore0Mass"), mass0);
    glUniform2f(glGetUniformLocation(compProg, "uCore1Pos"), core1x, core1y);
    glUniform1f(glGetUniformLocation(compProg, "uCore1Mass"), mass1);
    glUniform2f(glGetUniformLocation(compProg, "uCore2Pos"), core2x, core2y);
    glUniform1f(glGetUniformLocation(compProg, "uCore2Mass"), mass2);
    // One dispatch per live range (each galaxy's active prefix, plus
    // the bridge). The background stars are never updated.
    for (int i = 0; i < rangeNum; i++)
    {
        // The intruder range (index 2) is only live when its core
        // has mass (mass2 > 0).
        if (i == 2 && mass2 <= 0.0f) continue;
        int count = rangeCount[i] * starPercent / 100;
        if (count <= 0) continue;
        glUniform1ui(glGetUniformLocation(compProg, "uCount"),
                     (GLuint)count);
        glUniform1ui(glGetUniformLocation(compProg, "uOffset"),
                     (GLuint)rangeStart[i]);
        GLuint groups = (GLuint)((count + 255) / 256);
        glDispatchCompute(groups, 1, 1);
    }
    // The bridge gas flows with the gravity too (it stretches and
    // thins as the cores move; ReseedBridge replenishes it).
    glUniform1ui(glGetUniformLocation(compProg, "uCount"),
                 (GLuint)BRIDGE_COUNT);
    glUniform1ui(glGetUniformLocation(compProg, "uOffset"),
                 (GLuint)bridgeStart);
    glDispatchCompute((GLuint)((BRIDGE_COUNT + 255) / 256), 1, 1);
    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
}

void GpuRenderer::BeginScene()
{
    glBindFramebuffer(GL_FRAMEBUFFER, sceneFBO);
    glViewport(0, 0, width, height);
    glClearColor(0.0196f, 0.0275f, 0.0471f, 1.0f); // #05070C
    glClear(GL_COLOR_BUFFER_BIT);
    // Pictures and particles add their light on top of black.
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glEnable(GL_BLEND);
}

void GpuRenderer::DrawPicture(GLuint tex, float cx, float cy, float size,
                              float angleDeg, float alpha)
{
    if (tex == 0 || alpha <= 0.0f) return;
    // The class gives the centre in VIEW space (zoom + pan already
    // applied, centred on the world centre). Convert to window
    // pixels: scale to fit the viewport, centred in it.
    float sx = vpX + vpW * 0.5f + (cx - (float)WORLD_CX) * viewScale;
    float sy = vpY + vpH * 0.5f + (cy - (float)WORLD_CY) * viewScale;
    float half = size * 0.5f * viewScale;
    float rad = angleDeg * (float)M_PI / 180.0f;
    float cs = cosf(rad);
    float sn = sinf(rad);
    float corners[4][4] = {
        { -half, -half, 0.0f, 1.0f },
        {  half, -half, 1.0f, 1.0f },
        {  half,  half, 1.0f, 0.0f },
        { -half,  half, 0.0f, 0.0f }
    };
    float verts[16];
    for (int i = 0; i < 4; i++)
    {
        float lx = corners[i][0];
        float ly = corners[i][1];
        verts[i * 4 + 0] = sx + lx * cs - ly * sn;
        verts[i * 4 + 1] = sy + lx * sn + ly * cs;
        verts[i * 4 + 2] = corners[i][2];
        verts[i * 4 + 3] = corners[i][3];
    }
    glUseProgram(picProg);
    glUniform2f(glGetUniformLocation(picProg, "uRes"),
                (float)width, (float)height);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex);
    glUniform1i(glGetUniformLocation(picProg, "uTex"), 0);
    glUniform1f(glGetUniformLocation(picProg, "uAlpha"), alpha);
    glBindVertexArray(picVAO);
    glBindBuffer(GL_ARRAY_BUFFER, picVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_DYNAMIC_DRAW);
    glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
}

void GpuRenderer::DrawImage(GLuint tex, float x, float y, float w, float h,
                            float alpha)
{
    if (tex == 0 || alpha <= 0.0f) return;
    // Top edge of the picture is v = 1 (same convention as
    // DrawPicture: stbi loads top row first).
    float verts[16] = {
        x, y, 0.0f, 1.0f,
        x + w, y, 1.0f, 1.0f,
        x + w, y + h, 1.0f, 0.0f,
        x, y + h, 0.0f, 0.0f
    };
    glUseProgram(picProg);
    glUniform2f(glGetUniformLocation(picProg, "uRes"),
                (float)width, (float)height);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex);
    glUniform1i(glGetUniformLocation(picProg, "uTex"), 0);
    glUniform1f(glGetUniformLocation(picProg, "uAlpha"), alpha);
    glBindVertexArray(picVAO);
    glBindBuffer(GL_ARRAY_BUFFER, picVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_DYNAMIC_DRAW);
    // Additive: the picture's black background adds nothing, the
    // galaxy adds its light. (The UI's normal blending would paint
    // the black background opaque, a black square on the card.)
    // Drawn twice: at 56 px the picture shader's 0.55 dim makes the
    // blue thumbnail too faint to read; a second additive pass
    // doubles the light so both thumbnails read clearly.
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
    glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

void GpuRenderer::BeginParticlePass()
{
    glUseProgram(galaxyProg);
    glUniform2f(glGetUniformLocation(galaxyProg, "uRes"),
                (float)width, (float)height);
    glUniform2f(glGetUniformLocation(galaxyProg, "uCenter"),
                (float)WORLD_CX, (float)WORLD_CY);
    glUniform1f(glGetUniformLocation(galaxyProg, "uZoom"), camZoom);
    glUniform2f(glGetUniformLocation(galaxyProg, "uPan"),
                camPan.x * viewScale, camPan.y * viewScale);
    glUniform2f(glGetUniformLocation(galaxyProg, "uViewOrigin"), vpX, vpY);
    glUniform2f(glGetUniformLocation(galaxyProg, "uViewCenter"),
                vpW * 0.5f, vpH * 0.5f);
    glUniform1f(glGetUniformLocation(galaxyProg, "uViewScale"), viewScale);
    glUniform1f(glGetUniformLocation(galaxyProg, "uExposure"), 0.20f);
    glBindVertexArray(vao);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glEnable(GL_BLEND);
}

void GpuRenderer::DrawParticleRange(int start, int count)
{
    if (count <= 0) return;
    glDrawArrays(GL_POINTS, start, count);
}

void GpuRenderer::DrawGalaxyRange(int start, int count)
{
    // Only the active prefix (the Star Count slider) is drawn.
    int active = count * starPercent / 100;
    if (active <= 0) return;
    glDrawArrays(GL_POINTS, start, active);
}

void GpuRenderer::Composite(bool bloomOn)
{
    // The fullscreen quads REPLACE their target: blending must be
    // OFF here. With the additive blending left over from the
    // scene pass (GL_SRC_ALPHA, GL_ONE), each quad ADDS its output
    // onto whatever was already in the framebuffer, and the
    // back buffer starts as uninitialised white memory under
    // Xvfb/llvmpipe, so the whole viewport came out white. The
    // Phase 1 proof disables blending here; the app forgot to.
    glDisable(GL_BLEND);
    // Bright pass: keep only the bright parts (core + bright arms).
    glBindFramebuffer(GL_FRAMEBUFFER, brightFBO);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glUseProgram(brightProg);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, sceneTex);
    glUniform1i(glGetUniformLocation(brightProg, "uTex"), 0);
    glBindVertexArray(quadVAO);
    glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
    // Blur pass 1 (horizontal) into ping, pass 2 (vertical) into pong.
    glUseProgram(blurProg);
    glUniform1i(glGetUniformLocation(blurProg, "uTex"), 0);
    glBindFramebuffer(GL_FRAMEBUFFER, pingFBO);
    glBindTexture(GL_TEXTURE_2D, brightTex);
    glUniform2f(glGetUniformLocation(blurProg, "uDir"), 1.0f, 0.0f);
    glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
    glBindFramebuffer(GL_FRAMEBUFFER, pongFBO);
    glBindTexture(GL_TEXTURE_2D, pingTex);
    glUniform2f(glGetUniformLocation(blurProg, "uDir"), 0.0f, 1.0f);
    glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
    // Composite to the screen: scene + bloom, exponential filmic
    // tone mapping (the proof's values: bloom 0.6, never 1.0).
    // The default framebuffer is cleared first (the proof does
    // this too): with blending off the quad replaces every pixel
    // anyway, but a clear keeps the first frame honest.
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, width, height);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glUseProgram(compositeProg);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, sceneTex);
    glUniform1i(glGetUniformLocation(compositeProg, "uScene"), 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, pongTex);
    glUniform1i(glGetUniformLocation(compositeProg, "uBloom"), 1);
    glUniform1f(glGetUniformLocation(compositeProg, "uBloomStrength"),
                bloomOn ? 0.6f : 0.0f);
    glBindVertexArray(quadVAO);
    glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
    glActiveTexture(GL_TEXTURE0);
    // Back to normal blending for the UI.
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

// ---- UI ----

void GpuRenderer::DrawRect(float x, float y, float w, float h, ColorF color)
{
    float verts[16] = {
        x, y, 0.0f, 0.0f,
        x + w, y, 0.0f, 0.0f,
        x + w, y + h, 0.0f, 0.0f,
        x, y + h, 0.0f, 0.0f
    };
    glUseProgram(solidProg);
    glUniform2f(glGetUniformLocation(solidProg, "uRes"),
                (float)width, (float)height);
    glUniform4f(glGetUniformLocation(solidProg, "uColor"),
                color.r, color.g, color.b, color.a);
    glBindVertexArray(uiVAO);
    glBindBuffer(GL_ARRAY_BUFFER, uiVBO);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(verts), verts);
    glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
}

void GpuRenderer::DrawRectOutline(float x, float y, float w, float h,
                                  ColorF color, float thickness)
{
    DrawRect(x, y, w, thickness, color);
    DrawRect(x, y + h - thickness, w, thickness, color);
    DrawRect(x, y, thickness, h, color);
    DrawRect(x + w - thickness, y, thickness, h, color);
}

void GpuRenderer::DrawGradientRect(float x, float y, float w, float h,
                                   ColorF left, ColorF right)
{
    // A horizontal two-stop gradient, drawn as 16 vertical strips
    // lerped from left to right. Reads as a smooth gradient button.
    const int strips = 16;
    float stripW = w / (float)strips;
    for (int i = 0; i < strips; i++)
    {
        float t = (float)i / (float)(strips - 1);
        ColorF c;
        c.r = left.r + (right.r - left.r) * t;
        c.g = left.g + (right.g - left.g) * t;
        c.b = left.b + (right.b - left.b) * t;
        c.a = left.a + (right.a - left.a) * t;
        DrawRect(x + i * stripW, y, stripW + 1.0f, h, c);
    }
}

void GpuRenderer::DrawCircleOutline(float cx, float cy, float radius,
                                    ColorF color)
{
    // The centre and radius come in WORLD units (the halo rings).
    // The renderer applies the camera (zoom/pan) and the viewport
    // fit, so the ring sits on its galaxy at any zoom.
    Vec2 s = WorldToScreen(cx, cy);
    float sr = radius * viewScale;
    const int points = 64;
    float verts[points * 4];
    for (int i = 0; i < points; i++)
    {
        float a = (float)i / (float)points * 2.0f * 3.14159265f;
        verts[i * 4 + 0] = s.x + cosf(a) * sr;
        verts[i * 4 + 1] = s.y + sinf(a) * sr;
        verts[i * 4 + 2] = 0.0f;
        verts[i * 4 + 3] = 0.0f;
    }
    glUseProgram(solidProg);
    glUniform2f(glGetUniformLocation(solidProg, "uRes"),
                (float)width, (float)height);
    glUniform4f(glGetUniformLocation(solidProg, "uColor"),
                color.r, color.g, color.b, color.a);
    glBindVertexArray(uiVAO);
    glBindBuffer(GL_ARRAY_BUFFER, uiVBO);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(verts), verts);
    glDrawArrays(GL_LINE_LOOP, 0, points);
}

void GpuRenderer::DrawCircleOutlineUI(float cx, float cy, float radius,
                                      ColorF color)
{
    // Window pixels, no camera: a UI ring (the header spiral icon).
    const int points = 64;
    float verts[points * 4];
    for (int i = 0; i < points; i++)
    {
        float a = (float)i / (float)points * 2.0f * 3.14159265f;
        verts[i * 4 + 0] = cx + cosf(a) * radius;
        verts[i * 4 + 1] = cy + sinf(a) * radius;
        verts[i * 4 + 2] = 0.0f;
        verts[i * 4 + 3] = 0.0f;
    }
    glUseProgram(solidProg);
    glUniform2f(glGetUniformLocation(solidProg, "uRes"),
                (float)width, (float)height);
    glUniform4f(glGetUniformLocation(solidProg, "uColor"),
                color.r, color.g, color.b, color.a);
    glBindVertexArray(uiVAO);
    glBindBuffer(GL_ARRAY_BUFFER, uiVBO);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(verts), verts);
    glDrawArrays(GL_LINE_LOOP, 0, points);
}

float GpuRenderer::TextWidth(const char* text, float size, bool bold)
{
    float scale = size / FONT_BAKE_SIZE;
    float w = 0.0f;
    const char* p = text;
    while (*p)
    {
        int cp = DecodeUTF8(p);
        if (cp == 0) break;
        const stbtt_packedchar* g =
            (const stbtt_packedchar*)FindGlyph(cp, bold);
        if (!g) { w += 8.0f * scale; continue; }
        w += (float)g->xadvance * scale;
    }
    return w;
}

float GpuRenderer::TextHeight(float size)
{
    // DejaVu's ascent+descent is about 1.2x the font size.
    return size * 1.2f;
}

void GpuRenderer::DrawText(const char* text, float x, float y, float size,
                           ColorF color, bool bold)
{
    if (!text || !*text) return;
    float scale = size / FONT_BAKE_SIZE;
    // Build the glyph quads for the whole string (up to 1024 glyphs).
    // Each glyph is 2 triangles = 6 vertices, each vertex (x, y, u, v).
    const int maxGlyphs = 1024;
    float verts[maxGlyphs * 24];
    int glyphCount = 0;
    float penX = x;
    float penY = y;
    const char* p = text;
    while (*p && glyphCount < maxGlyphs)
    {
        int cp = DecodeUTF8(p);
        if (cp == 0) break;
        const stbtt_packedchar* g =
            (const stbtt_packedchar*)FindGlyph(cp, bold);
        if (!g)
        {
            penX += 8.0f * scale;
            continue;
        }
        stbtt_aligned_quad q;
        float qx = penX;
        float qy = penY;
        stbtt_GetPackedQuad((stbtt_packedchar*)g, FONT_ATLAS_SIZE,
                            FONT_ATLAS_SIZE, 0, &qx, &qy, &q, 0);
        // Scale the quad from the baked 40 px size to the asked size.
        // The quad's x/y are in pixels relative to the pen; scale them.
        float x0 = penX + (q.x0 - penX) * scale;
        float y0 = penY + (q.y0 - penY) * scale;
        float x1 = penX + (q.x1 - penX) * scale;
        float y1 = penY + (q.y1 - penY) * scale;
        // Two triangles: (x0,y0)(x1,y0)(x1,y1) and (x0,y0)(x1,y1)(x0,y1).
        float* v = &verts[glyphCount * 24];
        v[0] = x0; v[1] = y0; v[2] = q.s0; v[3] = q.t0;
        v[4] = x1; v[5] = y0; v[6] = q.s1; v[7] = q.t0;
        v[8] = x1; v[9] = y1; v[10] = q.s1; v[11] = q.t1;
        v[12] = x0; v[13] = y0; v[14] = q.s0; v[15] = q.t0;
        v[16] = x1; v[17] = y1; v[18] = q.s1; v[19] = q.t1;
        v[20] = x0; v[21] = y1; v[22] = q.s0; v[23] = q.t1;
        glyphCount++;
        penX += (float)g->xadvance * scale;
    }
    if (glyphCount == 0) return;
    glUseProgram(textProg);
    glUniform2f(glGetUniformLocation(textProg, "uRes"),
                (float)width, (float)height);
    glUniform4f(glGetUniformLocation(textProg, "uColor"),
                color.r, color.g, color.b, color.a);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, bold ? fontTexBold : fontTexReg);
    glUniform1i(glGetUniformLocation(textProg, "uTex"), 0);
    glBindVertexArray(uiVAO);
    glBindBuffer(GL_ARRAY_BUFFER, uiVBO);
    glBufferSubData(GL_ARRAY_BUFFER, 0,
                    sizeof(float) * 24 * (size_t)glyphCount, verts);
    glDrawArrays(GL_TRIANGLES, 0, glyphCount * 6);
}

bool GpuRenderer::SaveScreenshot(const char* path)
{
    unsigned char* px = (unsigned char*)malloc((size_t)width * height * 3);
    if (!px) return false;
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, px);
    unsigned char* flipped =
        (unsigned char*)malloc((size_t)width * height * 3);
    if (!flipped) { free(px); return false; }
    for (int y = 0; y < height; y++)
    {
        memcpy(flipped + (size_t)y * width * 3,
               px + (size_t)(height - 1 - y) * width * 3,
               (size_t)width * 3);
    }
    int ok = stbi_write_png(path, width, height, 3, flipped, width * 3);
    free(px);
    free(flipped);
    if (ok) printf("GpuRenderer: saved screenshot %s\n", path);
    return ok != 0;
}
