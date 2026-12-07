// UserInterface.cpp
// Author: Mashhood Ali
// See UserInterface.h for the design. All coordinates are top-down
// window pixels (y = 0 at the top), matching the renderer's UI
// calls. Text is drawn by its BASELINE: to put a line's visual top
// at T, the baseline is about T + size * 0.78.
#include "UserInterface.h"
#include "GpuRenderer.h"
#include "SimulationException.h"
#include <GLFW/glfw3.h>
#include <cstdio>
#include <cstring>
#include <cmath>

static ColorF C(int r, int g, int b, int a)
{
    return ColorRGB(r, g, b, a);
}

static const ColorF PANEL = { 20.0f / 255.0f, 24.0f / 255.0f, 32.0f / 255.0f, 1.0f };
static const ColorF PANEL2 = { 30.0f / 255.0f, 36.0f / 255.0f, 48.0f / 255.0f, 1.0f };
static const ColorF BORDERC = { 42.0f / 255.0f, 49.0f / 255.0f, 64.0f / 255.0f, 1.0f };
static const ColorF TEXT = { 229.0f / 255.0f, 231.0f / 255.0f, 235.0f / 255.0f, 1.0f };
static const ColorF MUTED = { 156.0f / 255.0f, 163.0f / 255.0f, 175.0f / 255.0f, 1.0f };
static const ColorF COL_CYAN = { 56.0f / 255.0f, 189.0f / 255.0f, 248.0f / 255.0f, 1.0f };
static const ColorF COL_BLUE = { 29.0f / 255.0f, 78.0f / 255.0f, 216.0f / 255.0f, 1.0f };
static const ColorF COL_GOLD = { 245.0f / 255.0f, 158.0f / 255.0f, 11.0f / 255.0f, 1.0f };
static const ColorF COL_PINK = { 236.0f / 255.0f, 72.0f / 255.0f, 153.0f / 255.0f, 1.0f };

static const char* PRESET_NAMES[4] =
{
    "Head-on Collision",
    "Slow Merge",
    "Flyby",
    "Custom Run"
};

static const char* PRESET_DESCS[4] =
{
    "A direct crash, cores first",
    "A gentle spiral-in over billions of years",
    "A close pass with long tidal tails",
    "Your sliders, your collision"
};

UserInterface::UserInterface()
    : engine(NULL), winW(1920), winH(1080),
      mouseX(0.0f), mouseY(0.0f), mouseDown(false),
      menuMode(true), panelsHidden(false), showSettings(false),
      activeSlider(0), panning(false),
      lastMouseX(0.0f), lastMouseY(0.0f), bannerSlide(0.0f),
      zoneCount(0), sliderCount(0),
      pillX(0.0f), pillY(0.0f), pillW(0.0f), pillH(0.0f),
      bannerX(0.0f), bannerY(0.0f), bannerW(0.0f), bannerH(0.0f)
{
}

void UserInterface::AddZone(float x, float y, float w, float h, int action)
{
    if (zoneCount >= 64) return;
    zones[zoneCount].x = x;
    zones[zoneCount].y = y;
    zones[zoneCount].w = w;
    zones[zoneCount].h = h;
    zones[zoneCount].action = action;
    zoneCount++;
}

void UserInterface::AddSlider(float x, float y, float w, float h, int id)
{
    if (sliderCount >= 4) return;
    sliders[sliderCount].x = x;
    sliders[sliderCount].y = y;
    sliders[sliderCount].w = w;
    sliders[sliderCount].h = h;
    sliders[sliderCount].id = id;
    sliderCount++;
}

bool UserInterface::InRect(float x, float y, float rx, float ry,
                           float rw, float rh) const
{
    return x >= rx && x <= rx + rw && y >= ry && y <= ry + rh;
}

void UserInterface::ComputeViewport(float& x, float& y, float& w, float& h) const
{
    if (menuMode || panelsHidden)
    {
        // Menu: the sim fills the whole window behind the title.
        // Panels hidden: the sim fills everything below the header.
        x = 0.0f;
        y = menuMode ? 0.0f : 64.0f;
        w = (float)winW;
        h = (float)winH - y;
    }
    else
    {
        x = 260.0f;
        y = 64.0f;
        w = (float)winW - 530.0f;
        h = (float)winH - 64.0f;
    }
}

// ---- input ----

void UserInterface::SetMouse(float x, float y, bool down)
{
    float dx = x - lastMouseX;
    float dy = y - lastMouseY;
    mouseX = x;
    mouseY = y;
    if (down && activeSlider != 0)
    {
        UpdateSliderFromMouse(activeSlider, x);
    }
    if (down && panning)
    {
        // Drag the view: the world moves with the mouse. The
        // pan is in world pixels, so the mouse delta is divided
        // by the view scale (window pixels per world pixel).
        float scale = g_renderer.GetViewScale();
        if (scale > 0.001f && engine != NULL)
        {
            engine->PanBy(dx / scale, dy / scale);
        }
    }
    if (!down)
    {
        activeSlider = 0;
        panning = false;
    }
    mouseDown = down;
    lastMouseX = x;
    lastMouseY = y;
}

