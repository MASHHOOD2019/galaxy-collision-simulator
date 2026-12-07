// GpuRenderer.h
// The single shared OpenGL renderer for the Galaxy Collision Simulator.
// It owns every OpenGL object (shader programs, framebuffers, textures,
// the SSBO particle field, the font atlas) and provides the small
// drawing methods the classes and the engine use. There is exactly one
// renderer, a global object called g_renderer, created by the engine
// in main. The galaxy classes call it from their render() and
// renderSprite() methods, so a galaxy never touches a shader or a
// framebuffer directly: it asks the renderer to draw its picture and
// its particles.
//
// The render pipeline (verified in Phase 1, proof_compute2.cpp) is
// TWO layers, both drawn into an HDR scene framebuffer:
//   Layer 1 (base, detail): the photographic galaxy pictures
//   (galaxy_blue.png / galaxy_gold.png), dimmed to 0.55, centred on
//   their cores, turning slowly. They give the photographic detail.
//   Layer 2 (top, motion): the GPU particle field. Every star lives
//   in an SSBO; a GLSL 4.30 compute shader pulls every star toward
//   the galaxy cores (restricted N-body, Toomre & Toomre 1972) and a
//   point-sprite shader draws them. The particles give the motion,
//   the spiral arm streaming, the pink tidal bridge and the tails.
// Then: bright pass, two blur passes, composite with exponential
// filmic tone mapping (the bloom). The UI is drawn after that, on
// the screen, never tone-mapped.
//
// The simulation lives in a fixed 1920x1080 WORLD (see Physics.h).
// The centre viewport shows that world scaled to fit. The classes
// work in world units (their ApplyCamera zooms about the world
// centre); this renderer converts world units to window pixels for
// every simulation draw. UI drawing is in window pixels directly.
// Author: Mashhood Ali
#ifndef GPU_RENDERER_H
#define GPU_RENDERER_H

#include <glad/glad.h>
#include "Types.h"

// How big the font atlas bitmaps are (pixels). The font is baked at
// 40 px into a 1024x1024 bitmap, which fits the printable ASCII set
// plus the five UI symbols with room to spare.
const int FONT_ATLAS_SIZE = 1024;
const float FONT_BAKE_SIZE = 40.0f;

// The five UI symbols the interface uses (as Unicode codepoints).
// They are baked into the font atlas alongside ASCII, so the buttons
// can show the real glyphs: bullet, play triangle, reset arrow,
// checkmark, and the pause bars.
const int SYM_BULLET = 0x2022;  // bullet
const int SYM_PLAY = 0x25B6;    // play triangle
const int SYM_RESET = 0x21BB;   // reset arrow
const int SYM_CHECK = 0x2713;   // checkmark
const int SYM_PAUSE = 0x275A;   // pause bars

// One particle in the SSBO. Must match the struct in galaxy_sim.comp
// and galaxy.vert exactly (12 floats = 48 bytes).
//   posAndSize:  xyz world position, w base point size (px)
//   velAndMass:  xyz velocity, w luminance weight
//   colorAndLayer: rgb linear HDR color, w layer
//     0.0 = ionized nebula gas, 1.0 = spiral-arm star,
//     2.0 = galactic core bulge, 3.0 = background star.
struct GpuParticle
{
    float px, py, pz, psize;
    float vx, vy, vz, lum;
    float r, g, b, layer;
};

class StarParticle; // forward declaration (see StarParticle.h)

class GpuRenderer
{
public:
    GpuRenderer();

    // Create all OpenGL objects for a window of this size. Loads the
    // shaders, builds the framebuffers, loads the two galaxy pictures
    // and bakes the font. Returns false if anything fails.
    bool Init(int width, int height);

    // Rebuild the framebuffers when the window is resized.
    void Resize(int width, int height);

    // Free every OpenGL object and the CPU field copy.
    void Shutdown();

