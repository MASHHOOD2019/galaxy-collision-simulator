// main.cpp
// Author: Mashhood Ali
// Galaxy Collision Simulator: Milky Way vs Andromeda.
// Entry point: opens the window, starts the renderer and the engine,
// and runs the frame loop (Update, then Render, then the UI chrome).
// A SimulationException anywhere in the frame is caught here and
// shown as a red banner; the app keeps running, it never crashes.
//
// Screenshot mode (for verification, no window shown):
//   ./GalaxyCollision --shot menu|approach|merger [--frames N]
//                     [--bloom on|off] [--out file.png]
// It runs N fixed frames and saves one PNG, then exits.
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include "GpuRenderer.h"
#include "SimulationEngine.h"
#include "UserInterface.h"
#include "SimulationException.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>

static UserInterface* g_ui = NULL;

static void ErrorCallback(int err, const char* desc)
{
    fprintf(stderr, "GLFW error %d: %s\n", err, desc);
}

static void FramebufferSizeCallback(GLFWwindow* window, int width, int height)
{
    (void)window;
    glViewport(0, 0, width, height);
    g_renderer.Resize(width, height);
    if (g_ui != NULL)
    {
        g_ui->SetWindowSize(width, height);
    }
}

static void MouseButtonCallback(GLFWwindow* window, int button, int action, int mods)
{
    (void)mods;
    if (button != GLFW_MOUSE_BUTTON_LEFT || g_ui == NULL) return;
    double x, y;
    glfwGetCursorPos(window, &x, &y);
    if (action == GLFW_PRESS)
    {
        g_ui->Click((float)x, (float)y);
    }
    g_ui->SetMouse((float)x, (float)y, action == GLFW_PRESS);
}

static void CursorPosCallback(GLFWwindow* window, double x, double y)
{
    if (g_ui == NULL) return;
    int state = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT);
    g_ui->SetMouse((float)x, (float)y, state == GLFW_PRESS);
}

static void ScrollCallback(GLFWwindow* window, double xoff, double yoff)
{
    (void)window;
    (void)xoff;
    if (g_ui != NULL)
    {
        g_ui->Wheel((float)yoff);
    }
}

static void KeyCallback(GLFWwindow* window, int key, int scancode, int action, int mods)
{
    (void)window;
    (void)scancode;
    (void)mods;
    if (action != GLFW_PRESS || g_ui == NULL) return;
    g_ui->Key(key);
}

static void PrintUsage()
{
    printf("Galaxy Collision Simulator v1.2.4\n");
    printf("Usage:\n");
    printf("  GalaxyCollision [--shot menu|approach|merger] [--frames N]\n");
    printf("                  [--bloom on|off] [--out file.png]\n");
    printf("Keys: Space run/pause, R reset, S save, H hide panels,\n");
    printf("      B bloom on/off, Esc back to menu.\n");
}

