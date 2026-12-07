// UserInterface.h
// Author: Mashhood Ali
// Every pixel of chrome around the simulation: the menu screen, the
// 3-column workspace (header, left galaxy selector, right controls),
// the HUD pill, the red exception banner and the settings popup.
// It draws with the renderer's UI calls (rects, gradients, text) in
// top-down window pixels, and hit-tests its own hot zones: Draw
// registers the rects, Click dispatches the action. Sliders drag.
// The simulation itself is the engine's job; this class only reads
// its state and calls its controls.
#ifndef USER_INTERFACE_H
#define USER_INTERFACE_H

#include "SimulationEngine.h"
#include "Types.h"

// What a click on a hot zone does.
enum UIAction
{
    ACT_NONE = 0,
    ACT_START,          // menu: Start Simulation
    ACT_MENU_PRESET_0,  // menu preset cards
    ACT_MENU_PRESET_1,
    ACT_MENU_PRESET_2,
    ACT_MENU_PRESET_3,
    ACT_HDR_NEW,        // header: + New
    ACT_HDR_SAVE,       // header: Save
    ACT_HDR_SHARE,      // header: Share (screenshot)
    ACT_HDR_SETTINGS,   // header: Settings
    ACT_SEL_MW,         // selector: Milky Way card
    ACT_SEL_AND,        // selector: Andromeda card
    ACT_SEL_INTRUDER,   // selector: Intruder card
    ACT_MODE_PREV,      // collision mode: previous preset
    ACT_MODE_NEXT,      // collision mode: next preset
    ACT_HALO,           // Dark Matter Halo checkbox
    ACT_ADD_GALAXY,     // + Add Third Galaxy
    ACT_RUN,            // Run / Pause
    ACT_RESET,          // Reset Simulation
    ACT_BLOOM,          // settings: bloom toggle
    ACT_SETTINGS_SAVE,  // settings: Save Settings
    ACT_SETTINGS_CLOSE  // settings: Close (or the backdrop)
};

class UserInterface
{
private:
    SimulationEngine* engine;
    int winW, winH;
    float mouseX, mouseY;
    bool mouseDown;
    bool menuMode;
    bool panelsHidden;
    bool showSettings;
    int activeSlider; // 0 = none, 1 = speed, 2 = stars, 3 = gravity
    bool panning;
    float lastMouseX, lastMouseY;
    float bannerSlide; // 0-1, the banner's slide-in progress

    struct Zone
    {
        float x, y, w, h;
        int action;
    };
    Zone zones[64];
    int zoneCount;

    struct SliderRect
    {
        float x, y, w, h;
        int id;
    };
    SliderRect sliders[4];
    int sliderCount;

    // Rects that sit inside the viewport but must not start a pan.
    float pillX, pillY, pillW, pillH;
    float bannerX, bannerY, bannerW, bannerH;

    void AddZone(float x, float y, float w, float h, int action);
    void AddSlider(float x, float y, float w, float h, int id);
    bool InRect(float x, float y, float rx, float ry, float rw, float rh) const;

    // The sim's viewport: the centre column in workspace mode, the
    // whole window in menu mode (or with the panels hidden).
    void ComputeViewport(float& x, float& y, float& w, float& h) const;

    void DrawMenu();
    void DrawWorkspace();
    void DrawHeader();
    void DrawLeftPanel();
    void DrawRightPanel();
    void DrawHudPill(float vx, float vy, float vw, float vh);
    void DrawBanner();
    void DrawSettingsPopup();
    void DrawSlider(float x, float y, float w, int id, float t,
                    const char* label, const char* value);
    void DrawWrapped(const char* text, float x, float y, float w,
                     float size, ColorF color);
    void DoAction(int action);
    void DoSave();
    void UpdateSliderFromMouse(int id, float mx);

public:
    UserInterface();
    void SetEngine(SimulationEngine* e) { engine = e; }
    void SetWindowSize(int w, int h) { winW = w; winH = h; }
    bool IsMenuMode() const { return menuMode; }
    void SetMenuMode(bool m) { menuMode = m; }
    bool PanelsHidden() const { return panelsHidden; }
    void SetPanelsHidden(bool h) { panelsHidden = h; }
    bool IsSettingsOpen() const { return showSettings; }

    // Input, called by main. Key is a GLFW key code.
    void SetMouse(float x, float y, bool down);
    void Click(float x, float y);
    void Wheel(float dy);
    void Key(int key);

    // The viewport the engine must render into (main sets it into
    // the renderer before engine->Render()).
    void GetViewport(float& x, float& y, float& w, float& h) const
    {
        ComputeViewport(x, y, w, h);
    }
    // Draw all the chrome after the engine has rendered the sim.
    void Draw(float dt);
};

#endif
