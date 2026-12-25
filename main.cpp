int RENDER_W, RENDER_H;
#include "Physics.cpp"
PhysicalCamera* state;
int StateC = 1;
float deltaTime;
struct Rope {
    std::pair<int, int> ids;
    float stiffness = 10.0f;
    float damping = 0.3f;
    float restLength = 0.0f;
};

std::vector<Rope> ropePairs;
std::vector<PlayerBody> body = {};
//these need to be here or itll segfault so let them delette themselves pls
PhysicalMesh mesh = CreateSubdividedVoxel(
    glm::vec3(1, -990, 6), glm::vec3(1, 1, 1), 1.0f, 1.0f, 0.3f, 0.3f, 0.0f, NULL
);
PhysicalMesh mesh2 = CreateSubdividedVoxel(
    glm::vec3(-1, -990, 6.5), glm::vec3(0.25, 0.25, 0.25), 1.0f, 1.0f, 0.3f, 0.3f, 0.0f, NULL
);

std::vector<PhysicalMesh> meshs = {
    mesh,
    mesh2,
    CreateSubdividedVoxel(
        glm::vec3(-4, -1, 2), glm::vec3(80, 0.25, 80), 0.0f, 0.3f, 0.3f, 0.3f, 0.8f, NULL
    )
};

std::vector<Fire> fires;
int sID = 7;

int k1 = meshs.size();
int k2 = body.size();
#include "modular.cpp"
#include <cmath>
#include <algorithm>

static constexpr int UI_W = 960;
static constexpr int UI_H = 640;

enum class UIToolMode {
    VIEW,
    TRANSFORM,
    LINK,
    WORLD
};

struct SlatePalette {
    Uint32 barBg       = 0x4B5568E6;
    Uint32 panelBg     = 0x525D73EC;
    Uint32 border      = 0xAAAAAAFF;
    Uint32 btnIdle     = 0xAAAAAAFF;
    Uint32 btnHover    = 0xCCCCCCFF;
    Uint32 btnActive   = 0xCCCCCCFF;
    Uint32 btnDanger   = 0xFF4444FF;
    Uint32 btnDangerHv = 0xFF6666FF;
    Uint32 btnOk       = 0x22AA22FF;
    Uint32 btnOkHv     = 0x44CC44FF;
    Uint32 inputBg     = 0x444444FF;
    Uint32 inputBord   = 0xAAAAAAFF;
    Uint32 focusCol    = 0xFFFF00FF;

    SDL_Color textMain   = { 255, 255, 255, 255 };
    SDL_Color textDim    = { 200, 200, 200, 255 };
    SDL_Color textAccent = { 255, 255,   0, 255 };
};

static float ClampMeshStiffness(float val) {
    return std::clamp(val, 0.0f, 1.0f);
}

static void DrawRectBorder(SDL_Surface* surf, int x, int y, int w, int h, Uint32 color, int t = 1) {
    if (!surf || w <= 0 || h <= 0) return;
    SDL_Rect top = { x, y, w, t };
    SDL_Rect bot = { x, y + h - t, w, t };
    SDL_Rect lft = { x, y, t, h };
    SDL_Rect rgt = { x + w - t, y, t, h };
    SDL_FillSurfaceRect(surf, &top, color);
    SDL_FillSurfaceRect(surf, &bot, color);
    SDL_FillSurfaceRect(surf, &lft, color);
    SDL_FillSurfaceRect(surf, &rgt, color);
}

static void DrawTextSimple(SDL_Surface* surf, TTF_Font* font, const std::string& str, int x, int y, SDL_Color col) {
    if (!surf || !font || str.empty()) return;
    SDL_Surface* ts = TTF_RenderText_Blended(font, str.c_str(), 0, col);
    if (!ts) return;
    SDL_Rect dst = { x, y, ts->w, ts->h };
    SDL_BlitSurface(ts, nullptr, surf, &dst);
    SDL_DestroySurface(ts);
}

static bool ModeButton(
    SDL_Window* win,
    SDL_Surface* surf,
    TTF_Font* font,
    const SlatePalette& pal,
    const char* label,
    int x, int y, int w, int h,
    bool active = false,
    bool danger = false,
    bool success = false
) {
    Uint32 bg = pal.btnIdle;
    Uint32 hv = pal.btnHover;
    if (active) {
        bg = pal.btnActive;
        hv = 0x3B82F6FF;
    } else if (danger) {
        bg = pal.btnDanger;
        hv = pal.btnDangerHv;
    } else if (success) {
        bg = pal.btnOk;
        hv = pal.btnOkHv;
    }
    bool clicked = DoButton(win, surf, font, label, x, y, w, h, bg, hv, pal.textMain);
    DrawRectBorder(surf, x, y, w, h, active ? pal.focusCol : pal.border, 1);
    return clicked;
}

static bool IsRectInsideClip(int x, int y, int w, int h, const SDL_Rect& clip) {
    return x >= clip.x &&
           y >= clip.y &&
           (x + w) <= (clip.x + clip.w) &&
           (y + h) <= (clip.y + clip.h);
}

static bool DrawClippedButton(
    SDL_Window* win,
    SDL_Surface* surf,
    TTF_Font* font,
    const SlatePalette& pal,
    const SDL_Rect& clip,
    int surfW,
    int surfH,
    const char* label,
    int x, int y, int w, int h
) {
    if (!surf || !IsRectInsideClip(x, y, w, h, clip)) {
        return false;
    }

    int winW = surfW, winH = surfH;
    if (win) SDL_GetWindowSize(win, &winW, &winH);

    float rawMX = 0.0f, rawMY = 0.0f;
    Uint32 mouseState = SDL_GetMouseState(&rawMX, &rawMY);
    float uiMX = (winW > 0) ? (rawMX * static_cast<float>(surfW) / static_cast<float>(winW)) : rawMX;
    float uiMY = (winH > 0) ? (rawMY * static_cast<float>(surfH) / static_cast<float>(winH)) : rawMY;

    bool hovered = (uiMX >= x && uiMX < (x + w) && uiMY >= y && uiMY < (y + h));
    if (!hovered && (mouseState & SDL_BUTTON_LMASK)) {
        return false;
    }

    return ModeButton(win, surf, font, pal, label, x, y, w, h, false);
}

static bool ContainsNoCase(const std::string& src, const std::string& sub) {
    if (sub.empty()) return true;
    auto lower = [](unsigned char c) { return static_cast<char>(std::tolower(c)); };
    std::string a(src.size(), ' '), b(sub.size(), ' ');
    std::transform(src.begin(), src.end(), a.begin(), lower);
    std::transform(sub.begin(), sub.end(), b.begin(), lower);
    return a.find(b) != std::string::npos;
}