    // ---- view transform (world 1920x1080 -> window pixels) ----
    // Tell the renderer where the centre viewport is (top-left x, y
    // and size in window pixels). The world is scaled to fit inside
    // it, centred. Call again on resize or when switching screens.
    void SetViewport(float x, float y, float w, float h);
    // Camera zoom (1.0 = normal) and pan in WORLD units (mouse drag).
    void SetCamera(float zoom, Vec2 panWorld);
    // Convert a world point to window pixels (for UI hit-testing
    // against the simulation, e.g. clicking a galaxy core).
    Vec2 WorldToScreen(float wx, float wy) const;
    float GetViewScale() const { return viewScale; }

    // ---- the GPU particle field ----
    // Convert one galaxy's StarParticles into SSBO particles and
    // append them to the CPU field copy. Returns the SSBO start
    // index of this galaxy's range (the engine stores it on the
    // galaxy so render() can draw its own range).
    int AddGalaxyField(const StarParticle* stars, int count);
    // Overwrite one range of the field in place (used when the
    // intruder is added later: its range was reserved up front with
    // invisible dummy stars, and the real stars replace them).
    void UploadRange(int start, const StarParticle* stars, int count);
    // Whether the intruder's range holds real stars yet (false until
    // the user adds the third galaxy). The HUD count only includes
    // the intruder's stars when this is true.
    void SetIntruderActive(bool active) { intruderActive = active; }
    // Reserve the tail of the field for the bridge and the
    // background stars (after all galaxies are added). Returns the
    // bridge start index.
    int ReserveTailRanges();
    // Seed the pink tidal bridge: gas particles along a curved
    // stream between the two cores (a gentle arc, not a straight
    // bar). Called by the engine every few sim-seconds so the
    // bridge follows the cores as they move.
    void ReseedBridge(float core0x, float core0y,
                      float core1x, float core1y);
    // (Re)build the faint static background stars for the current
    // viewport size. Called on resize and at startup. Returns false
    // when there is nothing to build yet (no field, or the viewport
    // is still 0x0 because SetViewport has not run): the caller
    // retries later instead of remembering a size that was never
    // actually built.
    bool BuildBackgroundStars();
    // Upload the whole CPU field copy to the SSBO (after generation
    // or after a reset). The CPU copy is kept so Reset can restore
    // the exact starting field without regenerating it.
    void UploadField();
    // Restore the starting field (Reset button / R key).
    void ResetField();
    // How many particles the SSBO holds in total.
    int GetTotalParticles() const { return fieldCount; }
    // How many particles are live right now (the real number the
    // HUD shows: active galaxy particles + bridge + background).
    int GetActiveParticles() const { return activeParticles; }
    int GetBridgeStart() const { return bridgeStart; }
    int GetBackgroundStart() const { return bgStart; }
    // The star-count slider (25-100%): how much of each galaxy's
    // range is simulated and drawn. The rest stays frozen.
    void SetStarPercent(int percent);

