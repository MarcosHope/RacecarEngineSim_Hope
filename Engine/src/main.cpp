// Engine wireframe learning tool — window, input, and main loop.
// Modes: 0 = V6 engine stand, 1 = MZR engine stand, 2 = FE2 car, 3 = LMP3 car.
#include "audio.h"
#include "car_config.h"
#include "car_sim.h"
#include "car_visual.h"
#include "engine_config.h"
#include "engine_sim.h"
#include "engine_visual.h"
#include "renderer.h"
#include "ui.h"
#include "gl_core.h"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

int runSelftest(); // selftest.cpp

namespace {

constexpr int FIRST_CAR_MODE = 2;    // modes 2+ are cars

struct App {
    EngineSim sim;                       // engine-stand modes
    std::vector<EngineConfig> engines;
    std::vector<CarSim> cars;            // car modes (state persists across switches)
    int mode = 0;
    int pendingMode = -1;
    OrbitCamera camera;
    bool dragging = false;
    double lastX = 0, lastY = 0;
    float masterVol = 0.55f;
    bool muted = false;

    bool inCar() const { return mode >= FIRST_CAR_MODE; }
    CarSim& car() { return cars[mode - FIRST_CAR_MODE]; }
};

void frameCamera(App& app) {
    app.camera = OrbitCamera{};
    if (app.inCar()) {
        app.camera.yawRad = 2.30f;
        app.camera.pitchRad = 0.26f;
        app.camera.distance = carViewRadius(app.car().config()) * 3.1f;
        app.camera.target = {0.2f, 0.45f, 0};
    } else {
        float r = engineViewRadius(app.engines[app.mode]);
        app.camera.yawRad = 0.7f;
        app.camera.pitchRad = 0.32f;
        app.camera.distance = r * 3.0f;
        app.camera.target = {0, r * 0.35f, 0};
    }
}

void switchMode(App& app, int idx) {
    int maxMode = FIRST_CAR_MODE + (int)app.cars.size() - 1;
    if (idx < 0 || idx > maxMode || idx == app.mode) return;
    int prev = app.mode;
    app.mode = idx;
    if (!app.inCar()) {
        // Loading an engine onto the stand resets it; keep the driver inputs.
        float th = app.sim.throttle, ld = app.sim.load, burn = app.sim.fuelBurnScale;
        app.sim.reset(app.engines[idx]);
        if (prev < FIRST_CAR_MODE) {
            app.sim.throttle = th;
            app.sim.load = ld;
        }
        app.sim.fuelBurnScale = burn;
    }
    // Car state (odometer, fuel, temp) persists across mode switches.
    frameCamera(app);
}

void keyCallback(GLFWwindow* win, int key, int, int action, int) {
    App* app = (App*)glfwGetWindowUserPointer(win);
    if (action != GLFW_PRESS) return;
    if (ImGui::GetIO().WantCaptureKeyboard &&
        key != GLFW_KEY_ESCAPE && (key < GLFW_KEY_1 || key > GLFW_KEY_4))
        return;
    bool carMode = app->inCar();
    switch (key) {
        case GLFW_KEY_ESCAPE: glfwSetWindowShouldClose(win, GLFW_TRUE); break;
        case GLFW_KEY_1: app->pendingMode = 0; break;
        case GLFW_KEY_2: app->pendingMode = 1; break;
        case GLFW_KEY_3: app->pendingMode = 2; break;
        case GLFW_KEY_4: app->pendingMode = 3; break;
        case GLFW_KEY_I:
            if (carMode) app->car().engine().ignition = !app->car().engine().ignition;
            else app->sim.ignition = !app->sim.ignition;
            break;
        case GLFW_KEY_R:
            if (carMode) app->car().refuel();
            else app->sim.refuel();
            break;
        case GLFW_KEY_C: frameCamera(*app); break;
        case GLFW_KEY_M: app->muted = !app->muted; break;
        case GLFW_KEY_X:
            if (carMode) app->car().throttle = 0.0f;
            else app->sim.throttle = 0.0f;
            break;
        case GLFW_KEY_E:
            if (carMode) app->car().shiftUp();
            break;
        case GLFW_KEY_Q:
            if (carMode) app->car().shiftDown();
            break;
        default: break;
    }
}

void mouseButtonCallback(GLFWwindow* win, int button, int action, int) {
    App* app = (App*)glfwGetWindowUserPointer(win);
    if (button != GLFW_MOUSE_BUTTON_LEFT) return;
    if (action == GLFW_PRESS && !ImGui::GetIO().WantCaptureMouse) {
        app->dragging = true;
        glfwGetCursorPos(win, &app->lastX, &app->lastY);
    } else if (action == GLFW_RELEASE) {
        app->dragging = false;
    }
}

void cursorPosCallback(GLFWwindow* win, double x, double y) {
    App* app = (App*)glfwGetWindowUserPointer(win);
    if (!app->dragging) return;
    app->camera.yawRad -= (float)(x - app->lastX) * 0.008f;
    app->camera.pitchRad += (float)(y - app->lastY) * 0.008f;
    if (app->camera.pitchRad > 1.45f) app->camera.pitchRad = 1.45f;
    if (app->camera.pitchRad < -1.45f) app->camera.pitchRad = -1.45f;
    app->lastX = x;
    app->lastY = y;
}

void scrollCallback(GLFWwindow* win, double, double dy) {
    App* app = (App*)glfwGetWindowUserPointer(win);
    if (ImGui::GetIO().WantCaptureMouse) return;
    app->camera.distance *= std::pow(0.92f, (float)dy);
    if (app->camera.distance < 0.15f) app->camera.distance = 0.15f;
    if (app->camera.distance > 30.0f) app->camera.distance = 30.0f;
}

// Engine-stand throttle is sticky (slider-like); car pedals spring back.
void pollHeldKeys(GLFWwindow* window, App& app, float dt) {
    if (ImGui::GetIO().WantCaptureKeyboard) return;
    bool up = glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS ||
              glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS;
    bool down = glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS ||
                glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS;

    if (app.inCar()) {
        CarSim& car = app.car();
        car.throttle += (up ? 4.0f : -5.0f) * dt;
        car.brake += (down ? 5.0f : -6.0f) * dt;
        if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS) car.throttle = 1.0f;
        car.throttle = car.throttle < 0 ? 0 : (car.throttle > 1 ? 1 : car.throttle);
        car.brake = car.brake < 0 ? 0 : (car.brake > 1 ? 1 : car.brake);
    } else {
        float rate = 1.5f * dt;
        if (up) app.sim.throttle += rate;
        if (down) app.sim.throttle -= rate;
        if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS) app.sim.throttle += 6.0f * dt;
        if (app.sim.throttle < 0) app.sim.throttle = 0;
        if (app.sim.throttle > 1) app.sim.throttle = 1;
    }
}

} // namespace