void UserInterface::Click(float x, float y)
{
    mouseX = x;
    mouseY = y;
    lastMouseX = x;
    lastMouseY = y;
    if (engine == NULL) return;

    // With the settings popup open, only the popup answers clicks.
    if (showSettings)
    {
        for (int i = zoneCount - 1; i >= 0; i--)
        {
            if (InRect(x, y, zones[i].x, zones[i].y, zones[i].w, zones[i].h))
            {
                DoAction(zones[i].action);
                return;
            }
        }
        return;
    }

    // A slider first: dragging starts here.
    for (int i = 0; i < sliderCount; i++)
    {
        if (InRect(x, y, sliders[i].x, sliders[i].y,
                   sliders[i].w, sliders[i].h))
        {
            activeSlider = sliders[i].id;
            UpdateSliderFromMouse(activeSlider, x);
            return;
        }
    }
    // Then the hot zones, topmost first (last drawn wins).
    for (int i = zoneCount - 1; i >= 0; i--)
    {
        if (InRect(x, y, zones[i].x, zones[i].y, zones[i].w, zones[i].h))
        {
            DoAction(zones[i].action);
            return;
        }
    }
    // Otherwise, a press inside the viewport starts a pan drag
    // (but not on the HUD pill or the banner).
    float vx, vy, vw, vh;
    ComputeViewport(vx, vy, vw, vh);
    if (InRect(x, y, vx, vy, vw, vh) &&
        !InRect(x, y, pillX, pillY, pillW, pillH) &&
        !InRect(x, y, bannerX, bannerY, bannerW, bannerH))
    {
        panning = true;
    }
}

void UserInterface::Wheel(float dy)
{
    if (engine == NULL) return;
    float vx, vy, vw, vh;
    ComputeViewport(vx, vy, vw, vh);
    // Wheel zoom only inside the viewport: scrolling over a panel
    // must not zoom the sim behind it.
    if (InRect(mouseX, mouseY, vx, vy, vw, vh))
    {
        engine->ZoomBy(dy > 0.0f ? 1.1f : 1.0f / 1.1f);
    }
}

void UserInterface::Key(int key)
{
    if (engine == NULL) return;
    if (key == GLFW_KEY_ESCAPE)
    {
        if (showSettings)
        {
            showSettings = false;
        }
        else if (!menuMode)
        {
            menuMode = true;
        }
        return;
    }
    if (menuMode)
    {
        if (key == GLFW_KEY_ENTER || key == GLFW_KEY_SPACE)
        {
            menuMode = false;
        }
        return;
    }
    switch (key)
    {
    case GLFW_KEY_SPACE:
        engine->ToggleRunning();
        break;
    case GLFW_KEY_R:
        engine->Reset();
        break;
    case GLFW_KEY_S:
        DoSave();
        break;
    case GLFW_KEY_H:
        panelsHidden = !panelsHidden;
        break;
    case GLFW_KEY_B:
        engine->ToggleBloom();
        break;
    default:
        break;
    }
}

void UserInterface::UpdateSliderFromMouse(int id, float mx)
{
    if (engine == NULL) return;
    for (int i = 0; i < sliderCount; i++)
    {
        if (sliders[i].id != id) continue;
        float t = (mx - sliders[i].x) / sliders[i].w;
        if (t < 0.0f) t = 0.0f;
        if (t > 1.0f) t = 1.0f;
        if (id == 1)
        {
            engine->SetSpeed(0.1f + t * 2.9f);
        }
        else if (id == 2)
        {
            engine->SetStarPercent(25 + (int)(t * 75.0f + 0.5f));
        }
        else if (id == 3)
        {
            engine->SetGravity(0.10f + t * 1.90f);
        }
        return;
    }
}

// ---- menu ----