    // ---- simulation passes (the 4-step pipeline) ----
    // Step the GPU physics: dispatch the compute shader for each
    // live range (both galaxies, the intruder if any, the bridge).
    // core0/1/2 are the core positions in world units, mass0/1/2
    // their masses (0 = disabled), haloMass the extra dark matter
    // mass per core (0 = halo off), gravity the gravity slider in G,
    // dissipation the orbital energy loss per step (0 = none, small
    // >0 while the cores are close so they spiral in and merge).
    void StepPhysics(float core0x, float core0y, float mass0,
                     float core1x, float core1y, float mass1,
                     float core2x, float core2y, float mass2,
                     float haloMass, float gravity, float dissipation);
    // Scene pass: bind the scene framebuffer and clear it to
    // #05070C. After this, each body calls renderSprite for its
    // picture, then BeginParticlePass + render for its particles.
    void BeginScene();
    // Draw one galaxy picture (a textured quad) centred at (cx, cy)
    // in WORLD units, rotated by angleDeg, with this size in world
    // units and this alpha. Converted to window pixels here.
    void DrawPicture(GLuint tex, float cx, float cy, float size,
                     float angleDeg, float alpha);
    // Draw a picture as a UI thumbnail: a plain textured rectangle
    // in WINDOW pixels (x, y top-left), no camera, no rotation.
    // Used for the galaxy cards in the left sidebar. Additive, so
    // the picture's black background adds nothing and the galaxy
    // adds its light (the same as in the scene pass).
    void DrawImage(GLuint tex, float x, float y, float w, float h,
                   float alpha);
    // Draw the accumulated star-trail texture on top of the pictures
    // (not used by the GPU pipeline; kept for compatibility).
    void DrawTrailCopy() { }
    // Particle pass: bind the galaxy point-sprite program and set
    // its uniforms. After this, each body calls DrawParticleRange
    // for its own SSBO range.
    void BeginParticlePass();
    // Draw one SSBO range as GL_POINTS (start = first particle,
    // count = how many). The vertex shader reads the SSBO by
    // gl_VertexID, so no VBO is needed.
    void DrawParticleRange(int start, int count);
    // Draw one galaxy's SSBO range, but only its active prefix
    // (the Star Count slider). The bridge and background stars use
    // DrawParticleRange instead (they are never scaled down).
    void DrawGalaxyRange(int start, int count);
    // Bloom + tone map: bright pass, two blur passes, composite with
    // exponential filmic tone mapping, drawn to the screen.
    // bloomOn false = no bloom. bloomStrength 0.6 = the verified
    // gentle glow (the proof's value).
    void Composite(bool bloomOn);

    // ---- UI (drawn to the screen, after the composite) ----
    // A filled rectangle in window pixels.
    void DrawRect(float x, float y, float w, float h, ColorF color);
    // A rectangle outline (four thin filled rectangles).
    void DrawRectOutline(float x, float y, float w, float h,
                         ColorF color, float thickness);
    // A horizontal two-stop gradient rectangle (for the wide
    // buttons). Drawn as 16 vertical strips, lerped left to right.
    void DrawGradientRect(float x, float y, float w, float h,
                          ColorF left, ColorF right);
    // A thin circle outline in WORLD units (converted to window
    // pixels here). Used for the dark matter halo rings.
    void DrawCircleOutline(float cx, float cy, float radius, ColorF color);
    // The same ring, but in WINDOW pixels (for UI icons such as the
    // header spiral). No camera is applied.
    void DrawCircleOutlineUI(float cx, float cy, float radius, ColorF color);
    // Text in window pixels. (x, y) is the TOP-LEFT of the text.
    // size is the pixel height. bold picks the bold font.
    void DrawText(const char* text, float x, float y, float size,
                  ColorF color, bool bold);
    // How wide a string will be, in pixels (for centring text).
    float TextWidth(const char* text, float size, bool bold);
    // The pixel height of one line of text at this size (ascent+descent).
    float TextHeight(float size);

    // Save the current screen (the default framebuffer) as a PNG.
    bool SaveScreenshot(const char* path);

    // The two galaxy picture textures (for the classes to draw).
    GLuint GetBlueTexture() const { return blueTex; }
    GLuint GetGoldTexture() const { return goldTex; }

    int GetWidth() const { return width; }
    int GetHeight() const { return height; }

private:
    // Compile one compute shader file and link a program. Returns 0
    // on failure (and prints the log).
    GLuint LoadCompute(const char* path);
    // Compile one shader file and link a program from a vertex and a
    // fragment file. Returns 0 on failure (and prints the log).
    GLuint LoadProgram(const char* vsPath, const char* fsPath);
    // Make one RGBA16F framebuffer and its texture. Returns the FBO.
    GLuint MakeFBO(GLuint& texOut);
    // Load one picture file into an sRGB texture (so the picture's
    // contrast survives the HDR pipeline). Returns 0 on failure.
    GLuint LoadTexture(const char* path);
    // Bake one font file into a 1024x1024 atlas texture and keep the
    // glyph data. bold picks the bold font file.
    bool BakeFont(bool bold);
    // Find the glyph data for one Unicode codepoint (ASCII or one of
    // the five symbols). Returns NULL for an unknown codepoint.
    const void* FindGlyph(int codepoint, bool bold) const;
    // Decode one UTF-8 codepoint from a string. Advances the pointer.
    static int DecodeUTF8(const char*& p);
    // Find a file in "shaders/..." or "../shaders/..." (the exe may
    // run from the project root or from x64/Release). Returns the
    // first path that exists, or the first path if neither does.
    static void ResolvePath(const char* sub, char* out, int outSize);