int main(int argc, char** argv)
{
    // ---- screenshot mode? ----
    // --shot menu|approach|merger [--frames N] [--bloom on|off]
    // [--out file.png]
    int shotMode = 0; // 0 = interactive, 1 = menu, 2 = approach, 3 = merger
    int shotFrames = 240;
    bool shotBloom = true;
    char shotOut[256];
    shotOut[0] = '\0';
    for (int i = 1; i < argc; i++)
    {
        if (strcmp(argv[i], "--shot") == 0 && i + 1 < argc)
        {
            i++;
            if (strcmp(argv[i], "menu") == 0) shotMode = 1;
            else if (strcmp(argv[i], "approach") == 0) shotMode = 2;
            else if (strcmp(argv[i], "merger") == 0) shotMode = 3;
            else
            {
                printf("Unknown shot mode: %s\n", argv[i]);
                PrintUsage();
                return 1;
            }
        }
        else if (strcmp(argv[i], "--frames") == 0 && i + 1 < argc)
        {
            i++;
            shotFrames = atoi(argv[i]);
            if (shotFrames < 1) shotFrames = 1;
            if (shotFrames > 5000) shotFrames = 5000;
        }
        else if (strcmp(argv[i], "--bloom") == 0 && i + 1 < argc)
        {
            i++;
            shotBloom = (strcmp(argv[i], "off") != 0);
        }
        else if (strcmp(argv[i], "--out") == 0 && i + 1 < argc)
        {
            i++;
            int j = 0;
            while (argv[i][j] != '\0' && j < 255)
            {
                shotOut[j] = argv[i][j];
                j++;
            }
            shotOut[j] = '\0';
        }
        else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0)
        {
            PrintUsage();
            return 0;
        }
        else
        {
            printf("Unknown argument: %s\n", argv[i]);
            PrintUsage();
            return 1;
        }
    }
    if (shotMode != 0 && shotOut[0] == '\0')
    {
        const char* defName = (shotMode == 1) ? "shot_menu.png"
            : (shotMode == 2) ? "shot_approach.png" : "shot_merger.png";
        int j = 0;
        while (defName[j] != '\0')
        {
            shotOut[j] = defName[j];
            j++;
        }
        shotOut[j] = '\0';
    }

    // ---- window ----
    glfwSetErrorCallback(ErrorCallback);
    if (!glfwInit())
    {
        fprintf(stderr, "Could not start GLFW\n");
        return 1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    if (shotMode != 0)
    {
        // Screenshot mode: no visible window.
        glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    }
    GLFWwindow* window = glfwCreateWindow(1920, 1080,
                                          "Galaxy Collision Simulator",
                                          NULL, NULL);
    if (window == NULL)
    {
        fprintf(stderr, "Could not open a window\n");
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    glfwSetWindowSizeLimits(window, 1280, 720, GLFW_DONT_CARE, GLFW_DONT_CARE);
    glfwSwapInterval(1); // vsync: one frame per screen refresh
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        fprintf(stderr, "Could not load OpenGL\n");
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }
    printf("OpenGL %s, renderer: %s\n",
           glGetString(GL_VERSION), glGetString(GL_RENDERER));

    // ---- renderer, engine, UI ----
    int fbW = 1920;
    int fbH = 1080;
    glfwGetFramebufferSize(window, &fbW, &fbH);
    glViewport(0, 0, fbW, fbH);
    if (!g_renderer.Init(fbW, fbH))
    {
        fprintf(stderr, "Could not start the renderer\n");
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }
    SimulationEngine engine;
    UserInterface ui;
    g_ui = &ui;
    ui.SetEngine(&engine);
    ui.SetWindowSize(fbW, fbH);
    if (!engine.Init())
    {
        fprintf(stderr, "Could not start the simulation\n");
        g_renderer.Shutdown();
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }
    if (!shotBloom)
    {
        engine.ToggleBloom();
    }
    glfwSetFramebufferSizeCallback(window, FramebufferSizeCallback);
    glfwSetMouseButtonCallback(window, MouseButtonCallback);
    glfwSetCursorPosCallback(window, CursorPosCallback);
    glfwSetScrollCallback(window, ScrollCallback);
    glfwSetKeyCallback(window, KeyCallback);

    // One frame of the sim, drawn into the current viewport:
    // engine.Update, then engine.Render, then ui.Draw. The viewport
    // comes from the UI (menu = full window, workspace = the centre
    // column). Each step is wrapped in try/catch: a
    // SimulationException becomes a red banner, never a crash.
    // (Used by both the interactive loop and screenshot mode.)

    if (shotMode != 0)
    {
        // ---- screenshot mode ----
        if (shotMode == 1)
        {
            ui.SetMenuMode(true);
            // The menu backdrop is the approach state (two galaxies
            // close, bridge forming), like the goal menu picture:
            // the preset start is 900 px apart, two lonely disks
            // with a wide dark gap between them.
            engine.JumpToApproach();
        }
        else
        {
            ui.SetMenuMode(false);
            if (shotMode == 2)
            {
                engine.JumpToApproach();
            }
            else
            {
                engine.JumpToMerger();
            }
        }
        double shotStart = glfwGetTime();
        for (int f = 0; f < shotFrames; f++)
        {
            try
            {
                engine.Update(1.0f / 60.0f);
            }
            catch (SimulationException& e)
            {
                engine.ShowBanner(e.what());
            }
            // Honest FPS: the shot loop steps physics at a fixed
            // 1/60 s, so the engine's own meter would always read
            // 60. Measure the real wall-clock rate instead and show
            // that in the HUD (on llvmpipe this is ~1 FPS at 200k
            // particles; on a real GPU it is the true rate).
            double elapsed = glfwGetTime() - shotStart;
            if (elapsed > 0.0)
            {
                engine.SetMeasuredFps((float)((f + 1) / elapsed));
            }
            float vx, vy, vw, vh;
            ui.GetViewport(vx, vy, vw, vh);
            g_renderer.SetViewport(vx, vy, vw, vh);
            // The menu hides the halo rings (they would cross the title).
            engine.SetHaloRings(!ui.IsMenuMode());
            try
            {
                engine.Render();
            }
            catch (SimulationException& e)
            {
                engine.ShowBanner(e.what());
            }
            ui.Draw(1.0f / 60.0f);
            glFinish();
            if ((f + 1) % 60 == 0)
            {
                printf("shot: frame %d / %d\n", f + 1, shotFrames);
            }
        }
        if (g_renderer.SaveScreenshot(shotOut))
        {
            printf("shot saved: %s (%d frames)\n", shotOut, shotFrames);
            double shotElapsed = glfwGetTime() - shotStart;
            if (shotElapsed > 0.0)
            {
                printf("shot: %d frames in %.2f s (avg %.2f FPS, "
                       "measured, not vsync)\n",
                       shotFrames, shotElapsed, shotFrames / shotElapsed);
            }
        }
        else
        {
            printf("shot failed: could not save %s\n", shotOut);
            engine.Shutdown();
            g_renderer.Shutdown();
            glfwDestroyWindow(window);
            glfwTerminate();
            return 1;
        }
        engine.Shutdown();
        g_renderer.Shutdown();
        glfwDestroyWindow(window);
        glfwTerminate();
        return 0;
    }

    // ---- interactive loop ----
    ui.SetMenuMode(true);
    double last = glfwGetTime();
    while (!glfwWindowShouldClose(window))
    {
        double now = glfwGetTime();
        float dt = (float)(now - last);
        last = now;
        if (dt > 0.25f) dt = 0.25f; // clamp after a hitch
        if (dt < 0.0f) dt = 0.0f;
        try
        {
            engine.Update(dt);
        }
        catch (SimulationException& e)
        {
            engine.ShowBanner(e.what());
        }
        float vx, vy, vw, vh;
        ui.GetViewport(vx, vy, vw, vh);
        g_renderer.SetViewport(vx, vy, vw, vh);
        // The menu hides the halo rings (they would cross the title).
        engine.SetHaloRings(!ui.IsMenuMode());
        try
        {
            engine.Render();
        }
        catch (SimulationException& e)
        {
            engine.ShowBanner(e.what());
        }
        ui.Draw(dt);
        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    engine.Shutdown();
    g_renderer.Shutdown();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