void UserInterface::DrawMenu()
{
    float W = (float)winW;
    // A dim veil over the sim so the white title reads.
    g_renderer.DrawRect(0.0f, 0.0f, W, (float)winH, C(0, 0, 0, 115));

    // Stacked title, centred. Both lines near-white, like the goal
    // menu picture (the second line was bright cyan; the picture
    // has it pale icy-white).
    const char* line1 = "GALAXY COLLISION";
    const char* line2 = "SIMULATOR";
    float w1 = g_renderer.TextWidth(line1, 76.0f, true);
    float w2 = g_renderer.TextWidth(line2, 76.0f, true);
    g_renderer.DrawText(line1, (W - w1) * 0.5f, 300.0f, 76.0f, TEXT, true);
    g_renderer.DrawText(line2, (W - w2) * 0.5f, 392.0f, 76.0f, TEXT, true);

    // Subtitle.
    const char* sub = "Milky Way vs Andromeda";
    float ws = g_renderer.TextWidth(sub, 26.0f, false);
    g_renderer.DrawText(sub, (W - ws) * 0.5f, 452.0f, 26.0f,
                        C(200, 205, 215, 255), false);

    // Credits badge, directly below the subtitle (mandatory).
    const char* credits = "Developed by Mashhood Ali & Hina Batool";
    float wc = g_renderer.TextWidth(credits, 20.0f, false);
    float bw = wc + 56.0f;
    float bx = (W - bw) * 0.5f;
    float by = 478.0f;
    g_renderer.DrawRect(bx, by, bw, 46.0f, C(20, 24, 32, 200));
    g_renderer.DrawRectOutline(bx, by, bw, 46.0f, C(56, 189, 248, 120), 1.0f);
    g_renderer.DrawText(credits, bx + 28.0f, by + 30.0f, 20.0f, TEXT, false);

    // Wide glowing Start button. The goal menu picture has a LIGHT
    // icy-blue button with DARK navy text (not a dark button with
    // white text), so the gradient is light and the text is dark.
    float sbw = 520.0f;
    float sbx = (W - sbw) * 0.5f;
    float sby = 566.0f;
    g_renderer.DrawRect(sbx - 6.0f, sby - 6.0f, sbw + 12.0f, 78.0f,
                        C(56, 189, 248, 40));
    g_renderer.DrawGradientRect(sbx, sby, sbw, 66.0f,
                                C(186, 230, 253, 255), C(125, 211, 252, 255));
    const char* startText = "Start Simulation";
    float wst = g_renderer.TextWidth(startText, 26.0f, true);
    g_renderer.DrawText(startText, sbx + (sbw - wst) * 0.5f, sby + 43.0f,
                        26.0f, C(11, 18, 32, 255), true);
    AddZone(sbx, sby, sbw, 66.0f, ACT_START);

    // Four preset cards in a row.
    float cw = 250.0f;
    float ch = 118.0f;
    float gap = 20.0f;
    float total = 4.0f * cw + 3.0f * gap;
    float cx0 = (W - total) * 0.5f;
    float cy = 688.0f;
    ColorF stripCols[4] = { COL_CYAN, COL_GOLD, COL_PINK, MUTED };
    int preset = engine != NULL ? engine->GetPreset() : 0;
    for (int i = 0; i < 4; i++)
    {
        float cx = cx0 + (float)i * (cw + gap);
        bool sel = (i == preset);
        g_renderer.DrawRect(cx, cy, cw, ch, sel ? PANEL2 : PANEL);
        if (sel)
        {
            g_renderer.DrawRectOutline(cx, cy, cw, ch, COL_CYAN, 2.0f);
        }
        else
        {
            g_renderer.DrawRectOutline(cx, cy, cw, ch, BORDERC, 1.0f);
        }
        g_renderer.DrawRect(cx, cy, cw, 4.0f, stripCols[i]);
        g_renderer.DrawText(PRESET_NAMES[i], cx + 18.0f, cy + 38.0f,
                            20.0f, TEXT, true);
        DrawWrapped(PRESET_DESCS[i], cx + 18.0f, cy + 66.0f, cw - 36.0f,
                    15.0f, MUTED);
        AddZone(cx, cy, cw, ch, ACT_MENU_PRESET_0 + i);
    }

    // Footer (exact text, no CUDA mention).
    const char* foot = "v1.2.4 \xE2\x80\xA2 Build 2026 \xE2\x80\xA2 GPU Accelerated \xE2\x80\xA2 60 FPS Ready";
    float wf = g_renderer.TextWidth(foot, 16.0f, false);
    g_renderer.DrawText(foot, (W - wf) * 0.5f, 1042.0f, 16.0f, MUTED, false);
}

// ---- workspace ----

void UserInterface::DrawWrapped(const char* text, float x, float y, float w,
                                float size, ColorF color)
{
    // Word-wrap a short string into lines no wider than w, drawing
    // each line at 1.5x the font size below the last. (No std::string:
    // fixed buffers only.)
    char line[256];
    int lineLen = 0;
    float lineY = y;
    const char* p = text;
    while (*p)
    {
        // Read one word.
        char word[64];
        int wordLen = 0;
        while (*p == ' ') p++;
        while (*p && *p != ' ' && wordLen < 63)
        {
            word[wordLen++] = *p++;
        }
        word[wordLen] = '\0';
        if (wordLen == 0) break;
        // Would the word fit on this line?
        char test[256];
        if (lineLen == 0)
        {
            snprintf(test, sizeof(test), "%s", word);
        }
        else
        {
            snprintf(test, sizeof(test), "%s %s", line, word);
        }
        if (g_renderer.TextWidth(test, size, false) <= w || lineLen == 0)
        {
            int tl = (int)strlen(test);
            if (tl > 255) tl = 255;
            memcpy(line, test, (size_t)tl);
            line[tl] = '\0';
            lineLen = tl;
        }
        else
        {
            g_renderer.DrawText(line, x, lineY, size, color, false);
            lineY += size * 1.5f;
            int wl = wordLen;
            if (wl > 255) wl = 255;
            memcpy(line, word, (size_t)wl);
            line[wl] = '\0';
            lineLen = wl;
        }
    }
    if (lineLen > 0)
    {
        g_renderer.DrawText(line, x, lineY, size, color, false);
    }
}