    int width;
    int height;

    // View transform (world 1920x1080 -> window pixels).
    float vpX, vpY, vpW, vpH;   // centre viewport rect, window px
    // The viewport size the background stars were last built for
    // (-1 = never). SetViewport rebuilds them when the size
    // changes, so the stars always cover the current viewport.
    float bgBuiltW;
    float bgBuiltH;
    float viewScale;            // world -> screen scale (fit)
    float camZoom;              // camera zoom
    Vec2 camPan;                // camera pan, world units

    // Shader programs.
    GLuint compProg;       // compute: GPU gravity
    GLuint galaxyProg;     // GL_POINTS particles (SSBO)
    GLuint picProg;        // galaxy picture quads
    GLuint brightProg;     // bright pass
    GLuint blurProg;       // Gaussian blur
    GLuint compositeProg;  // bloom + filmic tone mapping
    GLuint solidProg;      // solid colour (UI rects, halo rings)
    GLuint textProg;       // font atlas text

    // Vertex arrays and buffers.
    GLuint vao;            // empty VAO (vertex shader reads the SSBO)
    GLuint quadVAO, quadVBO;   // static fullscreen quad
    GLuint picVAO, picVBO;     // dynamic picture quad
    GLuint uiVAO, uiVBO;       // dynamic UI rect / text quads

    // Framebuffers and their textures (all RGBA16F, HDR).
    GLuint sceneFBO, sceneTex;
    GLuint brightFBO, brightTex;
    GLuint pingFBO, pingTex;
    GLuint pongFBO, pongTex;

    // The GPU particle field (SSBO) and its CPU copy.
    GLuint ssbo;
    GpuParticle* field;        // CPU copy, SSBO_TOTAL entries
    GpuParticle* initialField; // starting copy, for Reset
    int fieldCount;            // how many entries are filled
    int starPercent;           // 25-100, from the Star Count slider
    int activeParticles;       // live simulated count (HUD number)
    int bridgeStart;           // SSBO index of the bridge range
    int bgStart;               // SSBO index of the background stars
    // The galaxy ranges, in the order they were added
    // (0 = Milky Way, 1 = Andromeda, 2 = intruder).
    int rangeStart[3];
    int rangeCount[3];
    int rangeNum;
    bool intruderActive;       // the intruder's range holds real stars

    // Galaxy picture textures (sRGB).
    GLuint blueTex;
    GLuint goldTex;

    // Font atlases and glyph data. Two weights, each with the ASCII
    // set and the five symbols. The glyph arrays are stbtt_packedchar
    // (kept as void* here so this header does not need stb_truetype).
    GLuint fontTexReg;
    GLuint fontTexBold;
    void* glyphRegAscii;   // stbtt_packedchar[95]
    void* glyphBoldAscii;  // stbtt_packedchar[95]
    void* glyphRegSym;     // stbtt_packedchar[5]
    void* glyphBoldSym;    // stbtt_packedchar[5]
    // Baked atlas bitmaps (kept alive while the texture exists).
    unsigned char* atlasReg;
    unsigned char* atlasBold;

    bool ready;
};

// The single shared renderer. The engine creates it; the galaxy
// classes call it from render() and renderSprite().
extern GpuRenderer g_renderer;

#endif