static void DrawBlackLine(SDL_Surface* surface, int x0, int y0, int x1, int y1) {
    if (!surface) return;
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy, e2;

    while (true) {
        if (x0 >= 0 && x0 < surface->w && y0 >= 0 && y0 < surface->h) {
            WritePixel(surface, x0, y0, 0xFF000000);
        }
        if (x0 == x1 && y0 == y1) break;
        e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

static void DrawVertexMarker(SDL_Surface* surface, int x, int y, Uint32 color) {
    for (int dy = -2; dy <= 2; ++dy) {
        for (int dx = -2; dx <= 2; ++dx) {
            int px = x + dx, py = y + dy;
            if (px >= 0 && px < surface->w && py >= 0 && py < surface->h) {
                WritePixel(surface, px, py, color);
            }
        }
    }
}

struct StatBoxes {
    std::string box;
    bool focused;
    std::string Output;
    std::string defaults;
    View *srcView = nullptr;
};

static void TrimTrailingBars(std::vector<StatBoxes>& list) {
    while (!list.empty() && list.back().box == "|") {
        list.pop_back();
    }
}

static void SyncViewToString(View *view, const std::string& val) {
    if (!view) return;
    delete[] static_cast<unsigned char*>(view->ptr);
    if (val.empty()) {
        view->ptr = nullptr;
        view->size = 0;
    } else {
        view->ptr = new unsigned char[val.size()];
        view->size = val.size();
        memcpy(view->ptr, val.data(), val.size());
    }
}

int main(int argc, char* argv[]) {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("SDL Initialization failed: %s", SDL_GetError());
        return -1;
    }

    float globalX = 0.0f, globalY = 0.0f;
    SDL_GetGlobalMouseState(&globalX, &globalY);
    SDL_Point mousePoint = { static_cast<int>(globalX), static_cast<int>(globalY) };
    SDL_DisplayID targetDisplay = SDL_GetDisplayForPoint(&mousePoint);
    int SAFE_MODE = 0;
    const SDL_DisplayMode* displayMode = SDL_GetCurrentDisplayMode(targetDisplay);
    int windowW = 640 * SAFE_MODE + ((1 - SAFE_MODE) * (displayMode ? displayMode->w : 1280));
    int windowH = 480 * SAFE_MODE + ((1 - SAFE_MODE) * (displayMode ? displayMode->h : 720));

    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetStringProperty(props, SDL_PROP_WINDOW_CREATE_TITLE_STRING, "Simulation Sandbox");
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_X_NUMBER, SDL_WINDOWPOS_UNDEFINED_DISPLAY(targetDisplay));
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_Y_NUMBER, SDL_WINDOWPOS_UNDEFINED_DISPLAY(targetDisplay));
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, windowW);
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, windowH);
    if (!SAFE_MODE) SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_FULLSCREEN_BOOLEAN, true);

    SDL_Window* window = SDL_CreateWindowWithProperties(props);
    SDL_DestroyProperties(props);

    if (!window) {
        SDL_Quit();
        return -1;
    }

    SDL_Renderer* renderer = SDL_CreateRenderer(window, NULL);

    SDL_Texture* texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, UI_W, UI_H);
    SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_LINEAR);

    SDL_Surface* screen = SDL_CreateSurface(UI_W, UI_H, SDL_PIXELFORMAT_RGBA32);

    state = new PhysicalCamera[1];
    state[0].name = "Viewport";
    state[0].outputSurface = screen;
    state[0].depthBuffer = new float[UI_W * UI_H];
    state[0].position = glm::vec3(0.0f, 0.0f, 0.0f);

    SDL_Surface* surface = IMG_Load("tri.png");
    if (!surface) {
        SDL_Log("Warning: tri.png failed to load. Defaulting to untextured rendering.");
    }
    meshs.back().ID = 0;

    bool running = true;
    Uint64 lastTime = SDL_GetPerformanceCounter();
    WorldEnvironment env = {
        glm::vec3(0.6, 0.6, 1),
        glm::vec3(25.0, 25.0, 25.0),
        glm::vec3(1.0, 1.0, 1.0),
    };
    meshs[1].ApplyForce({1.5, 1, 0});

    int frame = 0;
    float s = 15.0f;
    float time = 0.0f;
    float T_of = 0.0001f;
    if (!TTF_Init()) {
        SDL_Log("TTF_Init failed: %s", SDL_GetError());
    }

    TTF_Font* font = TTF_OpenFont("ARIAL.ttf", 12);
    if (!font) {
        SDL_Log("Failed to load font: %s", SDL_GetError());
    }

    SlatePalette pal;
    UIToolMode toolMode = UIToolMode::TRANSFORM;

    int paused = 0;
    std::string textureInputText = "tri.png";
    bool isTextureInputFocused = false;

    bool genresExpanded = false;
    bool statsExpanded = false;

    std::string genreSearchQuery = "";
    bool isSearchFocused = false;
    float genreScrollOffset = 0.0f;

    std::string statSearchQuery = "";
    bool isStatSearchFocused = false;
    float statScrollOffset = 0.0f;

    float statPanelExtraW = 0.0f;
    bool isResizingStatPanel = false;
    float statResizeStartMouseX = 0.0f;
    float statResizeStartExtraW = 0.0f;
    bool isDraggingGizmo = false;

    std::vector<StatBoxes> stats = {
        {"mass", 0, "1.0"}, {"speed", 0, "1.0"}, {"power", 0, "40.0"}, {"time", 0, "4.0"}, {"|", 0, "4.0"},
        {"skyR", 0, "0.6"}, {"skyG", 0, "0.6"}, {"skyB", 0, "1.0"}, {"|", 0, "4.0"},
        {"sunR", 0, "1.0"}, {"sunG", 0, "1.0"}, {"sunB", 0, "1.0"}, {"|", 0, "4.0"},
        {"gravityX", 0, "0.0"}, {"gravityY", 0, "-9.81"}, {"gravityZ", 0, "0.0"}, {"|", 0, "4.0"},
        {"substeps", 0, "5"}, {"|", 0, "4.0"},
        {"Stiffness", 0, "10.0"}, {"Damping", 0, "0.3"},
        {"Mesh Stiffness", 0, "0.5"}, {"Mesh Damping", 0, "0.3"}, {"|", 0, "0.1"},
        {"Friction", 0, "0.3"}, {"Restitution", 0, "0.8"}, {"|", 0, "0.1"}, {"Jump Force", 0, "6.0"}, {"|", 0, "0.1"},
        {"Crushing ragdoll", 0, "0.2"}, {"Deadly Speed", 0, "140"}, {"Frequency", 0, "0.3"}, {"|", 0, "0.1"},
        {"Editor Speed", 0, "1"}, {"|", 0, "0.1"}, {"Mountain Texture", 0, "noiseBase.png"}, {"rX", 0, "32"},
        {"rY", 0, "32"}, {"|", 0, "32"}, {"timescale", 0, "1"}, {"|", 0, "32"}, {"strength", 0, "10"},
        {"|", 0, "32"}, {"model", 0, "Untitled.obj"}, {"|", 0, "32"}, {"Flammability", 0, "0.5"}, {"|", 0, "32"},
        {"Modhook", 0, "lib/GenericMod.mod"}
    };
    for (StatBoxes& box : stats) {
        box.defaults = box.Output;
    }
    TrimTrailingBars(stats);
    const size_t INITIAL_STATS_COUNT = stats.size();

    std::deque<ModHandler> modhandler;
    PhysicalCamera* Monitor = NULL;
    float num = 0;
    std::string* activeTextPtr = nullptr;
    int statnum = 0;
    SDL_Surface* noob = IMG_Load("Body.png");
    SDL_Surface* gun = IMG_Load("gun.png");
    SDL_Surface* thrower = IMG_Load("flamethrower.png");
    explosion = IMG_Load("kaboom.png");
    grass = IMG_Load("grass.png");
    pew = IMG_Load("pew.png");
    SDL_Surface* BOMBA = IMG_Load("bomb.png");
    body.push_back(PlayerBody{noob, AABB{{1, 3, 10}, {1.8, 4, 10.2}}, glm::vec3(0, 0, 0)});
    body.back().ID = 1;
    body.back().speed = atof(stats[1].Output.c_str());
    body.back().jumpForce = atof(stats[27].Output.c_str());
    body.back().mplrad = atof(stats[29].Output.c_str());
    body.back().deadly_radius = atof(stats[30].Output.c_str());
    float speed = 1;
    int ROPING = 0;

    bool constraintModeActive = false;
    std::vector<SelectedVertex> constraintSelection;
    int lockedFirstMeshIdx = -1;
    int lockedSecondMeshIdx = -1;

    float rightDragAccumulator = 0.0f;
    bool wasRightMouseDownLastFrame = false;
    int FUSION_MODE = 0;
    float fscale = 1.0f;

    for (PhysicalMesh& m : meshs) {
        for (PhysicalVertex& v : m.vertices) v.flammability = 0.1;
        for (PhysicalVertex& v : m.InitialVertices) v.flammability = 0.1;
        m.ID = 2;
    }
    meshs = {meshs[2]};
    while (running) {
        RENDER_W = state[statnum].outputSurface->w;
        RENDER_H = state[statnum].outputSurface->h;
        for (StatBoxes& stat : stats) {
            if (stat.srcView && !stat.focused) {
                SyncViewToString(stat.srcView, stat.Output);
            }
        }

        if (meshs.size() + body.size() != k1 + k2) {
            if (meshs.size() > k1) { sID++; meshs.back().ID = sID; }
            if (body.size() > k2) { sID++; body.back().ID = sID; }
        }
        k1 = meshs.size();
        k2 = body.size();

        Uint64 currentTime = SDL_GetPerformanceCounter();
        deltaTime = static_cast<float>(currentTime - lastTime) / static_cast<float>(SDL_GetPerformanceFrequency());
        lastTime = currentTime;
        float uPhyDT = deltaTime;
        deltaTime *= fscale;
        if (paused) {
            fscale = glm::mix(fscale, float(atof(stats[39].Output.c_str())), 0.1f);
        }
        deltaTime = std::min(deltaTime, 0.1f);
        deltaTime = (deltaTime) * (paused) * speed;
        frame++;
        time += uPhyDT;
        if (frame < 10) continue;

        SDL_Event event;
        float mX = 0.0f, mY = 0.0f;
        Uint32 mouseFlags = SDL_GetMouseState(&mX, &mY);
        bool leftMouseDown = (mouseFlags & SDL_BUTTON_LMASK) != 0;
        bool rightMouseDown = (mouseFlags & SDL_BUTTON_MMASK) != 0;
        int r = (mouseFlags & SDL_BUTTON_RMASK) ? 1 : 0;

        if (!rightMouseDown) {
            wasRightMouseDownLastFrame = false;
            rightDragAccumulator = 0.0f;
        }

        int HI = 0;
        for (auto& bodi : body) {
            if (bodi.suppliedInputs.unit == Input::HARDWARE) {
                HI = 1;
                state[statnum].position = bodi.GetCenter() + glm::vec3(0.0f, 0.5f, 0.0f);
                bodi.rotation.y = state[statnum].rotation.y;
                bodi.suppliedInputs.rotation_move = state[statnum].rotation;
                break;
            }
        }

        for (PhysicalMesh& m : meshs) m.OL = 0;
        if (activeSelection.type == SELECT_MESH && activeSelection.index >= 0 && activeSelection.index < (int)meshs.size()) {
            meshs[activeSelection.index].OL = 1;
        }
        num *= 0.6f;

        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_MOUSE_BUTTON_UP && event.button.button == SDL_BUTTON_LEFT) {
                isDraggingGizmo = false;
                activeAxis = -1;
            }

            if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT) {
                int winW = windowW, winH = windowH;
                if (window) SDL_GetWindowSize(window, &winW, &winH);

                // Treat gizmos and selection as operating in a 960 x 640 screen space
                float uiMouseX = (winW > 0) ? (mX * static_cast<float>(UI_W) / static_cast<float>(winW)) : mX;
                float uiMouseY = (winH > 0) ? (mY * static_cast<float>(UI_H) / static_cast<float>(winH)) : mY;

                int hitAxis = -1;
                if (activeSelection.type != SELECT_NONE) {
                    glm::vec3 center(0.0f);
                    bool validTarget = false;
                    if (activeSelection.type == SELECT_MESH && activeSelection.index >= 0 && activeSelection.index < (int)meshs.size()) {
                        center = GetMeshCenter(meshs[activeSelection.index]);
                        validTarget = true;
                    } else if (activeSelection.type == SELECT_BODY && activeSelection.index >= 0 && activeSelection.index < (int)body.size()) {
                        center = body[activeSelection.index].GetCenter();
                        validTarget = true;
                    }

                    if (validTarget) {
                        int prevW = RENDER_W, prevH = RENDER_H;
                        RENDER_W = UI_W;
                        RENDER_H = UI_H;

                        glm::vec2 x2D = ProjectWorldToScreen(state[statnum], center + glm::vec3(1, 0, 0));
                        glm::vec2 y2D = ProjectWorldToScreen(state[statnum], center + glm::vec3(0, 1, 0));
                        glm::vec2 z2D = ProjectWorldToScreen(state[statnum], center + glm::vec3(0, 0, 1));

                        RENDER_W = prevW;
                        RENDER_H = prevH;

                        glm::vec2 mouseScreenPos(uiMouseX, uiMouseY);

                        float dX = (x2D.x >= 0) ? glm::distance(mouseScreenPos, x2D) : FLT_MAX;
                        float dY = (y2D.x >= 0) ? glm::distance(mouseScreenPos, y2D) : FLT_MAX;
                        float dZ = (z2D.x >= 0) ? glm::distance(mouseScreenPos, z2D) : FLT_MAX;

                        const float gizmoHitRadius = 16.0f;
                        float bestGizmoDist = gizmoHitRadius;
                        if (dX < bestGizmoDist) { bestGizmoDist = dX; hitAxis = 0; }
                        if (dY < bestGizmoDist) { bestGizmoDist = dY; hitAxis = 1; }
                        if (dZ < bestGizmoDist) { bestGizmoDist = dZ; hitAxis = 2; }
                    }
                }

                if (hitAxis != -1) {
                    activeAxis = hitAxis;
                    isDraggingGizmo = true;
                    num += 2.0f;
                } else {
                    activeAxis = -1;
                    isDraggingGizmo = false;

                    if (uiMouseY > 44 && uiMouseY < UI_H - 90) {
                        int prevW = RENDER_W, prevH = RENDER_H;
                        RENDER_W = UI_W;
                        RENDER_H = UI_H;

                        float bestDist = 15.0f;
                        int clickedMesh = -1;
                        int clickedVert = -1;

                        for (size_t mIdx = 0; mIdx < meshs.size(); ++mIdx) {
                            if (constraintModeActive && lockedFirstMeshIdx != -1 && lockedSecondMeshIdx != -1) {
                                if (static_cast<int>(mIdx) != lockedFirstMeshIdx && static_cast<int>(mIdx) != lockedSecondMeshIdx) {
                                    continue;
                                }
                            }

                            for (size_t vIdx = 0; vIdx < meshs[mIdx].vertices.size(); ++vIdx) {
                                glm::vec2 p2D = ProjectWorldToScreen(state[statnum], meshs[mIdx].vertices[vIdx].position);
                                if (p2D.x >= 0) {
                                    float d = glm::distance(glm::vec2(uiMouseX, uiMouseY), p2D);
                                    if (d < bestDist) {
                                        bestDist = d;
                                        clickedMesh = static_cast<int>(mIdx);
                                        clickedVert = static_cast<int>(vIdx);
                                    }
                                }
                            }
                        }

                        if (clickedMesh != -1 && clickedVert != -1) {
                            activeSelection.type = SELECT_MESH;
                            activeSelection.index = clickedMesh;

                            if (constraintModeActive) {
                                if (lockedFirstMeshIdx == -1) {
                                    lockedFirstMeshIdx = clickedMesh;
                                } else if (lockedSecondMeshIdx == -1 && clickedMesh != lockedFirstMeshIdx) {
                                    lockedSecondMeshIdx = clickedMesh;
                                }
                                auto it = std::find_if(constraintSelection.begin(), constraintSelection.end(), [&](const SelectedVertex& sv) {
                                    return sv.meshIndex == clickedMesh && sv.vertexIndex == clickedVert;
                                });
                                if (it != constraintSelection.end()) {
                                    constraintSelection.erase(it);
                                } else {
                                    constraintSelection.push_back({ clickedMesh, clickedVert });
                                }
                            }
                        }

                        RENDER_W = prevW;
                        RENDER_H = prevH;
                    }
                }
            }

            if (event.type == SDL_EVENT_MOUSE_WHEEL) {
                int winW = windowW, winH = windowH;
                if (window) SDL_GetWindowSize(window, &winW, &winH);
                float wheelUiX = (winW > 0) ? (mX * static_cast<float>(UI_W) / static_cast<float>(winW)) : mX;

                if (genresExpanded && wheelUiX < 232.0f) {
                    genreScrollOffset += event.wheel.y * 22.0f;
                    if (genreScrollOffset > 0.0f) genreScrollOffset = 0.0f;
                }
                int curStatW = static_cast<int>(224.0f + statPanelExtraW);
                int curStatX = UI_W - curStatW - 8;
                if (statsExpanded && wheelUiX >= curStatX && wheelUiX < (curStatX + curStatW)) {
                    statScrollOffset += event.wheel.y * 22.0f;
                    if (statScrollOffset > 0.0f) statScrollOffset = 0.0f;
                }
            }

            if (activeTextPtr != nullptr) {
                if (event.type == SDL_EVENT_TEXT_INPUT) {
                    *activeTextPtr += event.text.text;
                } else if (event.type == SDL_EVENT_KEY_DOWN) {
                    if (event.key.key == SDLK_BACKSPACE && !activeTextPtr->empty()) {
                        activeTextPtr->pop_back();
                    } else if (event.key.key == SDLK_RETURN || event.key.key == SDLK_KP_ENTER) {
                        isTextureInputFocused = false;
                        isSearchFocused = false;
                        isStatSearchFocused = false;
                        activeTextPtr = nullptr;
                        for (StatBoxes& stat : stats) stat.focused = 0;
                        for (Request& req : R_requests) {
                            if (req.requestType == req.TINPUT) req.feedback = 0;
                        }
                        SDL_StopTextInput(window);
                    }
                }
            } else if ((event.type == SDL_EVENT_MOUSE_MOTION) && r) {
                state[statnum].rotation.x += event.motion.yrel * s * uPhyDT;
                state[statnum].rotation.y += event.motion.xrel * s * uPhyDT;
            } else if (event.type == SDL_EVENT_MOUSE_MOTION) {
                if (leftMouseDown && activeSelection.type != SELECT_NONE && activeAxis != -1) {
                    rightDragAccumulator = 0.0f;
                    wasRightMouseDownLastFrame = false;

                    glm::vec3 axisDir(0.0f);
                    if (activeAxis == 0) axisDir = glm::vec3(1, 0, 0);
                    else if (activeAxis == 1) axisDir = glm::vec3(0, 1, 0);
                    else if (activeAxis == 2) axisDir = glm::vec3(0, 0, 1);

                    if (activeSelection.type == SELECT_MESH && activeSelection.index >= 0 && activeSelection.index < (int)meshs.size()) {
                        PhysicalMesh& targetMesh = meshs[activeSelection.index];
                        if (currentGizmoMode == GIZMO_TRANSLATE) {
                            TranslateMesh(targetMesh, axisDir * (event.motion.xrel * 0.01f));
                        } else if (currentGizmoMode == GIZMO_SCALE) {
                            glm::vec3 scaleFactors(1.0f);
                            float factor = 1.0f + (event.motion.xrel * 0.02f);
                            if (factor > 0.01f) {
                                if (activeAxis == 0) scaleFactors.x = factor;
                                else if (activeAxis == 1) scaleFactors.y = factor;
                                else if (activeAxis == 2) scaleFactors.z = factor;
                                ScaleMesh(targetMesh, scaleFactors);
                            }
                        } else if (currentGizmoMode == GIZMO_ROTATE) {
                            glm::vec3 rotDelta(0.0f);
                            if (activeAxis == 0) rotDelta.x = event.motion.xrel * 0.5f;
                            else if (activeAxis == 1) rotDelta.y = event.motion.xrel * 0.5f;
                            else if (activeAxis == 2) rotDelta.z = event.motion.xrel * 0.5f;
                            RotateMesh(targetMesh, rotDelta);
                        }
                    } else if (activeSelection.type == SELECT_BODY && activeSelection.index >= 0 && activeSelection.index < (int)body.size()) {
                        PlayerBody& targetBody = body[activeSelection.index];
                        if (currentGizmoMode == GIZMO_TRANSLATE) {
                            targetBody.Translate(axisDir * (event.motion.xrel * 0.01f));
                            targetBody.velocity += axisDir * (event.motion.xrel * 0.01f);
                        } else if (currentGizmoMode == GIZMO_SCALE) {
                            glm::vec3 scaleFactors(1.0f);
                            float factor = 1.0f + (event.motion.xrel * 0.02f);
                            if (factor > 0.01f) {
                                if (activeAxis == 0) scaleFactors.x = factor;
                                else if (activeAxis == 1) scaleFactors.y = factor;
                                else if (activeAxis == 2) scaleFactors.z = factor;
                                targetBody.Scale(scaleFactors);
                            }
                        } else if (currentGizmoMode == GIZMO_ROTATE) {
                            glm::vec3 rotDelta(0.0f);
                            if (activeAxis == 0) rotDelta.x = event.motion.xrel * 0.5f;
                            else if (activeAxis == 1) rotDelta.y = event.motion.xrel * 0.5f;
                            else if (activeAxis == 2) rotDelta.z = event.motion.xrel * 0.5f;
                            targetBody.angularVelocity += rotDelta;
                            targetBody.Rotate(rotDelta);
                        }
                    }
                } else if (rightMouseDown && activeSelection.type != SELECT_NONE && activeAxis != -1) {
                    if (!wasRightMouseDownLastFrame) {
                        rightDragAccumulator = 0.0f;
                        wasRightMouseDownLastFrame = true;
                    }

                    glm::vec3 axisDir(0.0f);
                    if (activeAxis == 0) axisDir = glm::vec3(1, 0, 0);
                    else if (activeAxis == 1) axisDir = glm::vec3(0, 1, 0);
                    else if (activeAxis == 2) axisDir = glm::vec3(0, 0, 1);

                    if (activeSelection.type == SELECT_MESH && activeSelection.index >= 0 && activeSelection.index < (int)meshs.size()) {
                        PhysicalMesh& targetMesh = meshs[activeSelection.index];
                        if (currentGizmoMode == GIZMO_TRANSLATE) {
                            rightDragAccumulator += event.motion.xrel * 0.01f;
                            const float STEP = 0.5f;
                            while (std::abs(rightDragAccumulator) >= STEP) {
                                float stepVal = (rightDragAccumulator > 0.0f) ? STEP : -STEP;
                                TranslateMesh(targetMesh, axisDir * stepVal);
                                rightDragAccumulator -= stepVal;
                            }
                        } else if (currentGizmoMode == GIZMO_SCALE) {
                            rightDragAccumulator += event.motion.xrel * 0.02f;
                            const float STEP = 1.0f;
                            while (std::abs(rightDragAccumulator) >= STEP) {
                                float stepVal = (rightDragAccumulator > 0.0f) ? STEP : -STEP;
                                glm::vec3 scaleFactors(1.0f);
                                float factor = 1.0f + stepVal;
                                if (factor > 0.01f) {
                                    if (activeAxis == 0) scaleFactors.x = factor;
                                    else if (activeAxis == 1) scaleFactors.y = factor;
                                    else if (activeAxis == 2) scaleFactors.z = factor;
                                    ScaleMesh(targetMesh, scaleFactors);
                                }
                                rightDragAccumulator -= stepVal;
                            }
                        } else if (currentGizmoMode == GIZMO_ROTATE) {
                            rightDragAccumulator += event.motion.xrel * 0.5f;
                            const float STEP_DEG = 15.0f;
                            while (std::abs(rightDragAccumulator) >= STEP_DEG) {
                                float stepVal = (rightDragAccumulator > 0.0f) ? STEP_DEG : -STEP_DEG;
                                glm::vec3 rotDelta(0.0f);
                                if (activeAxis == 0) rotDelta.x = stepVal;
                                else if (activeAxis == 1) rotDelta.y = stepVal;
                                else if (activeAxis == 2) rotDelta.z = stepVal;
                                RotateMesh(targetMesh, rotDelta);
                                rightDragAccumulator -= stepVal;
                            }
                        }
                    } else if (activeSelection.type == SELECT_BODY && activeSelection.index >= 0 && activeSelection.index < (int)body.size()) {
                        PlayerBody& targetBody = body[activeSelection.index];
                        if (currentGizmoMode == GIZMO_TRANSLATE) {
                            rightDragAccumulator += event.motion.xrel * 0.01f;
                            const float STEP = 1.0f;
                            while (std::abs(rightDragAccumulator) >= STEP) {
                                float stepVal = (rightDragAccumulator > 0.0f) ? STEP : -STEP;
                                targetBody.Translate(axisDir * stepVal);
                                targetBody.velocity += axisDir * stepVal;
                                rightDragAccumulator -= stepVal;
                            }
                        } else if (currentGizmoMode == GIZMO_SCALE) {
                            rightDragAccumulator += event.motion.xrel * 0.02f;
                            const float STEP = 1.0f;
                            while (std::abs(rightDragAccumulator) >= STEP) {
                                float stepVal = (rightDragAccumulator > 0.0f) ? STEP : -STEP;
                                glm::vec3 scaleFactors(1.0f);
                                float factor = 1.0f + stepVal;
                                if (factor > 0.01f) {
                                    if (activeAxis == 0) scaleFactors.x = factor;
                                    else if (activeAxis == 1) scaleFactors.y = factor;
                                    else if (activeAxis == 2) scaleFactors.z = factor;
                                    targetBody.Scale(scaleFactors);
                                }
                                rightDragAccumulator -= stepVal;
                            }
                        } else if (currentGizmoMode == GIZMO_ROTATE) {
                            rightDragAccumulator += event.motion.xrel * 0.5f;
                            const float STEP_DEG = 15.0f;
                            while (std::abs(rightDragAccumulator) >= STEP_DEG) {
                                float stepVal = (rightDragAccumulator > 0.0f) ? STEP_DEG : -STEP_DEG;
                                glm::vec3 rotDelta(0.0f);
                                if (activeAxis == 0) rotDelta.x = stepVal;
                                else if (activeAxis == 1) rotDelta.y = stepVal;
                                else if (activeAxis == 2) rotDelta.z = stepVal;
                                targetBody.angularVelocity += rotDelta;
                                targetBody.Rotate(rotDelta);
                                rightDragAccumulator -= stepVal;
                            }
                        }
                    }
                } else if (leftMouseDown && !isDraggingGizmo && activeAxis == -1 && !isResizingStatPanel) {
                    int winW = windowW, winH = windowH;
                    if (window) SDL_GetWindowSize(window, &winW, &winH);
                    float uiMouseX = (winW > 0) ? (mX * static_cast<float>(UI_W) / static_cast<float>(winW)) : mX;
                    float uiMouseY = (winH > 0) ? (mY * static_cast<float>(UI_H) / static_cast<float>(winH)) : mY;

                    if (uiMouseY > 44 && uiMouseY < UI_H - 90) {
                        int prevW = RENDER_W, prevH = RENDER_H;
                        RENDER_W = UI_W;
                        RENDER_H = UI_H;

                        Ray ray = GetCameraRay(state[statnum], uiMouseX, uiMouseY, UI_W, UI_H);
                        float closestT = FLT_MAX;
                        SelectedTarget newSelection;

                        for (size_t i = 0; i < meshs.size(); ++i) {
                            float hitT = 0.0f;
                            if (RaycastMesh(ray, meshs[i], hitT)) {
                                if (hitT < closestT) {
                                    closestT = hitT;
                                    newSelection.type = SELECT_MESH;
                                    newSelection.index = static_cast<int>(i);
                                }
                            }
                        }

                        for (size_t i = 0; i < body.size(); ++i) {
                            if (body[i].position.IntersectsSegment(ray.origin, ray.origin + ray.dir * 1000.0f)) {
                                float hitT = glm::distance(ray.origin, body[i].GetCenter());
                                if (hitT < closestT) {
                                    closestT = hitT;
                                    newSelection.type = SELECT_BODY;
                                    newSelection.index = static_cast<int>(i);
                                }
                            }
                        }

                        if (newSelection.type != SELECT_NONE) {
                            activeSelection = newSelection;
                        }

                        RENDER_W = prevW;
                        RENDER_H = prevH;
                    }
                }
            }

            if (event.type == SDL_EVENT_QUIT || (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE)) {
                running = false;
            }
        }

        if (fmod(time, T_of) > fmod(time + uPhyDT, T_of) || T_of < 0.02f) {
            CameraFill(state[statnum], env);
        }

        if (atoi(stats[17].Output.c_str()) > 1000) stats[17].Output = "1000";
        int subSteps = std::max(1, atoi(stats[17].Output.c_str()));
        float subDt = deltaTime / static_cast<float>(subSteps);

        float pitchRad = glm::radians(0.0f);
        float yawRad = glm::radians(state[statnum].rotation.y);

        glm::vec3 forward;
        forward.x = sinf(yawRad) * cosf(pitchRad);
        forward.y = -sinf(pitchRad);
        forward.z = cosf(yawRad) * cosf(pitchRad);
        forward = glm::normalize(forward);

        glm::vec3 right = -glm::normalize(glm::cross(forward, glm::vec3(0.0f, 1.0f, 0.0f)));
        glm::vec3 up = glm::vec3(0.0f, 1.0f, 0.0f);

        const bool* keys = SDL_GetKeyboardState(NULL);
        float speed = 5.0f * uPhyDT * atof(stats[33].Output.c_str());

        if (activeTextPtr == nullptr && !HI) {
            if (keys[SDL_SCANCODE_W]) state[statnum].position += forward * speed;
            if (keys[SDL_SCANCODE_S]) state[statnum].position -= forward * speed;
            if (keys[SDL_SCANCODE_D]) state[statnum].position += right * speed;
            if (keys[SDL_SCANCODE_A]) state[statnum].position -= right * speed;
            if (keys[SDL_SCANCODE_SPACE]) state[statnum].position += up * speed;
            if (keys[SDL_SCANCODE_LSHIFT]) state[statnum].position -= up * speed;
        }

        for (int step = 0; step < subSteps; ++step) {
            for (PhysicalMesh& meshItem : meshs) {
                meshItem.Update(subDt, 4, meshs);
            }
        }

        for (PhysicalMesh& meshItem : meshs) {
            for (const auto& tri : meshItem.triangles) {
                RenderTriangle(
                    state[statnum], env,
                    meshItem.vertices[tri.v0],
                    meshItem.vertices[tri.v1],
                    meshItem.vertices[tri.v2],
                    meshItem.OL
                );
            }
        }

        for (auto& a : modhandler) {
            a.update(window);
        }

        std::vector<FireRequests> requests;
        for (size_t i = 0; i < body.size(); ) {
            body[i].suppliedInputs.run();
            body[i].Draw(state[statnum], env, state[statnum].outputSurface);

            auto convertedMesh = body[i].Update(deltaTime, meshs, body, requests);

            if (convertedMesh.has_value()) {
                meshs.push_back(convertedMesh.value()[0]);

                for (size_t j = 1; j < convertedMesh.value().size(); ++j) {
                    PhysicalMesh item = std::move(convertedMesh.value()[j]);
                    item.br = 1;
                    for (PhysicalVertex& v : item.vertices) {
                        v.prevPosition = v.position;
                        v.velocity = glm::vec3(0, 0, 0);
                    }
                    item.RecalculateBounds();
                    meshs.push_back(std::move(item));
                }

                if (activeSelection.type == SELECT_BODY && activeSelection.index == static_cast<int>(i)) {
                    activeSelection.Clear();
                }

                body.erase(body.begin() + i);
            } else {
                ++i;
            }
        }

        std::vector<Fire> toadd;
        for (auto& k : requests) {
            toadd.push_back(Fire{k.position, k.velocity});
        }
        const float renderThreshold = 0.01f;
        const float renderThresholdSq = renderThreshold * renderThreshold;

        for (auto it = fires.begin(); it != fires.end(); ) {
            if (it->doubleme == 1 || it->doubleme == 2) {
                toadd.push_back(Fire{
                    glm::vec3(
                        it->position.x + SDL_randf() * 0.5f - 0.25f,
                        it->OGpos.y,
                        it->position.z + SDL_randf() * 0.5f - 0.25f
                    ),
                    glm::vec3(
                        SDL_randf() * 4.0f - 2.0f,
                        SDL_randf() * 2.0f - 1.0f,
                        SDL_randf() * 4.0f - 2.0f
                    )
                });

                it->doubleme++;
            }

            it->Update(deltaTime, meshs, body);

            if (!it->active) {
                it = fires.erase(it);
                continue;
            }

            bool shouldDraw = true;

            for (auto jt = fires.begin(); jt != it; ++jt) {
                if (!jt->active)
                    continue;

                glm::vec3 diff = it->position - jt->position;

                if (glm::dot(diff, diff) < renderThresholdSq) {
                    shouldDraw = false;
                    break;
                }
            }

            if (shouldDraw)
                it->Draw(state[statnum], env);

            ++it;
        }
        fires.insert(fires.end(), toadd.begin(), toadd.end());

        if (constraintModeActive) {
            lockedFirstMeshIdx = -1;
            lockedSecondMeshIdx = -1;
            for (const auto& sel : constraintSelection) {
                if (lockedFirstMeshIdx == -1) {
                    lockedFirstMeshIdx = sel.meshIndex;
                } else if (lockedSecondMeshIdx == -1 && sel.meshIndex != lockedFirstMeshIdx) {
                    lockedSecondMeshIdx = sel.meshIndex;
                }
            }

            for (size_t mIdx = 0; mIdx < meshs.size(); ++mIdx) {
                bool isSelectable = true;
                if (lockedFirstMeshIdx != -1 && lockedSecondMeshIdx != -1) {
                    if (static_cast<int>(mIdx) != lockedFirstMeshIdx && static_cast<int>(mIdx) != lockedSecondMeshIdx) {
                        isSelectable = false;
                    }
                }
                Uint32 vertColor = isSelectable ? 0x00FF00FF : 0x555555FF;

                for (size_t vIdx = 0; vIdx < meshs[mIdx].vertices.size(); ++vIdx) {
                    bool isSelected = std::any_of(constraintSelection.begin(), constraintSelection.end(), [&](const SelectedVertex& sv) {
                        return sv.meshIndex == static_cast<int>(mIdx) && sv.vertexIndex == static_cast<int>(vIdx);
                    });
                    if (!isSelected) {
                        glm::vec2 p2D = ProjectWorldToScreen(state[statnum], meshs[mIdx].vertices[vIdx].position);
                        if (p2D.x >= 0) {
                            DrawVertexMarker(state[statnum].outputSurface, static_cast<int>(p2D.x), static_cast<int>(p2D.y), vertColor);
                        }
                    }
                }
            }

            for (size_t mIdx = 0; mIdx < meshs.size(); ++mIdx) {
                for (size_t vIdx = 0; vIdx < meshs[mIdx].vertices.size(); ++vIdx) {
                    bool isSelected = std::any_of(constraintSelection.begin(), constraintSelection.end(), [&](const SelectedVertex& sv) {
                        return sv.meshIndex == static_cast<int>(mIdx) && sv.vertexIndex == static_cast<int>(vIdx);
                    });
                    if (isSelected) {
                        glm::vec2 p2D = ProjectWorldToScreen(state[statnum], meshs[mIdx].vertices[vIdx].position);
                        if (p2D.x >= 0) {
                            DrawVertexMarker(state[statnum].outputSurface, static_cast<int>(p2D.x), static_cast<int>(p2D.y), 0xFF0000FF);
                        }
                    }
                }
            }
        }

        for (PhysicalMesh& meshItem : meshs) {
            if (meshItem.time < 0.f && (meshItem.FLAGS & BOMB)) {
                glm::vec3 centerP = (meshItem.boundingBox.minP + meshItem.boundingBox.maxP) * 0.5f;
                if (meshItem.time > -deltaTime) {
                    for (int z = 0; z < (SDL_clamp(meshItem.power * 30 - 10, 0, 1000)); z++) {
                        glm::vec2 xY = glm::normalize(glm::vec2(SDL_randf() * 1 - 0.5, SDL_randf() * 1 - 0.5)) * SDL_randf()/1.f;
                        fires.push_back(Fire{
                            centerP + glm::vec3(0, -(meshItem.boundingBox.maxP - meshItem.boundingBox.minP).y, 0) + (meshItem.boundingBox.maxP - meshItem.boundingBox.minP) * glm::length(xY) * 1.0f + glm::vec3(0, 0.0, 0),
                            
                            {xY.x * meshItem.power / 5, 0, xY.y * meshItem.power / 5}
                        });
                    }
                }
                centerP.y = meshItem.boundingBox.minP.y;
                if (centerP.z <= 0.1f) continue;

                int frameIndex = 0 - static_cast<int>(meshItem.time * 60.0f);
                int frameX = frameIndex % 7;
                int frameY = (frameIndex / 7) ;

                SDL_Surface* outSurf = state[statnum].outputSurface;
                int tileW = explosion->w / 7;
                int tileH = explosion->h / 6;

                SDL_Rect rect = { frameX * tileW, frameY * tileH, tileW, tileH };
                float scale = 40.0f / (glm::distance(centerP, state[statnum].position)) * meshItem.power;
                glm::vec2 P = ProjectWorldToScreen(state[statnum], centerP);

                SDL_Rect brect = {
                    static_cast<int>(P.x - scale * 0.5f),
                    static_cast<int>(P.y - scale * 0.5f - scale / 2),
                    static_cast<int>(scale),
                    static_cast<int>(scale)
                };
                if (scale > 640) scale = 640;
                SDL_BlitSurfaceScaled(explosion, &rect, outSurf, &brect, SDL_SCALEMODE_LINEAR);
                for (auto& v: meshItem.constraints) {
                    v.restLength *= glm::pow(0.9, deltaTime * 60);
                }
                if (meshItem.time < 0 - 42 / 60.f) meshItem.br = 0;
            }
        }

        for (size_t i = 0; i < ropePairs.size(); ) {
            auto& rope = ropePairs[i];
            if (rope.ids.first == -1 || rope.ids.second == -1) {
                i++;
                continue;
            }

            glm::vec3 posA(0.0f), posB(0.0f);
            glm::vec3 velA(0.0f), velB(0.0f);
            PhysicalMesh* meshA = nullptr; PhysicalMesh* meshB = nullptr;
            PlayerBody* bodyA = nullptr;   PlayerBody* bodyB = nullptr;

            for (auto& m : meshs) {
                if (m.ID == rope.ids.first)  { posA = GetMeshCenter(m); meshA = &m; }
                if (m.ID == rope.ids.second) { posB = GetMeshCenter(m); meshB = &m; }
            }
            for (auto& b : body) {
                if (b.ID == rope.ids.first)  { posA = b.GetCenter(); velA = b.velocity; bodyA = &b; }
                if (b.ID == rope.ids.second) { posB = b.GetCenter(); velB = b.velocity; bodyB = &b; }
            }

            if ((!meshA && !bodyA) || (!meshB && !bodyB)) {
                ropePairs.erase(ropePairs.begin() + i);
                continue;
            }

            glm::vec3 delta = posB - posA;
            float currentLength = glm::length(delta);

            if (currentLength > 0.0001f) {
                glm::vec3 dir = delta / currentLength;
                float stretch = currentLength - rope.restLength;

                if (stretch > 0.0f) {
                    glm::vec3 relVel = velB - velA;
                    float dampingForce = glm::dot(relVel, dir) * rope.damping;
                    glm::vec3 springForce = dir * (rope.stiffness * stretch + dampingForce);

                    if (meshA) meshA->ApplyForce(springForce);
                    if (bodyA) bodyA->velocity += (springForce) * uPhyDT;

                    if (meshB) meshB->ApplyForce(-springForce);
                    if (bodyB) bodyB->velocity -= (springForce) * uPhyDT;
                }
            }
            glm::vec4 Ap = getViewMatrix(state[statnum], posA) * glm::vec4(posA, 1.0);
            glm::vec4 Bp = getViewMatrix(state[statnum], posB) * glm::vec4(posB, 1.0);
            glm::vec2 pA = ProjectViewToScreen(state[statnum], Ap);
            glm::vec2 pB = ProjectViewToScreen(state[statnum], Bp);

            if (pA.x >= 0 && pB.x >= 0) {
                DrawBlackLine(state[statnum].outputSurface, static_cast<int>(pA.x), static_cast<int>(pA.y), static_cast<int>(pB.x), static_cast<int>(pB.y));
            }
            i++;
        }

        auto erae = std::remove_if(meshs.begin(), meshs.end(), [](PhysicalMesh& mesh) { return !mesh.br; });
        meshs.erase(erae, meshs.end());

        if (Monitor) {
            SDL_Surface* viewingSurface = Monitor->outputSurface;
            IMG_Save(viewingSurface, (Monitor->name + "_rendered.png").c_str());
            SDL_Surface* stagingBuffer = SDL_DuplicateSurface(viewingSurface);
            for (size_t n = 0; n < (size_t)(viewingSurface->w * viewingSurface->h); n++) {
                Uint8 val = (Uint8)std::clamp(Monitor->depthBuffer[n] * 10.0f, 0.0f, 255.0f);
                Uint32 p = (0xFF << 24) | (val << 16) | (val << 8) | val;
                WritePixel(stagingBuffer, n % viewingSurface->w, n / viewingSurface->w, p);
            }
            IMG_Save(stagingBuffer, (Monitor->name + "_depth.png").c_str());
            Monitor = NULL;
        }

        // Resolve `shown` to 960x640 (scaling smaller/larger camera surfaces so they look low-res)
        SDL_Surface* shown = state[statnum].outputSurface;
        static SDL_Surface* scaled = nullptr;
        if (shown->w != UI_W || shown->h != UI_H) {
            if (!scaled || scaled->w != UI_W || scaled->h != UI_H || scaled->format != state[0].outputSurface->format) {
                if (scaled) SDL_DestroySurface(scaled);
                scaled = SDL_CreateSurface(UI_W, UI_H, state[0].outputSurface->format);
            }
            SDL_BlendMode oldMode = SDL_BLENDMODE_NONE;
            SDL_GetSurfaceBlendMode(shown, &oldMode);
            SDL_SetSurfaceBlendMode(shown, SDL_BLENDMODE_NONE);
            SDL_Rect dstFull = { 0, 0, UI_W, UI_H };
            SDL_BlitSurfaceScaled(shown, NULL, scaled, &dstFull, SDL_SCALEMODE_LINEAR);
            SDL_SetSurfaceBlendMode(shown, oldMode);
            shown = scaled;
        }

        Begin();
        activeTextPtr = NULL;

        SDL_Surface* uiSurf = shown;
        const int surfW = uiSurf->w;
        const int surfH = uiSurf->h;

        SDL_Rect topBar = { 0, 0, surfW, 38 };
        SDL_FillSurfaceRect(uiSurf, &topBar, pal.barBg);
        DrawRectBorder(uiSurf, 0, 0, surfW, 38, pal.border, 1);

        int topX = 8;
        if (ModeButton(window, uiSurf, font, pal, "View", topX, 4, 68, 30, toolMode == UIToolMode::VIEW)) toolMode = UIToolMode::VIEW;
        topX += 74;
        if (ModeButton(window, uiSurf, font, pal, "Transform", topX, 4, 88, 30, toolMode == UIToolMode::TRANSFORM)) toolMode = UIToolMode::TRANSFORM;
        topX += 94;
        if (ModeButton(window, uiSurf, font, pal, "Link", topX, 4, 68, 30, toolMode == UIToolMode::LINK)) toolMode = UIToolMode::LINK;
        topX += 74;
        if (ModeButton(window, uiSurf, font, pal, "World", topX, 4, 74, 30, toolMode == UIToolMode::WORLD)) toolMode = UIToolMode::WORLD;
        topX += 86;

        std::string statusText = !paused ? "PAUSED" : "LIVE";
        if (activeSelection.type == SELECT_MESH) statusText += "  |  Mesh #" + std::to_string(activeSelection.index);
        else if (activeSelection.type == SELECT_BODY) statusText += "  |  Body #" + std::to_string(activeSelection.index);
        DrawTextSimple(uiSurf, font, statusText, topX, 12, !paused ? pal.textAccent : pal.textDim);

        if (activeSelection.type != SELECT_NONE) {
            glm::vec3 center(0.0f);
            if (activeSelection.type == SELECT_MESH && activeSelection.index >= 0 && activeSelection.index < (int)meshs.size()) {
                center = GetMeshCenter(meshs[activeSelection.index]);
            } else if (activeSelection.type == SELECT_BODY && activeSelection.index >= 0 && activeSelection.index < (int)body.size()) {
                center = body[activeSelection.index].GetCenter();
            }

            int prevW = RENDER_W, prevH = RENDER_H;
            RENDER_W = UI_W;
            RENDER_H = UI_H;
            RenderGizmo(state[statnum], center, currentGizmoMode, uiSurf);
            RENDER_W = prevW;
            RENDER_H = prevH;
        }

        SDL_Rect botBar = { 0, surfH - 44, surfW, 44 };
        SDL_FillSurfaceRect(uiSurf, &botBar, pal.barBg);
        DrawRectBorder(uiSurf, 0, surfH - 44, surfW, 44, pal.border, 1);

        int bx = 10;
        const int by = surfH - 38;
        const int bh = 32;

        if (toolMode == UIToolMode::VIEW) {
            if (ModeButton(window, uiSurf, font, pal, !paused ? "Resume" : "Pause", bx, by, 76, bh, paused != 0)) {
                paused = !paused;
            }
            bx += 82;
            if (ModeButton(window, uiSurf, font, pal, "ScreenShot", bx, by, 92, bh, false)) {
                Monitor = state + statnum;
            }
            bx += 98;
            for (int i = 0; i < StateC; i++) {
                std::string label = "Cam: " + state[i].name;
                if (ModeButton(window, uiSurf, font, pal, label.c_str(), bx, by, 104, bh, statnum == i)) {
                    statnum = i;
                }
                bx += 110;
            }
        } else if (toolMode == UIToolMode::TRANSFORM) {
            if (ModeButton(window, uiSurf, font, pal, "Translate", bx, by, 82, bh, currentGizmoMode == GIZMO_TRANSLATE)) {
                currentGizmoMode = GIZMO_TRANSLATE;
            }
            bx += 88;
            if (ModeButton(window, uiSurf, font, pal, "Scale", bx, by, 68, bh, currentGizmoMode == GIZMO_SCALE)) {
                currentGizmoMode = GIZMO_SCALE;
            }
            bx += 74;
            if (ModeButton(window, uiSurf, font, pal, "Rotate", bx, by, 72, bh, currentGizmoMode == GIZMO_ROTATE)) {
                currentGizmoMode = GIZMO_ROTATE;
            }
            bx += 78;
            if (ModeButton(window, uiSurf, font, pal, "Duplicate", bx, by, 82, bh, false)) {
                PerformDuplication(meshs, body);
            }
            bx += 88;
            if (ModeButton(window, uiSurf, font, pal, "Reset", bx, by, 68, bh, false)) {
                ResetMesh(meshs, body);
            }
            bx += 74;
            if (ModeButton(window, uiSurf, font, pal, "Delete", bx, by, 72, bh, false, true)) {
                if (activeSelection.type == SELECT_MESH && activeSelection.index >= 0 && activeSelection.index < (int)meshs.size()) {
                    meshs.erase(meshs.begin() + activeSelection.index);
                    activeSelection.Clear();
                } else if (activeSelection.type == SELECT_BODY && activeSelection.index >= 0 && activeSelection.index < (int)body.size()) {
                    body.erase(body.begin() + activeSelection.index);
                    activeSelection.Clear();
                }
            }
            bx += 84;

            if (activeSelection.type == SELECT_BODY && activeSelection.index >= 0 && activeSelection.index < (int)body.size()) {
                bool isHW = (body[activeSelection.index].suppliedInputs.unit == Input::HARDWARE);
                if (ModeButton(window, uiSurf, font, pal, "Possess", bx, by, 76, bh, isHW)) {
                    for (PlayerBody& bodi : body) {
                        if (bodi.suppliedInputs.unit == Input::HARDWARE) bodi.suppliedInputs.unit = Input::NONE;
                    }
                    body[activeSelection.index].suppliedInputs.unit = Input::HARDWARE;
                }
                bx += 82;
                if (ModeButton(window, uiSurf, font, pal, "I(Forward)", bx, by, 84, bh, body[activeSelection.index].suppliedInputs.unit == Input::FORWARD)) {
                    body[activeSelection.index].suppliedInputs.unit = Input::FORWARD;
                }
                bx += 90;
                if (ModeButton(window, uiSurf, font, pal, "I(CPU)", bx, by, 68, bh, body[activeSelection.index].suppliedInputs.unit == Input::CPU)) {
                    body[activeSelection.index].suppliedInputs.unit = Input::CPU;
                    printf("unimplemented.");
                }
                bx += 74;
                if (ModeButton(window, uiSurf, font, pal, "Release", bx, by, 72, bh, false)) {
                    for (PlayerBody& bodi : body) bodi.suppliedInputs.unit = Input::NONE;
                }
            }
        } else if (toolMode == UIToolMode::LINK) {
            if (ROPING) {
                const char* linkLabel = !FUSION_MODE ? (ROPING == 2 ? "Finish Rope" : "Rope") : (ROPING == 2 ? "Finish Fuse" : "Fuse");
                if (ModeButton(window, uiSurf, font, pal, linkLabel, bx, by, 96, bh, true, false, true)) {
                    if (ROPING == 2) {
                        ropePairs.back().ids.second = GetID(meshs, body);
                        glm::vec3 posA(0.0f), posB(0.0f);
                        bool foundA = false, foundB = false;

                        for (auto& m : meshs) {
                            if (m.ID == ropePairs.back().ids.first) { posA = GetMeshCenter(m); foundA = true; }
                            if (m.ID == ropePairs.back().ids.second) { posB = GetMeshCenter(m); foundB = true; }
                        }
                        for (auto& b : body) {
                            if (b.ID == ropePairs.back().ids.first) { posA = b.GetCenter(); foundA = true; }
                            if (b.ID == ropePairs.back().ids.second) { posB = b.GetCenter(); foundB = true; }
                        }

                        if (foundA && foundB) {
                            ropePairs.back().restLength = glm::distance(posA, posB);
                        }
                        ROPING = 0;
                        if (FUSION_MODE) {
                            size_t idx = -1;
                            for (PhysicalMesh& me : meshs) {
                                idx++;
                                if (me.ID == ropePairs.back().ids.first) lockedFirstMeshIdx = idx;
                                if (me.ID == ropePairs.back().ids.second) lockedSecondMeshIdx = idx;
                            }
                            PhysicalMesh merged = VirtualFuse(meshs[lockedFirstMeshIdx], meshs[lockedSecondMeshIdx]);
                            int maxIdx = std::max(lockedFirstMeshIdx, lockedSecondMeshIdx);
                            int minIdx = std::min(lockedFirstMeshIdx, lockedSecondMeshIdx);
                            meshs.erase(meshs.begin() + maxIdx);
                            meshs.erase(meshs.begin() + minIdx);
                            meshs.push_back(merged);
                            lockedFirstMeshIdx = -1;
                            lockedSecondMeshIdx = -1;
                            ropePairs.pop_back();
                        }
                    } else if (ROPING == 1) {
                        ropePairs.push_back(Rope{
                            std::pair<int, int>(GetID(meshs, body), -1),
                            static_cast<float>(atof(stats[19].Output.c_str())),
                            static_cast<float>(atof(stats[20].Output.c_str())),
                            0.0f
                        });
                        ROPING = 2;
                    }
                }
                bx += 102;
            }

            if (ModeButton(window, uiSurf, font, pal, "Remove Rope", bx, by, 96, bh, false, true)) {
                if (!ropePairs.empty()) ropePairs.pop_back();
            }
            bx += 102;

            if (ModeButton(window, uiSurf, font, pal, constraintModeActive ? "Exit Const." : "Constraint", bx, by, 102, bh, constraintModeActive)) {
                constraintModeActive = !constraintModeActive;
                constraintSelection.clear();
                lockedFirstMeshIdx = -1;
                lockedSecondMeshIdx = -1;
            }
            bx += 108;

            if (constraintModeActive) {
                if (ModeButton(window, uiSurf, font, pal, "Select All", bx, by, 88, bh, false)) {
                    if (activeSelection.type == SELECT_MESH && activeSelection.index >= 0 && activeSelection.index < (int)meshs.size()) {
                        int targetMeshIdx = activeSelection.index;
                        bool canSelect = (lockedFirstMeshIdx == -1 || lockedSecondMeshIdx == -1 ||
                                          targetMeshIdx == lockedFirstMeshIdx || targetMeshIdx == lockedSecondMeshIdx);
                        if (canSelect) {
                            if (lockedFirstMeshIdx == -1) lockedFirstMeshIdx = targetMeshIdx;
                            else if (lockedSecondMeshIdx == -1 && targetMeshIdx != lockedFirstMeshIdx) lockedSecondMeshIdx = targetMeshIdx;

                            for (size_t vIdx = 0; vIdx < meshs[targetMeshIdx].vertices.size(); ++vIdx) {
                                SelectedVertex sv = { targetMeshIdx, static_cast<int>(vIdx) };
                                bool exists = std::any_of(constraintSelection.begin(), constraintSelection.end(), [&](const SelectedVertex& item) {
                                    return item.meshIndex == sv.meshIndex && item.vertexIndex == sv.vertexIndex;
                                });
                                if (!exists) constraintSelection.push_back(sv);
                            }
                        }
                    }
                }
                bx += 94;

                if (ModeButton(window, uiSurf, font, pal, "Map Pivot", bx, by, 86, bh, false)) {
                    if (!constraintSelection.empty() && activeSelection.type != SELECT_NONE) {
                        glm::vec3 acc(0.0f);
                        int cnt = 0;
                        for (const auto& sel : constraintSelection) {
                            if (sel.meshIndex >= 0 && sel.meshIndex < (int)meshs.size()) {
                                const PhysicalMesh& pm = meshs[sel.meshIndex];
                                if (sel.vertexIndex >= 0 && sel.vertexIndex < (int)pm.vertices.size()) {
                                    acc += pm.vertices[sel.vertexIndex].position;
                                    cnt++;
                                }
                            }
                        }
                        if (cnt > 0) {
                            glm::vec3 avgPivot = acc / static_cast<float>(cnt);
                            if (activeSelection.type == SELECT_MESH && activeSelection.index >= 0 && activeSelection.index < (int)meshs.size()) {
                                PhysicalMesh& tm = meshs[activeSelection.index];
                                glm::vec3 tc = GetMeshCenter(tm);
                                for (auto& v : tm.vertices) v.position = (v.position - tc) + avgPivot;
                            } else if (activeSelection.type == SELECT_BODY && activeSelection.index >= 0 && activeSelection.index < (int)body.size()) {
                                PlayerBody& tb = body[activeSelection.index];
                                tb.Translate(avgPivot - tb.GetCenter());
                            }
                        }
                    }
                }
                bx += 92;

                if (lockedFirstMeshIdx != -1 && lockedSecondMeshIdx != -1) {
                    if (ModeButton(window, uiSurf, font, pal, "Apply Merge", bx, by, 96, bh, false, false, true)) {
                        float stf = ClampMeshStiffness(static_cast<float>(atof(stats[21].Output.c_str())));
                        float dmp = static_cast<float>(atof(stats[22].Output.c_str()));
                        PhysicalMesh merged = MergeMeshesWithOptimalConstraints(
                            meshs[lockedFirstMeshIdx], meshs[lockedSecondMeshIdx],
                            lockedFirstMeshIdx, lockedSecondMeshIdx,
                            constraintSelection, stf, dmp
                        );
                        int maxIdx = std::max(lockedFirstMeshIdx, lockedSecondMeshIdx);
                        int minIdx = std::min(lockedFirstMeshIdx, lockedSecondMeshIdx);
                        meshs.erase(meshs.begin() + maxIdx);
                        meshs.erase(meshs.begin() + minIdx);
                        meshs.push_back(merged);
                        constraintModeActive = false;
                        constraintSelection.clear();
                        lockedFirstMeshIdx = -1;
                        lockedSecondMeshIdx = -1;
                    }
                }
            }
        } else if (toolMode == UIToolMode::WORLD) {
            if (isTextureInputFocused) activeTextPtr = &textureInputText;
            DoTextInput(window, uiSurf, font, textureInputText, isTextureInputFocused, bx, by + 1, 160, 30, pal.inputBg, pal.inputBord, pal.focusCol, pal.textMain);
            DrawRectBorder(uiSurf, bx, by + 1, 160, 30, isTextureInputFocused ? pal.focusCol : pal.inputBord, 1);
            bx += 166;

            if (ModeButton(window, uiSurf, font, pal, "Apply Tex", bx, by, 84, bh, false)) {
                SDL_Surface* loadedSurface = (textureInputText == "grass") ? grass : IMG_Load(textureInputText.c_str());
                if (loadedSurface) {
                    if (activeSelection.type == SELECT_MESH && activeSelection.index >= 0 && activeSelection.index < (int)meshs.size()) {
                        for (auto& v : meshs[activeSelection.index].vertices) v.surface = loadedSurface;
                    } else if (activeSelection.type == SELECT_BODY && activeSelection.index >= 0 && activeSelection.index < (int)body.size()) {
                        body[activeSelection.index].sprite = loadedSurface;
                    }
                }
            }
            bx += 90;

            if (ModeButton(window, uiSurf, font, pal, "Make Cam", bx, by, 84, bh, false)) {
                if (activeSelection.type == SELECT_MESH && activeSelection.index >= 0 && activeSelection.index < (int)meshs.size()) {
                    for (auto& v : meshs[activeSelection.index].vertices) v.position.y -= 999;
                    StateC++;
                    auto s = state;
                    state = new PhysicalCamera[StateC];
                    for (size_t h = 0; h < (size_t)(StateC - 1); h++) state[h] = s[h];
                    state[StateC - 1].outputSurface = SDL_CreateSurface(UI_W, UI_H, state[0].outputSurface->format);
                    state[StateC - 1].depthBuffer = new float[UI_W * UI_H];
                    state[StateC - 1].fov = 75;
                    state[StateC - 1].name = std::string("Dynamic") + std::to_string(StateC - 1);
                    state[StateC - 1].position = meshs[activeSelection.index].vertices[0].position + glm::vec3(0, 999, 0);
                    state[StateC - 1].rotation = state[0].rotation;
                }
            }
            bx += 90;

            if (ModeButton(window, uiSurf, font, pal, "Set Sun", bx, by, 76, bh, false)) {
                if (activeSelection.type == SELECT_MESH && activeSelection.index >= 0 && activeSelection.index < (int)meshs.size()) {
                    for (auto& v : meshs[activeSelection.index].vertices) v.position.y -= 999;
                    env.sun = meshs[activeSelection.index].vertices[0].position + glm::vec3(0, 999, 0);
                }
            }
            bx += 82;

            if (ModeButton(window, uiSurf, font, pal, "Hook Mod", bx, by, 82, bh, false)) {
                std::ifstream file(stats[47].Output.c_str());
                if (file) {
                    std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
                    modhandler.push_back({ content, 0 });
                    modhandler.back().modtype = ModHandler::ModType::GENERIC;
                    modhandler.back().init();
                }
                file.close();
            }
        }

        for (Request& req : R_requests) {
            if (req.requestType == Request::SETTINGS && req.past == 0) {
                auto existing = std::find_if(stats.begin(), stats.end(), [&](const StatBoxes& s) {
                    return s.box == req.str1 && s.box != "|";
                });

                if (existing != stats.end()) {
                    existing->srcView = req.view;
                    if (!existing->focused) {
                        SyncViewToString(req.view, existing->Output);
                    }
                } else {
                    std::string initialVal = req.str2;
                    if (req.view && req.view->ptr && req.view->size > 0) {
                        initialVal.assign(static_cast<char*>(req.view->ptr), req.view->size);
                    }
                    StatBoxes added{};
                    added.box = req.str1;
                    added.focused = false;
                    added.Output = initialVal;
                    added.defaults = req.str2;
                    added.srcView = req.view;
                    stats.push_back(added);
                    SyncViewToString(req.view, stats.back().Output);
                }

                req.past = 2;
            }
        }
        TrimTrailingBars(stats);

        for (size_t i = 0; i < R_requests.size(); ++i) {
            if (R_requests[i].requestType == Request::TINPUT) {
                for (size_t j = R_requests.size(); j > i + 1; --j) {
                    if (R_requests[j - 1].requestType == Request::TINPUT && R_requests[j - 1].view == R_requests[i].view) {
                        R_requests.erase(R_requests.begin() + static_cast<long>(j - 1));
                    }
                }
            }
        }

        if (ModeButton(window, uiSurf, font, pal, statsExpanded ? "Stats [-]" : "Stats [+]", surfW - 104, 46, 96, 28, statsExpanded)) {
            statsExpanded = !statsExpanded;
        }

        for (Request& req : R_requests) {
            if (req.requestType == req.BUTTON && req.past == 0) {
                Uint32 res = SDL_MapRGBA(SDL_GetPixelFormatDetails(SDL_PIXELFORMAT_RGBA8888), SDL_GetSurfacePalette(uiSurf), req.pc.r, req.pc.g, req.pc.b, req.pc.a);
                Uint32 r = SDL_MapRGBA(SDL_GetPixelFormatDetails(SDL_PIXELFORMAT_RGBA8888), SDL_GetSurfacePalette(uiSurf), req.bc.r, req.bc.g, req.bc.b, req.bc.a);
                if (DoButton(window, uiSurf, font, req.str1.c_str(), req.x - req.w / 2, req.y - req.h / 2, req.w, req.h, r, res, req.fc)) {
                    req.feedback = 1;
                }
            }
            if (req.requestType == req.TINPUT) {
                if (req.feedback) activeTextPtr = &req.str1;
                Uint32 res = SDL_MapRGBA(SDL_GetPixelFormatDetails(SDL_PIXELFORMAT_RGBA8888), SDL_GetSurfacePalette(uiSurf), req.ac.r, req.ac.g, req.ac.b, req.ac.a);
                Uint32 r = SDL_MapRGBA(SDL_GetPixelFormatDetails(SDL_PIXELFORMAT_RGBA8888), SDL_GetSurfacePalette(uiSurf), req.bc.r, req.bc.g, req.bc.b, req.bc.a);
                Uint32 s = SDL_MapRGBA(SDL_GetPixelFormatDetails(SDL_PIXELFORMAT_RGBA8888), SDL_GetSurfacePalette(uiSurf), req.pc.r, req.pc.g, req.pc.b, req.pc.a);

                DoTextInput(window, uiSurf, font, req.str1, req.feedback, req.x, req.y, req.w, req.h, res, r, s, req.fc);
                if (req.view) {
                    delete[] (unsigned char*)req.view->ptr;
                    req.view->ptr = new unsigned char[req.str1.size()];
                    req.view->size = req.str1.size();
                    memcpy(req.view->ptr, req.str1.c_str(), req.str1.size());
                }
            }
            if (req.requestType == req.TEXT) {
                SDL_Surface* textSurface = TTF_RenderText_Blended(font, req.str1.c_str(), 0, req.fc);
                if (textSurface) {
                    SDL_Rect textRect;
                    textRect.x = req.x - textSurface->w / 2 * req.w / 24.0f;
                    textRect.y = req.y - textSurface->h / 2 * req.w / 24.0f;
                    textRect.w = textSurface->w * req.w / 24.0f;
                    textRect.h = textSurface->h * req.w / 24.0f;
                    SDL_BlitSurfaceScaled(textSurface, NULL, uiSurf, &textRect, SDL_SCALEMODE_LINEAR);
                    SDL_DestroySurface(textSurface);
                }
                req.past = 2;
            }
            if (req.requestType == req.POPUP) {
                Uint32 r = SDL_MapRGBA(SDL_GetPixelFormatDetails(SDL_PIXELFORMAT_RGBA8888), SDL_GetSurfacePalette(uiSurf), req.bc.r, req.bc.g, req.bc.b, req.bc.a);
                SDL_Rect rect = SDL_Rect{int(req.x), int(req.y), int(req.w), int(req.h)};
                SDL_FillSurfaceRect(uiSurf, &rect, r);
                req.past = 2;
            }
            if (req.requestType == req.BUTTON) req.past += 1;
        }

        R_requests.erase(
            std::remove_if(R_requests.begin(), R_requests.end(), [](const Request& item) { return item.past > 1; }),
            R_requests.end()
        );

        env.ambient = glm::vec3(atof(stats[5].Output.c_str()), atof(stats[6].Output.c_str()), atof(stats[7].Output.c_str()));
        env.suncolor = glm::vec3(atof(stats[11].Output.c_str()), atof(stats[10].Output.c_str()), atof(stats[9].Output.c_str()));
        gravity = glm::vec3(atof(stats[13].Output.c_str()), atof(stats[14].Output.c_str()), atof(stats[15].Output.c_str()));

        if (statsExpanded) {
            const int basePanelW = 224;
            const int panelH = 270;
            const int panelY = 80;

            int winW = windowW, winH = windowH;
            if (window) SDL_GetWindowSize(window, &winW, &winH);
            float uiMX = (winW > 0) ? (mX * static_cast<float>(surfW) / static_cast<float>(winW)) : mX;
            float uiMY = (winH > 0) ? (mY * static_cast<float>(surfH) / static_cast<float>(winH)) : mY;

            int previewW = static_cast<int>(basePanelW + statPanelExtraW);
            int previewX = surfW - previewW - 8;
            SDL_Rect leftHandle = { previewX - 6, panelY, 14, panelH };

            if ((mouseFlags & SDL_BUTTON_LMASK) != 0) {
                if (!isResizingStatPanel &&
                    uiMX >= leftHandle.x && uiMX < (leftHandle.x + leftHandle.w) &&
                    uiMY >= leftHandle.y && uiMY < (leftHandle.y + leftHandle.h)) {
                    isResizingStatPanel = true;
                    statResizeStartMouseX = uiMX;
                    statResizeStartExtraW = statPanelExtraW;
                }
                if (isResizingStatPanel) {
                    float deltaLeft = statResizeStartMouseX - uiMX;
                    float maxExtraW = static_cast<float>((surfW - 248) - basePanelW);
                    statPanelExtraW = std::clamp(statResizeStartExtraW + deltaLeft, 0.0f, std::max(0.0f, maxExtraW));
                }
            } else {
                isResizingStatPanel = false;
            }

            const int panelW = static_cast<int>(basePanelW + statPanelExtraW);
            const int panelX = surfW - panelW - 8;

            SDL_Rect panelRect = { panelX, panelY, panelW, panelH };
            SDL_FillSurfaceRect(uiSurf, &panelRect, pal.panelBg);
            DrawRectBorder(uiSurf, panelX, panelY, panelW, panelH, pal.border, 1);

            SDL_Rect gripBar = { panelX, panelY + 4, 4, panelH - 8 };
            SDL_FillSurfaceRect(uiSurf, &gripBar, isResizingStatPanel ? pal.focusCol : pal.btnHover);

            if (isStatSearchFocused) activeTextPtr = &statSearchQuery;
            DoTextInput(window, uiSurf, font, statSearchQuery, isStatSearchFocused, panelX + 10, panelY + 8, panelW - 18, 28, pal.inputBg, pal.inputBord, pal.focusCol, pal.textMain);
            DrawRectBorder(uiSurf, panelX + 10, panelY + 8, panelW - 18, 28, isStatSearchFocused ? pal.focusCol : pal.inputBord, 1);

            SDL_Rect statClip = { panelX + 6, panelY + 42, panelW - 10, panelH - 48 };
            SDL_SetSurfaceClipRect(uiSurf, &statClip);

            const int labelX = panelX + 10;
            const int labelW = 118;
            const int valX = labelX + labelW + 6;
            const int valW = std::max(80, (panelX + panelW - 10) - valX);
            int startY = panelY + 46 + static_cast<int>(statScrollOffset);
            for (StatBoxes& stat : stats) {
                if (!ContainsNoCase(stat.box, statSearchQuery)) continue;

                if (stat.box == "|") {
                    if (statSearchQuery.empty()) {
                        SDL_Rect divRect = { panelX + 16, startY + 6, panelW - 32, 1 };
                        if (IsRectInsideClip(divRect.x, divRect.y, divRect.w, divRect.h, statClip)) {
                            SDL_FillSurfaceRect(uiSurf, &divRect, pal.border);
                        }
                        startY += 14;
                    }
                    continue;
                }

                if (DrawClippedButton(window, uiSurf, font, pal, statClip, surfW, surfH, stat.box.c_str(), labelX, startY, labelW, 28)) {
                    stat.Output = stat.defaults;
                }
                if (IsRectInsideClip(valX, startY, valW, 28, statClip)) {
                    DoTextInput(window, uiSurf, font, stat.Output, stat.focused, valX, startY, valW, 28, pal.inputBg, pal.inputBord, pal.focusCol, pal.textMain);
                    if (stat.focused) {
                        activeTextPtr = &stat.Output;
                    }
                    DrawRectBorder(uiSurf, valX, startY, valW, 28, stat.focused ? pal.focusCol : pal.inputBord, 1);
                }
                SyncViewToString(stat.srcView, stat.Output);
                startY += 34;
            }

            SDL_SetSurfaceClipRect(uiSurf, NULL);
        }

        if (ModeButton(window, uiSurf, font, pal, genresExpanded ? "Spawn [-]" : "Spawn [+]", 8, 46, 96, 28, genresExpanded)) {
            genresExpanded = !genresExpanded;
        }

        if (genresExpanded) {
            const int panelW = 224;
            const int panelH = 270;
            const int panelX = 8;
            const int panelY = 80;

            SDL_Rect panelRect = { panelX, panelY, panelW, panelH };
            SDL_FillSurfaceRect(uiSurf, &panelRect, pal.panelBg);
            DrawRectBorder(uiSurf, panelX, panelY, panelW, panelH, pal.border, 1);

            if (isSearchFocused) activeTextPtr = &genreSearchQuery;
            DoTextInput(window, uiSurf, font, genreSearchQuery, isSearchFocused, panelX + 8, panelY + 8, panelW - 16, 28, pal.inputBg, pal.inputBord, pal.focusCol, pal.textMain);
            DrawRectBorder(uiSurf, panelX + 8, panelY + 8, panelW - 16, 28, isSearchFocused ? pal.focusCol : pal.inputBord, 1);

            SDL_Rect contentClipRect = { panelX + 4, panelY + 42, panelW - 8, panelH - 48 };
            SDL_SetSurfaceClipRect(uiSurf, &contentClipRect);

            std::vector<std::pair<std::string, std::vector<std::string>>> genres = {
                {"Shapes", {"Cube", "Wheel", "|", "Sphere", "Ramp", "|", "Custom"}},
                {"Body", {"PlayerBody"}},
                {"Destruction", {"BoomCube", "Bomb", "|", "Contact", "Fire"}},
                {"Gun", {"Pistol", "Flamethrower"}},
                {"Terrain", {"Grass", "Mountain"}},
                {"Constraints", {"Rope", "Constraint", "|", "Fusion"}},
                {"Mechanical", {"Engine"}}
            };
            for (auto& v: R_requests) {
                if (v.requestType == v.MESH_BUTTON && v.past == 0) {
                    std::string n = v.str1;
                    int status = 0;
                    for (auto& k: genres) {
                        if (k.first == n) {
                            status = 1;
                            k.second.push_back(v.str2);
                        }
                    }
                    if (status == 0) genres.push_back({v.str1, {v.str2}});
                    v.past ++;
                }
            }
            int startY = panelY + 46 + static_cast<int>(genreScrollOffset);
            for (auto& genre : genres) {
                bool genreMatches = ContainsNoCase(genre.first, genreSearchQuery);
                bool hasMatchingButton = genreSearchQuery.empty() || std::any_of(genre.second.begin(), genre.second.end(), [&](const auto& btn) {
                    return btn != "|" && ContainsNoCase(btn, genreSearchQuery);
                });

                if (genreSearchQuery.empty() || genreMatches || hasMatchingButton) {
                    DrawTextSimple(uiSurf, font, genre.first, panelX + 10, startY + 2, pal.textAccent);
                    startY += 22;

                    int btnX = panelX + 12;
                    const int initialBtnX = btnX;

                    for (auto& btnName : genre.second) {
                        if (btnName == "|") {
                            startY += 32;
                            btnX = initialBtnX;
                            continue;
                        }

                        if (genreSearchQuery.empty() || genreMatches || ContainsNoCase(btnName, genreSearchQuery)) {
                            if (DrawClippedButton(window, uiSurf, font, pal, contentClipRect, surfW, surfH, btnName.c_str(), btnX, startY, 92, 26)) {
                                float mpv           = static_cast<float>(atof(stats[0].Output.c_str()));
                                float meshStiffness = ClampMeshStiffness(static_cast<float>(atof(stats[21].Output.c_str())));
                                float meshDamping   = static_cast<float>(atof(stats[22].Output.c_str()));
                                float meshFriction  = static_cast<float>(atof(stats[24].Output.c_str()));
                                float meshRestit    = static_cast<float>(atof(stats[25].Output.c_str()));
                                glm::vec3 spawnPos  = eulerToPosition(state[statnum].rotation, 3.0f, state[statnum].position);
                                for (auto& v:R_requests) {

                                    if (v.requestType == v.MESH_BUTTON && v.str2 == btnName) {
                                        meshs.push_back(v.mesh);
                                        for (auto& k: meshs.back().vertices) k.position += spawnPos;
                                        meshs.back().InitialVertices = meshs.back().vertices;
                                        break;

                                    }
                                }
                                if (btnName == "Cube") {
                                    meshs.push_back(CreateSubdividedVoxel(spawnPos, glm::vec3(1, 1, 1), mpv, meshStiffness, meshDamping, meshFriction, meshRestit, NULL));
                                    for (PhysicalVertex& v : meshs.back().vertices) v.flammability = atof(stats[45].Output.c_str());
                                    meshs.back().InitialVertices = meshs.back().vertices;
                                    glm::vec3 s(0.0f);
                                    float k = meshs.back().InitialVertices.size();
                                    for (PhysicalVertex& V : meshs.back().InitialVertices) s += V.position / k;
                                    for (PhysicalVertex& V : meshs.back().InitialVertices) V.position -= s;
                                }
                                if (btnName == "Flamethrower") {
                                    meshs.push_back(CreateCompositeStructure(spawnPos, mpv, meshStiffness, meshDamping, meshFriction, meshRestit, thrower));
                                    for (PhysicalVertex& v : meshs.back().vertices) v.flammability = atof(stats[45].Output.c_str());
                                    meshs.back().FLAGS = FLAMETHROWER | EQUIPABLE;
                                    RotateMesh(meshs.back(), glm::vec3(0, 0, 0));
                                    meshs.back().InitialVertices = meshs.back().vertices;
                                    glm::vec3 s(0.0f);
                                    float k = meshs.back().InitialVertices.size();
                                    for (PhysicalVertex& V : meshs.back().InitialVertices) s += V.position / k;
                                    for (PhysicalVertex& V : meshs.back().InitialVertices) V.position -= s;
                                }
                                if (btnName == "Fire") {
                                    fires.push_back(Fire{spawnPos});
                                }
                                if (btnName == "Mountain") {
                                    SDL_Surface* s = IMG_Load(stats[35].Output.c_str());
                                    SDL_Surface* b = SDL_ScaleSurface(s, atoi(stats[36].Output.c_str()), atoi(stats[37].Output.c_str()), SDL_SCALEMODE_LINEAR);
                                    meshs.push_back(GenerateFromNoise(spawnPos, glm::vec3(1, 1, 1), b, mpv, meshStiffness, meshDamping, meshFriction, meshRestit, NULL));
                                    SDL_DestroySurface(s);
                                    SDL_DestroySurface(b);
                                    for (PhysicalVertex& v : meshs.back().vertices) v.flammability = atof(stats[45].Output.c_str());
                                    meshs.back().InitialVertices = meshs.back().vertices;
                                    glm::vec3 sv(0.0f);
                                    float k = meshs.back().InitialVertices.size();
                                    for (PhysicalVertex& V : meshs.back().InitialVertices) sv += V.position / k;
                                    for (PhysicalVertex& V : meshs.back().InitialVertices) V.position -= sv;
                                }
                                if (btnName == "Ramp") {
                                    meshs.push_back(CreateSubdividedRamp(spawnPos, glm::vec3(1, 1, 1), mpv, meshStiffness, meshDamping, meshFriction, meshRestit, NULL));
                                    for (PhysicalVertex& v : meshs.back().vertices) v.flammability = atof(stats[45].Output.c_str());
                                    meshs.back().InitialVertices = meshs.back().vertices;
                                    glm::vec3 s(0.0f);
                                    float k = meshs.back().InitialVertices.size();
                                    for (PhysicalVertex& V : meshs.back().InitialVertices) s += V.position / k;
                                    for (PhysicalVertex& V : meshs.back().InitialVertices) V.position -= s;
                                }
                                if (btnName == "Custom") {
                                    meshs.push_back(LoadPhysicalMeshFromOBJ(stats[43].Output.c_str(), spawnPos, glm::vec3(1, 1, 1), mpv, meshStiffness, meshDamping, meshFriction, meshRestit, NULL));
                                    for (PhysicalVertex& v : meshs.back().vertices) v.flammability = atof(stats[45].Output.c_str());
                                    meshs.back().InitialVertices = meshs.back().vertices;
                                    glm::vec3 s(0.0f);
                                    float k = meshs.back().InitialVertices.size();
                                    for (PhysicalVertex& V : meshs.back().InitialVertices) s += V.position / k;
                                    for (PhysicalVertex& V : meshs.back().InitialVertices) V.position -= s;
                                }
                                if (btnName == "Engine") {
                                    meshs.push_back(CreateBasicEngine(spawnPos, 0.1, mpv / 100.0, meshStiffness, meshDamping, meshFriction, meshRestit, BOMBA));
                                    for (PhysicalVertex& v : meshs.back().vertices) {
                                        v.coef = 1000000.0;
                                        v.friction = meshFriction;
                                    }
                                    meshs.back().power = atof(stats[2].Output.c_str());
                                    meshs.back().frq = atof(stats[31].Output.c_str());
                                    for (PhysicalVertex& v : meshs.back().vertices) v.flammability = atof(stats[45].Output.c_str());
                                    meshs.back().InitialVertices = meshs.back().vertices;
                                    glm::vec3 s(0.0f);
                                    float k = meshs.back().InitialVertices.size();
                                    for (PhysicalVertex& V : meshs.back().InitialVertices) s += V.position / k;
                                    for (PhysicalVertex& V : meshs.back().InitialVertices) V.position -= s;
                                }
                                if (btnName == "Fusion") {
                                    ROPING = 1;
                                    FUSION_MODE = 1;
                                    toolMode = UIToolMode::LINK;
                                }
                                if (btnName == "Rope") {
                                    ROPING = 1;
                                    FUSION_MODE = 0;
                                    toolMode = UIToolMode::LINK;
                                }
                                if (btnName == "Constraint") {
                                    constraintModeActive = !constraintModeActive;
                                    constraintSelection.clear();
                                    lockedFirstMeshIdx = -1;
                                    lockedSecondMeshIdx = -1;
                                    if (constraintModeActive) toolMode = UIToolMode::LINK;
                                }
                                if (btnName == "Grass") {
                                    meshs.push_back(CreateSubdividedVoxel(spawnPos, glm::vec3(1, 1, 1), mpv, ClampMeshStiffness(0.1f), meshDamping, meshFriction, meshRestit, grass));
                                    meshs.back().InitialVertices = meshs.back().vertices;
                                    glm::vec3 s(0.0f);
                                    float k = meshs.back().InitialVertices.size();
                                    for (PhysicalVertex& V : meshs.back().InitialVertices) s += V.position / k;
                                    for (PhysicalVertex& V : meshs.back().InitialVertices) V.position -= s;
                                }
                                if (btnName == "BoomCube") {
                                    meshs.push_back(CreateSubdividedVoxel(spawnPos, glm::vec3(1, 1, 1), mpv, meshStiffness, meshDamping, meshFriction, meshRestit, NULL));
                                    meshs.back().FLAGS = BOMB;
                                    meshs.back().power = atof(stats[2].Output.c_str());
                                    meshs.back().time = atof(stats[3].Output.c_str());
                                    meshs.back().InitialVertices = meshs.back().vertices;
                                    for (PhysicalVertex& v : meshs.back().vertices) v.flammability = atof(stats[45].Output.c_str());
                                    glm::vec3 s(0.0f);
                                    float k = meshs.back().InitialVertices.size();
                                    for (PhysicalVertex& V : meshs.back().InitialVertices) s += V.position / k;
                                    for (PhysicalVertex& V : meshs.back().InitialVertices) V.position -= s;
                                }
                                if (btnName == "Bomb") {
                                    meshs.push_back(CreateSphere(spawnPos, 0.5f, mpv, meshStiffness, meshDamping, meshFriction, meshRestit, BOMBA));
                                    meshs.back().FLAGS = BOMB;
                                    meshs.back().power = atof(stats[2].Output.c_str());
                                    meshs.back().time = atof(stats[3].Output.c_str());
                                    for (PhysicalVertex& v : meshs.back().vertices) v.flammability = atof(stats[45].Output.c_str());
                                    meshs.back().InitialVertices = meshs.back().vertices;
                                    glm::vec3 s(0.0f);
                                    float k = meshs.back().InitialVertices.size();
                                    for (PhysicalVertex& V : meshs.back().InitialVertices) s += V.position / k;
                                    for (PhysicalVertex& V : meshs.back().InitialVertices) V.position -= s;
                                }
                                if (btnName == "Contact") {
                                    meshs.push_back(CreateSphere(spawnPos, 0.1f, mpv, meshStiffness, meshDamping, meshFriction, meshRestit, BOMBA));
                                    meshs.back().FLAGS = HITBOMB;
                                    meshs.back().power = atof(stats[2].Output.c_str());
                                    meshs.back().time = atof(stats[3].Output.c_str());
                                    for (PhysicalVertex& v : meshs.back().vertices) v.flammability = atof(stats[45].Output.c_str());
                                    meshs.back().InitialVertices = meshs.back().vertices;
                                    glm::vec3 s(0.0f);
                                    float k = meshs.back().InitialVertices.size();
                                    for (PhysicalVertex& V : meshs.back().InitialVertices) s += V.position / k;
                                    for (PhysicalVertex& V : meshs.back().InitialVertices) V.position -= s;
                                }
                                if (btnName == "Pistol") {
                                    meshs.push_back(CreatePistol(spawnPos, 0.2, 0.2, mpv, meshStiffness, meshDamping, meshFriction, gun));
                                    for (PhysicalVertex& v : meshs.back().vertices) v.flammability = atof(stats[45].Output.c_str());
                                    meshs.back().FLAGS = GUN | EQUIPABLE;
                                    meshs.back().power = 50;
                                    RotateMesh(meshs.back(), glm::vec3(0, -90, 0));
                                    meshs.back().InitialVertices = meshs.back().vertices;
                                    glm::vec3 s(0.0f);
                                    float k = meshs.back().InitialVertices.size();
                                    for (PhysicalVertex& V : meshs.back().InitialVertices) s += V.position / k;
                                    for (PhysicalVertex& V : meshs.back().InitialVertices) V.position -= s;
                                }
                                if (btnName == "Wheel") {
                                    meshs.push_back(CreateWheel(spawnPos, 0.5f, 0.5f, mpv, meshStiffness, meshDamping, meshFriction, meshRestit, NULL));
                                    for (PhysicalVertex& v : meshs.back().vertices) v.flammability = atof(stats[45].Output.c_str());
                                    meshs.back().InitialVertices = meshs.back().vertices;
                                    glm::vec3 s(0.0f);
                                    float k = meshs.back().InitialVertices.size();
                                    for (PhysicalVertex& V : meshs.back().InitialVertices) s += V.position / k;
                                    for (PhysicalVertex& V : meshs.back().InitialVertices) V.position -= s;
                                }
                                if (btnName == "Sphere") {
                                    glm::vec3 spherePos = eulerToPosition(state[statnum].rotation, 3.0f, state[statnum].position + glm::vec3(0, 1, 0));
                                    meshs.push_back(CreateSphere(spherePos, 0.5f, mpv, meshStiffness, meshDamping, meshFriction, meshRestit, NULL));
                                    for (PhysicalVertex& v : meshs.back().vertices) v.flammability = atof(stats[45].Output.c_str());
                                    meshs.back().InitialVertices = meshs.back().vertices;
                                    glm::vec3 s(0.0f);
                                    float k = meshs.back().InitialVertices.size();
                                    for (PhysicalVertex& V : meshs.back().InitialVertices) s += V.position / k;
                                    for (PhysicalVertex& V : meshs.back().InitialVertices) V.position -= s;
                                }
                                if (btnName == "PlayerBody") {
                                    body.push_back(PlayerBody{noob, AABB{spawnPos, spawnPos + glm::vec3(0.8f, 1.0f, 0.2f)}, glm::vec3(0, 0, 0)});
                                    body.back().speed = atof(stats[1].Output.c_str());
                                    body.back().jumpForce = atof(stats[27].Output.c_str());
                                    body.back().mplrad = atof(stats[29].Output.c_str());
                                    body.back().deadly_radius = atof(stats[30].Output.c_str());
                                    body.back().buffness = atof(stats[41].Output.c_str());
                                }
                            }
                            btnX += 98;
                            if (btnX + 92 > panelX + panelW - 8) {
                                startY += 32;
                                btnX = initialBtnX;
                            }
                        }
                    }
                    startY += 32;
                }
            }

            SDL_SetSurfaceClipRect(uiSurf, NULL);
        }

        End();

        SDL_UpdateTexture(texture, NULL, shown->pixels, shown->pitch);
        SDL_RenderClear(renderer);
        SDL_RenderTexture(renderer, texture, NULL, NULL);
        SDL_RenderPresent(renderer);
    }

    delete[] state[0].depthBuffer;
    delete[] state;
    if (font) TTF_CloseFont(font);
    TTF_Quit();
    SDL_DestroyTexture(texture);
    SDL_DestroySurface(screen);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();

    return 0;
}