void UserInterface::DrawHeader()
{
    float W = (float)winW;
    g_renderer.DrawRect(0.0f, 0.0f, W, 64.0f, PANEL);
    g_renderer.DrawRect(0.0f, 64.0f, W, 1.0f, BORDERC);
    // Spiral icon: two rings and a bright centre.
    g_renderer.DrawCircleOutlineUI(40.0f, 32.0f, 14.0f, COL_CYAN);
    g_renderer.DrawCircleOutlineUI(40.0f, 32.0f, 8.0f, C(56, 189, 248, 180));
    g_renderer.DrawRect(37.0f, 29.0f, 6.0f, 6.0f, C(255, 255, 255, 255));
    g_renderer.DrawText("Galaxy Collision Simulator", 64.0f, 41.0f,
                        22.0f, TEXT, true);

    // Right buttons: + New, Save, Share, Settings.
    struct Btn { const char* label; float w; int action; bool accent; };
    Btn btns[4] =
    {
        { "+ New", 140.0f, ACT_HDR_NEW, true },
        { "Save", 120.0f, ACT_HDR_SAVE, false },
        { "Share", 120.0f, ACT_HDR_SHARE, false },
        { "Settings", 120.0f, ACT_HDR_SETTINGS, false }
    };
    float bx = W - 20.0f;
    for (int i = 3; i >= 0; i--)
    {
        bx -= btns[i].w;
        float by = 12.0f;
        g_renderer.DrawRect(bx, by, btns[i].w, 40.0f, PANEL2);
        g_renderer.DrawRectOutline(bx, by, btns[i].w, 40.0f,
                                   btns[i].accent ? COL_CYAN : BORDERC, 1.0f);
        float tw = g_renderer.TextWidth(btns[i].label, 16.0f, false);
        ColorF tc = btns[i].accent ? COL_CYAN : TEXT;
        g_renderer.DrawText(btns[i].label, bx + (btns[i].w - tw) * 0.5f,
                            by + 27.0f, 16.0f, tc, false);
        AddZone(bx, by, btns[i].w, 40.0f, btns[i].action);
        bx -= 12.0f;
    }
}