int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i)
        if (std::strcmp(argv[i], "--selftest") == 0) return runSelftest();

    if (!glfwInit()) {
        std::fprintf(stderr, "glfwInit failed\n");
        return 1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 8);

    GLFWwindow* window = glfwCreateWindow(1500, 950, "Engine Sim - 4-Stroke Wireframe", nullptr, nullptr);
    if (!window) {
        std::fprintf(stderr, "window creation failed\n");
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    if (!glCoreLoad()) {
        std::fprintf(stderr, "failed to load OpenGL 3.3 functions\n");
        glfwTerminate();
        return 1;
    }

    App app;
    app.engines = {makeV6TwinTurbo35(), makeMazdaMZR20()};
    app.sim.reset(app.engines[0]);
    app.cars.resize(2);
    app.cars[0].reset(makeFE2());
    app.cars[1].reset(makeLMP3());
    frameCamera(app);

    std::vector<const char*> modeNames = {app.engines[0].name.c_str(),
                                          app.engines[1].name.c_str(),
                                          app.cars[0].config().name.c_str(),
                                          app.cars[1].config().name.c_str()};

    glfwSetWindowUserPointer(window, &app);
    // Install our callbacks first; the ImGui backend chains to them.
    glfwSetKeyCallback(window, keyCallback);
    glfwSetMouseButtonCallback(window, mouseButtonCallback);
    glfwSetCursorPosCallback(window, cursorPosCallback);
    glfwSetScrollCallback(window, scrollCallback);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    applyTerminalStyle();
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    LineRenderer renderer;
    if (!renderer.init()) {
        std::fprintf(stderr, "renderer init failed\n");
        glfwTerminate();
        return 1;
    }

    EngineAudio audio;
    if (!audio.start())
        std::fprintf(stderr, "audio device unavailable - continuing muted\n");

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_MULTISAMPLE);
    glEnable(GL_LINE_SMOOTH);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    LineBatch batch;
    std::vector<CylinderLabel> labels;
    double lastTime = glfwGetTime();

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();

        double now = glfwGetTime();
        double dt = now - lastTime;
        lastTime = now;
        if (dt > 0.05) dt = 0.05;

        if (app.pendingMode >= 0) {
            switchMode(app, app.pendingMode);
            app.pendingMode = -1;
        }

        pollHeldKeys(window, app, (float)dt);

        if (app.inCar()) app.car().update(dt);
        else app.sim.update(dt);

        // Feed the audio synth from the active sim.
        {
            const EngineSim& e = app.inCar() ? app.car().engine() : app.sim;
            float order = e.config().cylinders * 0.5f;
            float wind = app.inCar() ? std::fmin((float)app.car().speedMS() / 80.0f, 1.0f) : 0.0f;
            float thr = app.inCar() ? app.car().throttle : app.sim.throttle;
            audio.update((float)e.rpm(), order, thr, e.turboSpoolFrac(), wind,
                         e.running(), e.revLimiterActive(), e.starterActive());
            audio.setVolume(app.muted ? 0.0f : app.masterVol);
        }

        int fbw, fbh;
        glfwGetFramebufferSize(window, &fbw, &fbh);
        if (fbh == 0) fbh = 1;
        glViewport(0, 0, fbw, fbh);
        glClearColor(0.012f, 0.02f, 0.016f, 1.0f);  // near-black CRT background
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        Mat4 vp = app.camera.viewProj((float)fbw / (float)fbh);
        batch.clear();
        if (app.inCar()) buildCarWireframe(batch, app.car(), labels);
        else buildEngineWireframe(batch, app.sim, labels);
        glLineWidth(1.5f);
        renderer.draw(batch, vp);

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        drawScanlines(ImGui::GetIO().DisplaySize.x, ImGui::GetIO().DisplaySize.y);

        AudioUI audioUI{&app.masterVol, &app.muted};
        UIActions actions = app.inCar()
                                ? drawCarUI(app.car(), modeNames, app.mode, audioUI)
                                : drawUI(app.sim, modeNames, app.mode, audioUI);
        if (actions.switchMode >= 0) app.pendingMode = actions.switchMode;
        drawCylinderLabels(labels, vp, ImGui::GetIO().DisplaySize.x, ImGui::GetIO().DisplaySize.y);

        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(window);
    }

    audio.shutdown();
    renderer.shutdown();
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