void UserInterface::DrawLeftPanel()
{
    float H = (float)winH;
    g_renderer.DrawRect(0.0f, 64.0f, 260.0f, H - 64.0f, PANEL);
    g_renderer.DrawRect(260.0f, 64.0f, 1.0f, H - 64.0f, BORDERC);
    g_renderer.DrawText("GALAXY SELECTOR", 18.0f, 94.0f, 15.0f, MUTED, true);

    int sel = engine != NULL ? engine->GetSelected() : -1;
    struct Card { const char* name; const char* sub; ColorF strip; int action; bool show; GLuint tex; };
    Card cards[3] =
    {
        { "Milky Way", "Spiral \xE2\x80\xA2 200B stars", COL_CYAN, ACT_SEL_MW, true,
          g_renderer.GetBlueTexture() },
        { "Andromeda", "Spiral \xE2\x80\xA2 300B stars", COL_GOLD, ACT_SEL_AND, true,
          g_renderer.GetGoldTexture() },
        { "Intruder", "Dwarf Spiral \xE2\x80\xA2 25K stars", COL_PINK, ACT_SEL_INTRUDER,
          engine != NULL && engine->HasIntruder(), g_renderer.GetGoldTexture() }
    };
    float cy = 108.0f;
    for (int i = 0; i < 3; i++)
    {
        if (!cards[i].show) continue;
        bool selected = (sel == i);
        g_renderer.DrawRect(16.0f, cy, 228.0f, 88.0f, PANEL2);
        g_renderer.DrawRect(16.0f, cy, 4.0f, 88.0f, cards[i].strip);
        if (selected)
        {
            g_renderer.DrawRectOutline(16.0f, cy, 228.0f, 88.0f, COL_CYAN, 2.0f);
        }
        else
        {
            g_renderer.DrawRectOutline(16.0f, cy, 228.0f, 88.0f, BORDERC, 1.0f);
        }
        // Thumbnail: the galaxy's own picture, 56x56 on the left
        // of the card (the goal pictures show a picture on each
        // card, not text alone).
        g_renderer.DrawImage(cards[i].tex, 22.0f, cy + 16.0f, 56.0f, 56.0f,
                             1.0f);
        g_renderer.DrawText(cards[i].name, 90.0f, cy + 36.0f, 19.0f, TEXT, true);
        g_renderer.DrawText(cards[i].sub, 90.0f, cy + 62.0f, 14.0f, MUTED, false);
        AddZone(16.0f, cy, 228.0f, 88.0f, cards[i].action);
        cy += 100.0f;
    }

    // Inspection: what the selected body really is (dynamic_cast).
    float iy = cy + 8.0f;
    g_renderer.DrawText("SELECTED", 18.0f, iy + 16.0f, 13.0f, MUTED, true);
    if (engine != NULL)
    {
        char info[256];
        engine->InspectSelected(info, sizeof(info));
        DrawWrapped(info, 18.0f, iy + 40.0f, 224.0f, 14.0f, TEXT);
    }

    // Preset Scenario readout + Collision Mode cycling selector.
    float py = 560.0f;
    g_renderer.DrawText("Preset Scenario", 18.0f, py + 16.0f, 14.0f, MUTED, false);
    int preset = engine != NULL ? engine->GetPreset() : 0;
    g_renderer.DrawText(PRESET_NAMES[preset], 18.0f, py + 42.0f, 17.0f, TEXT, true);
    g_renderer.DrawText("Collision Mode", 18.0f, py + 76.0f, 14.0f, MUTED, false);
    float my = py + 88.0f;
    g_renderer.DrawRect(16.0f, my, 228.0f, 42.0f, PANEL2);
    g_renderer.DrawRectOutline(16.0f, my, 228.0f, 42.0f, BORDERC, 1.0f);
    g_renderer.DrawText("<", 30.0f, my + 29.0f, 18.0f, COL_CYAN, true);
    float nw = g_renderer.TextWidth(PRESET_NAMES[preset], 16.0f, false);
    g_renderer.DrawText(PRESET_NAMES[preset], 16.0f + (228.0f - nw) * 0.5f,
                        my + 28.0f, 16.0f, TEXT, false);
    g_renderer.DrawText(">", 228.0f, my + 29.0f, 18.0f, COL_CYAN, true);
    AddZone(16.0f, my, 114.0f, 42.0f, ACT_MODE_PREV);
    AddZone(130.0f, my, 114.0f, 42.0f, ACT_MODE_NEXT);

    // Dark Matter Halo checkbox (checked by default).
    float hy = 720.0f;
    bool halo = engine != NULL && engine->GetHalo();
    g_renderer.DrawRect(18.0f, hy, 20.0f, 20.0f, PANEL2);
    g_renderer.DrawRectOutline(18.0f, hy, 20.0f, 20.0f,
                               halo ? COL_CYAN : BORDERC, 1.0f);
    if (halo)
    {
        g_renderer.DrawRect(20.0f, hy + 2.0f, 16.0f, 16.0f, COL_CYAN);
        g_renderer.DrawText("\xE2\x9C\x93", 21.0f, hy + 16.0f, 15.0f,
                            C(5, 7, 12, 255), true);
    }
    g_renderer.DrawText("Dark Matter Halo", 48.0f, hy + 16.0f, 16.0f, TEXT, false);
    AddZone(18.0f, hy, 220.0f, 20.0f, ACT_HALO);

    // + Add Third Galaxy, pinned to the bottom of the sidebar.
    float ay = H - 64.0f - 56.0f;
    bool hasIntruder = engine != NULL && engine->HasIntruder();
    g_renderer.DrawRect(16.0f, ay, 228.0f, 44.0f, PANEL2);
    g_renderer.DrawRectOutline(16.0f, ay, 228.0f, 44.0f,
                               hasIntruder ? BORDERC : COL_CYAN, 1.0f);
    const char* addText = hasIntruder ? "Third Galaxy Added"
                                      : "+ Add Third Galaxy";
    float aw = g_renderer.TextWidth(addText, 16.0f, false);
    ColorF ac = hasIntruder ? MUTED : COL_CYAN;
    g_renderer.DrawText(addText, 16.0f + (228.0f - aw) * 0.5f, ay + 29.0f,
                        16.0f, ac, false);
    if (!hasIntruder)
    {
        AddZone(16.0f, ay, 228.0f, 44.0f, ACT_ADD_GALAXY);
    }
}

void UserInterface::DrawSlider(float x, float y, float w, int id, float t,
                               const char* label, const char* value)
{
    g_renderer.DrawText(label, x, y + 16.0f, 15.0f, MUTED, false);
    float vw = g_renderer.TextWidth(value, 15.0f, true);
    g_renderer.DrawText(value, x + w - vw, y + 16.0f, 15.0f, TEXT, true);
    float ty = y + 28.0f;
    g_renderer.DrawRect(x, ty, w, 8.0f, C(42, 49, 64, 255));
    g_renderer.DrawRect(x, ty, w * t, 8.0f, COL_CYAN);
    float kx = x + w * t - 7.0f;
    if (kx < x) kx = x;
    if (kx > x + w - 14.0f) kx = x + w - 14.0f;
    g_renderer.DrawRect(kx, ty - 3.0f, 14.0f, 14.0f, C(255, 255, 255, 255));
    AddSlider(x, ty - 6.0f, w, 20.0f, id);
}

void UserInterface::DrawRightPanel()
{
    float W = (float)winW;
    float H = (float)winH;
    float px = W - 270.0f;
    g_renderer.DrawRect(px, 64.0f, 270.0f, H - 64.0f, PANEL);
    g_renderer.DrawRect(px, 64.0f, 1.0f, H - 64.0f, BORDERC);
    float x = px + 18.0f;
    float w = 234.0f;
    g_renderer.DrawText("SIMULATION CONTROLS", x, 94.0f, 15.0f, MUTED, true);
    if (engine == NULL) return;

    char buf[64];
    // Simulation Speed 0.1x - 3.0x.
    snprintf(buf, sizeof(buf), "%.2fx", engine->GetSpeed());
    float tSpeed = (engine->GetSpeed() - 0.1f) / 2.9f;
    DrawSlider(x, 122.0f, w, 1, tSpeed, "Simulation Speed", buf);
    // Star Count 25% - 100%, with the REAL simulated count.
    snprintf(buf, sizeof(buf), "%d%% \xE2\x80\xA2 %d stars",
             engine->GetStarPercent(), engine->GetActiveParticles());
    float tStars = (float)(engine->GetStarPercent() - 25) / 75.0f;
    DrawSlider(x, 188.0f, w, 2, tStars, "Star Count", buf);
    // Gravity Strength 0.10 G - 2.00 G.
    snprintf(buf, sizeof(buf), "%.2f G", engine->GetGravity());
    float tGrav = (engine->GetGravity() - 0.10f) / 1.90f;
    DrawSlider(x, 254.0f, w, 3, tGrav, "Gravity Strength", buf);

    // Time Elapsed: Myr, switching to Gyr above 1000 Myr.
    float myr = engine->GetSimTime() * MYR_PER_SECOND;
    if (myr >= 1000.0f)
    {
        snprintf(buf, sizeof(buf), "%.2f Gyr", myr / 1000.0f);
    }
    else
    {
        snprintf(buf, sizeof(buf), "%.0f Myr", myr);
    }
    g_renderer.DrawText("Time Elapsed", x, 348.0f, 15.0f, MUTED, false);
    g_renderer.DrawText(buf, x, 374.0f, 18.0f, TEXT, true);

    // Legend.
    g_renderer.DrawText("Legend", x, 420.0f, 15.0f, MUTED, false);
    struct Leg { const char* label; ColorF col; };
    Leg legs[3] =
    {
        { "Blue Stars", COL_CYAN },
        { "Gold Stars", COL_GOLD },
        { "Pink Gas", COL_PINK }
    };
    for (int i = 0; i < 3; i++)
    {
        float ly = 436.0f + (float)i * 26.0f;
        g_renderer.DrawRect(x, ly, 12.0f, 12.0f, legs[i].col);
        g_renderer.DrawText(legs[i].label, x + 22.0f, ly + 11.0f,
                            15.0f, TEXT, false);
    }

    // Run / Pause: a wide gradient button while paused, a dark
    // outlined button while running.
    float ry = 540.0f;
    bool running = engine->IsRunning();
    if (!running)
    {
        g_renderer.DrawGradientRect(x, ry, w, 54.0f, COL_CYAN, COL_BLUE);
        const char* runText = "\xE2\x96\xB6 Run Simulation";
        float tw = g_renderer.TextWidth(runText, 18.0f, true);
        g_renderer.DrawText(runText, x + (w - tw) * 0.5f, ry + 35.0f,
                            18.0f, C(255, 255, 255, 255), true);
    }
    else
    {
        g_renderer.DrawRect(x, ry, w, 54.0f, PANEL2);
        g_renderer.DrawRectOutline(x, ry, w, 54.0f, COL_CYAN, 1.0f);
        const char* pauseText = "\xE2\x9D\x9A\xE2\x9D\x9A Pause Simulation";
        float tw = g_renderer.TextWidth(pauseText, 18.0f, true);
        g_renderer.DrawText(pauseText, x + (w - tw) * 0.5f, ry + 35.0f,
                            18.0f, TEXT, true);
    }
    AddZone(x, ry, w, 54.0f, ACT_RUN);

    // Reset Simulation (dark).
    float zy = 606.0f;
    g_renderer.DrawRect(x, zy, w, 48.0f, PANEL2);
    g_renderer.DrawRectOutline(x, zy, w, 48.0f, BORDERC, 1.0f);
    const char* resetText = "\xE2\x86\xBB Reset Simulation";
    float rw = g_renderer.TextWidth(resetText, 17.0f, false);
    g_renderer.DrawText(resetText, x + (w - rw) * 0.5f, zy + 31.0f,
                        17.0f, TEXT, false);
    AddZone(x, zy, w, 48.0f, ACT_RESET);

    // Live stats at the bottom of the panel.
    float sy = H - 110.0f;
    snprintf(buf, sizeof(buf), "FPS: %.0f", engine->GetFps());
    g_renderer.DrawText(buf, x, sy, 14.0f, MUTED, false);
    snprintf(buf, sizeof(buf), "Frame: %d", engine->GetFrameCount());
    g_renderer.DrawText(buf, x, sy + 24.0f, 14.0f, MUTED, false);
    // Kinetic energy is in simulation units (1/2 * mass * v^2 with
    // mass in sim units and v in px/s): show it in scientific
    // notation WITH the unit, never as a bare raw number.
    g_renderer.DrawText("Kinetic energy (sim units):", x, sy + 48.0f,
                        14.0f, MUTED, false);
    snprintf(buf, sizeof(buf), "%.2e",
             engine->GetTotalKineticEnergy());
    g_renderer.DrawText(buf, x, sy + 72.0f, 14.0f, MUTED, false);
}

void UserInterface::DrawHudPill(float vx, float vy, float vw, float vh)
{
    if (engine == NULL) return;
    char buf[256];
    Vec2 pan = engine->GetPan();
    // The pill carries the camera readout (zoom + pan) and the
    // phase of the collision (Approach / Merged), plus the frame,
    // the real particle count and the measured FPS.
    const char* phase = engine->IsMerged() ? "Merged" : "Approach";
    snprintf(buf, sizeof(buf),
             "Zoom %.2fx \xE2\x80\xA2 Pan (%.0f, %.0f) \xE2\x80\xA2 %s "
             "\xE2\x80\xA2 Frame %d \xE2\x80\xA2 %d particles "
             "\xE2\x80\xA2 %.0f FPS",
             engine->GetZoom(), pan.x, pan.y, phase,
             engine->GetFrameCount(),
             engine->GetActiveParticles(), engine->GetFps());
    float tw = g_renderer.TextWidth(buf, 15.0f, false);
    float pw = tw + 44.0f;
    float px = vx + (vw - pw) * 0.5f;
    float py = vy + vh - 56.0f;
    g_renderer.DrawRect(px, py, pw, 40.0f, C(10, 13, 18, 200));
    g_renderer.DrawRectOutline(px, py, pw, 40.0f, C(42, 49, 64, 200), 1.0f);
    g_renderer.DrawText(buf, px + 22.0f, py + 26.0f, 15.0f, TEXT, false);
    pillX = px; pillY = py; pillW = pw; pillH = 40.0f;
}

void UserInterface::DrawBanner()
{
    if (engine == NULL) return;
    if (engine->GetBannerTime() <= 0.0f)
    {
        bannerW = 0.0f;
        bannerH = 0.0f;
        bannerSlide = 0.0f;
        return;
    }
    // Slide in from above the header over the first quarter second.
    if (bannerSlide < 1.0f)
    {
        bannerSlide += 0.25f;
        if (bannerSlide > 1.0f) bannerSlide = 1.0f;
    }
    float vx, vy, vw, vh;
    ComputeViewport(vx, vy, vw, vh);
    const char* msg = engine->GetBanner();
    float tw = g_renderer.TextWidth(msg, 16.0f, false);
    float bw = tw + 48.0f;
    if (bw > vw - 40.0f) bw = vw - 40.0f;
    float bx = vx + (vw - bw) * 0.5f;
    float by = vy + 12.0f + (1.0f - bannerSlide) * -58.0f;
    g_renderer.DrawRect(bx, by, bw, 46.0f, C(185, 28, 28, 235));
    g_renderer.DrawRectOutline(bx, by, bw, 46.0f, C(252, 165, 165, 255), 1.0f);
    g_renderer.DrawText(msg, bx + 24.0f, by + 30.0f, 16.0f,
                        C(255, 255, 255, 255), false);
    bannerX = bx; bannerY = by; bannerW = bw; bannerH = 46.0f;
}

void UserInterface::DrawSettingsPopup()
{
    float W = (float)winW;
    float H = (float)winH;
    // Backdrop (clicking it closes the popup).
    g_renderer.DrawRect(0.0f, 0.0f, W, H, C(0, 0, 0, 130));
    AddZone(0.0f, 0.0f, W, H, ACT_SETTINGS_CLOSE);
    float pw = 480.0f;
    float ph = 400.0f;
    float px = (W - pw) * 0.5f;
    float py = (H - ph) * 0.5f;
    g_renderer.DrawRect(px, py, pw, ph, PANEL);
    g_renderer.DrawRectOutline(px, py, pw, ph, BORDERC, 1.0f);
    g_renderer.DrawText("Settings", px + 24.0f, py + 44.0f, 24.0f, TEXT, true);

    // Bloom toggle.
    float by = py + 84.0f;
    bool bloom = engine != NULL && engine->IsBloom();
    g_renderer.DrawRect(px + 24.0f, by, 20.0f, 20.0f, PANEL2);
    g_renderer.DrawRectOutline(px + 24.0f, by, 20.0f, 20.0f,
                               bloom ? COL_CYAN : BORDERC, 1.0f);
    if (bloom)
    {
        g_renderer.DrawRect(px + 26.0f, by + 2.0f, 16.0f, 16.0f, COL_CYAN);
        g_renderer.DrawText("\xE2\x9C\x93", px + 27.0f, by + 16.0f, 15.0f,
                            C(5, 7, 12, 255), true);
    }
    g_renderer.DrawText("Bloom (B)", px + 54.0f, by + 16.0f, 17.0f, TEXT, false);
    AddZone(px + 24.0f, by, 220.0f, 20.0f, ACT_BLOOM);

    // Current values, read-only.
    if (engine != NULL)
    {
        char buf[128];
        float ry = py + 140.0f;
        snprintf(buf, sizeof(buf), "Simulation Speed: %.2fx", engine->GetSpeed());
        g_renderer.DrawText(buf, px + 24.0f, ry, 16.0f, MUTED, false);
        snprintf(buf, sizeof(buf), "Star Count: %d%% (%d particles)",
                 engine->GetStarPercent(), engine->GetActiveParticles());
        g_renderer.DrawText(buf, px + 24.0f, ry + 30.0f, 16.0f, MUTED, false);
        snprintf(buf, sizeof(buf), "Gravity Strength: %.2f G", engine->GetGravity());
        g_renderer.DrawText(buf, px + 24.0f, ry + 60.0f, 16.0f, MUTED, false);
        snprintf(buf, sizeof(buf), "Preset: %s", PRESET_NAMES[engine->GetPreset()]);
        g_renderer.DrawText(buf, px + 24.0f, ry + 90.0f, 16.0f, MUTED, false);
    }

    // Save Settings / Close.
    float sy = py + ph - 72.0f;
    g_renderer.DrawGradientRect(px + 24.0f, sy, 200.0f, 48.0f, COL_CYAN, COL_BLUE);
    const char* saveText = "Save Settings";
    float sw = g_renderer.TextWidth(saveText, 17.0f, true);
    g_renderer.DrawText(saveText, px + 24.0f + (200.0f - sw) * 0.5f, sy + 31.0f,
                        17.0f, C(255, 255, 255, 255), true);
    AddZone(px + 24.0f, sy, 200.0f, 48.0f, ACT_SETTINGS_SAVE);
    g_renderer.DrawRect(px + 256.0f, sy, 200.0f, 48.0f, PANEL2);
    g_renderer.DrawRectOutline(px + 256.0f, sy, 200.0f, 48.0f, BORDERC, 1.0f);
    const char* closeText = "Close";
    float cw = g_renderer.TextWidth(closeText, 17.0f, false);
    g_renderer.DrawText(closeText, px + 256.0f + (200.0f - cw) * 0.5f, sy + 31.0f,
                        17.0f, TEXT, false);
    AddZone(px + 256.0f, sy, 200.0f, 48.0f, ACT_SETTINGS_CLOSE);
}

void UserInterface::DrawWorkspace()
{
    DrawHeader();
    if (!panelsHidden)
    {
        DrawLeftPanel();
        DrawRightPanel();
    }
    float vx, vy, vw, vh;
    ComputeViewport(vx, vy, vw, vh);
    DrawHudPill(vx, vy, vw, vh);
}

// ---- actions ----

void UserInterface::DoSave()
{
    if (engine == NULL) return;
    const char* name = PRESET_NAMES[engine->GetPreset()];
    if (engine->SaveScenario(name) && engine->SaveSettings())
    {
        char msg[128];
        snprintf(msg, sizeof(msg), "Scenario saved: %s", name);
        engine->ShowBanner(msg);
    }
    else
    {
        engine->ShowBanner("Could not save the scenario file.");
    }
}

void UserInterface::DoAction(int action)
{
    if (engine == NULL) return;
    switch (action)
    {
    case ACT_START:
        menuMode = false;
        break;
    case ACT_MENU_PRESET_0:
    case ACT_MENU_PRESET_1:
    case ACT_MENU_PRESET_2:
    case ACT_MENU_PRESET_3:
        engine->SetPreset(action - ACT_MENU_PRESET_0);
        break;
    case ACT_HDR_NEW:
        engine->Reset();
        engine->ShowBanner("New simulation started");
        break;
    case ACT_HDR_SAVE:
        DoSave();
        break;
    case ACT_HDR_SHARE:
        if (g_renderer.SaveScreenshot("galaxy-share.png"))
        {
            engine->ShowBanner("Screenshot saved: galaxy-share.png");
        }
        else
        {
            engine->ShowBanner("Could not save the screenshot.");
        }
        break;
    case ACT_HDR_SETTINGS:
        showSettings = true;
        break;
    case ACT_SEL_MW:
        engine->SetSelected(0);
        break;
    case ACT_SEL_AND:
        engine->SetSelected(1);
        break;
    case ACT_SEL_INTRUDER:
        engine->SetSelected(engine->GetBodyCount() - 1);
        break;
    case ACT_MODE_PREV:
    {
        int p = engine->GetPreset() - 1;
        if (p < 0) p = 3;
        engine->SetPreset(p);
        break;
    }
    case ACT_MODE_NEXT:
    {
        int p = engine->GetPreset() + 1;
        if (p > 3) p = 0;
        engine->SetPreset(p);
        break;
    }
    case ACT_HALO:
        engine->SetHalo(!engine->GetHalo());
        break;
    case ACT_ADD_GALAXY:
        try
        {
            engine->AddThirdGalaxy();
        }
        catch (SimulationException& e)
        {
            engine->ShowBanner(e.what());
        }
        break;
    case ACT_RUN:
        engine->ToggleRunning();
        break;
    case ACT_RESET:
        engine->Reset();
        break;
    case ACT_BLOOM:
        engine->ToggleBloom();
        break;
    case ACT_SETTINGS_SAVE:
        if (engine->SaveSettings())
        {
            engine->ShowBanner("Settings saved");
        }
        else
        {
            engine->ShowBanner("Could not save settings.txt.");
        }
        showSettings = false;
        break;
    case ACT_SETTINGS_CLOSE:
        showSettings = false;
        break;
    default:
        break;
    }
}

void UserInterface::Draw(float dt)
{
    (void)dt;
    zoneCount = 0;
    sliderCount = 0;
    if (menuMode)
    {
        DrawMenu();
    }
    else
    {
        DrawWorkspace();
    }
    DrawBanner();
    if (showSettings)
    {
        DrawSettingsPopup();
    }
}
