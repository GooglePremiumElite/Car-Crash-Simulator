#include "lib/mod.cpp"
#include <stdio.h>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <fstream>
#include <algorithm>
#include <vector>
#include <iterator>
#include <unordered_set>
#include <SDL3_image/SDL_image.h>

struct Request {
    enum REQUEST_TYPE {BUTTON, TEXT, POPUP, TINPUT, MESH_BUTTON, SETTINGS} requestType;
    long long x, y, w, h;
    std::string str1;
    int past = 0;
    bool feedback;

    SDL_Color pc, bc, fc, ac;
    View *view;
    std::string str2;
    PhysicalMesh mesh;
};

struct relative {
    long long int x, y;
};
long long doodoobug[2];
std::vector<relative> relatives;
SDL_Color pressed_color_var = {204, 204, 204, 255};
SDL_Color background_color_var = {170, 170, 170, 255};
SDL_Color foreground_color_var = {255, 255, 255, 255};
SDL_Color aciel_color_var = {208, 208, 208, 255};
SDL_Color selecte_color_var = {68, 68, 68, 255};
std::vector<Request> R_requests;
Object dummy = {{VOID_T, {}}, NULL, nullptr, nullptr, {0, 0, 0, 0}};
constexpr int profile = 0;
int SHADER_MODE = 3;

struct ModHandler {
    std::string code;
    size_t len;

    Interpreter vm{0, nullptr, nullptr};

    enum ModType {NONE, GENERIC} modtype;

    struct OpenFileEntry {
        std::fstream stream;
        bool inUse = false;
    };

    inline static std::vector<OpenFileEntry> openFiles;

    static inline void ResetOpenFiles() {
        for (auto& entry : openFiles) {
            if (entry.inUse && entry.stream.is_open()) {
                entry.stream.close();
            }
            entry.inUse = false;
        }
        openFiles.clear();
    }

    static inline long long AllocateFileHandle(const std::string& path, std::ios::openmode mode) {
        std::fstream fs(path, mode);
        if (!fs.is_open()) {
            return -1;
        }
        for (size_t i = 0; i < openFiles.size(); ++i) {
            if (!openFiles[i].inUse) {
                openFiles[i].stream = std::move(fs);
                openFiles[i].inUse = true;
                return static_cast<long long>(i);
            }
        }
        openFiles.push_back(OpenFileEntry{std::move(fs), true});
        return static_cast<long long>(openFiles.size() - 1);
    }

    // Open(CHAR_T[0] path, CHAR_T[0] mode) -> INT_T handle (-1 on failure)
    static inline Object OpenFileHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 2 || !x[0].value || !x[1].value) return dummy;

        std::string path = ExtractScriptString(x[0].value);
        std::string modeStr = ExtractScriptString(x[1].value);

        std::ios::openmode mode = std::ios::binary;
        bool hasRead = modeStr.find('r') != std::string::npos;
        bool hasWrite = modeStr.find('w') != std::string::npos;
        bool hasAppend = modeStr.find('a') != std::string::npos;
        bool hasPlus = modeStr.find('+') != std::string::npos;

        if (hasAppend) {
            mode |= std::ios::app | std::ios::out;
            if (hasPlus) mode |= std::ios::in;
        } else if (hasWrite) {
            mode |= std::ios::out | std::ios::trunc;
            if (hasPlus) mode |= std::ios::in;
        } else if (hasRead) {
            mode |= std::ios::in;
            if (hasPlus) mode |= std::ios::out;
        } else {
            mode |= std::ios::in;
        }

        long long handle = path.empty() ? -1LL : AllocateFileHandle(path, mode);
        if (handle < 0) {
            printf("Open ERROR: failed to open '%s' with mode '%s'\n", path.c_str(), modeStr.c_str());
        }

        Object newObj = { {INT_T, {}}, vm->cache + vm->cache_ptr };
        newObj.srcPos = x[0].srcPos;
        vm->InitializeObjectFunctionPointers(vm, &newObj);
        memcpy(vm->cache + vm->cache_ptr, &handle, sizeof(long long));
        vm->cache_ptr += sizeof(long long);
        return newObj;
    }
    inline static Object (*OpenFileHandlerF)(Interpreter *vm, Object *x, size_t n) = OpenFileHandler;

    // Read(INT_T handle, INT_T maxBytes) -> CHAR_T[0]
    static inline Object ReadFileHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 2 || !x[0].value || !x[1].value) return dummy;

        long long handle = -1;
        long long maxBytes = 0;
        memcpy(&handle, x[0].value, sizeof(long long));
        memcpy(&maxBytes, x[1].value, sizeof(long long));

        View outView{0, nullptr};
        if (handle >= 0 && static_cast<size_t>(handle) < openFiles.size() &&
            openFiles[static_cast<size_t>(handle)].inUse && maxBytes > 0) {
            std::fstream& fs = openFiles[static_cast<size_t>(handle)].stream;
            fs.clear();

            size_t reqSize = static_cast<size_t>(maxBytes);
            char* buf = new char[reqSize];
            fs.read(buf, static_cast<std::streamsize>(reqSize));
            std::streamsize got = fs.gcount();

            if (got > 0) {
                outView.size = static_cast<size_t>(got);
                outView.ptr = buf;
            } else {
                delete[] buf;
            }
        } else {
            printf("Read ERROR: invalid handle %lld or byte count %lld\n", handle, maxBytes);
        }

        Object newObj = { Type{CHAR_T, {{ARRAY}}}, vm->cache + vm->cache_ptr };
        newObj.srcPos = x[0].srcPos;
        vm->InitializeObjectFunctionPointers(vm, &newObj);
        memcpy(vm->cache + vm->cache_ptr, &outView, sizeof(View));
        vm->cache_ptr += sizeof(View);
        return newObj;
    }
    inline static Object (*ReadFileHandlerF)(Interpreter *vm, Object *x, size_t n) = ReadFileHandler;

    // Write(INT_T handle, CHAR_T[0] data) -> INT_T bytesWritten (-1 on failure)
    static inline Object WriteFileHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 2 || !x[0].value || !x[1].value) return dummy;

        long long handle = -1;
        memcpy(&handle, x[0].value, sizeof(long long));

        View dataView{};
        memcpy(&dataView, x[1].value, sizeof(View));

        long long written = -1;
        if (handle >= 0 && static_cast<size_t>(handle) < openFiles.size() &&
            openFiles[static_cast<size_t>(handle)].inUse) {
            std::fstream& fs = openFiles[static_cast<size_t>(handle)].stream;
            fs.clear();

            if (!dataView.ptr || dataView.size == 0) {
                written = 0;
            } else {
                fs.write(static_cast<const char*>(dataView.ptr), static_cast<std::streamsize>(dataView.size));
                fs.flush();
                written = fs.bad() ? -1LL : static_cast<long long>(dataView.size);
            }
        } else {
            printf("Write ERROR: invalid handle %lld\n", handle);
        }

        Object newObj = { {INT_T, {}}, vm->cache + vm->cache_ptr };
        newObj.srcPos = x[0].srcPos;
        vm->InitializeObjectFunctionPointers(vm, &newObj);
        memcpy(vm->cache + vm->cache_ptr, &written, sizeof(long long));
        vm->cache_ptr += sizeof(long long);
        return newObj;
    }
    inline static Object (*WriteFileHandlerF)(Interpreter *vm, Object *x, size_t n) = WriteFileHandler;

    // Close(INT_T handle) -> INT_T status (0 on success, -1 on failure)
    static inline Object CloseFileHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 1 || !x[0].value) return dummy;

        long long handle = -1;
        memcpy(&handle, x[0].value, sizeof(long long));

        long long status = -1;
        if (handle >= 0 && static_cast<size_t>(handle) < openFiles.size() &&
            openFiles[static_cast<size_t>(handle)].inUse) {
            auto& entry = openFiles[static_cast<size_t>(handle)];
            if (entry.stream.is_open()) {
                entry.stream.close();
            }
            entry.inUse = false;
            status = 0;
        } else {
            printf("Close ERROR: invalid handle %lld\n", handle);
        }

        Object newObj = { {INT_T, {}}, vm->cache + vm->cache_ptr };
        newObj.srcPos = x[0].srcPos;
        vm->InitializeObjectFunctionPointers(vm, &newObj);
        memcpy(vm->cache + vm->cache_ptr, &status, sizeof(long long));
        vm->cache_ptr += sizeof(long long);
        return newObj;
    }
    inline static Object (*CloseFileHandlerF)(Interpreter *vm, Object *x, size_t n) = CloseFileHandler;

    static inline std::string ExtractScriptString(void *valPtr) {
        if (!valPtr) return "";
        View str_view{};
        memcpy(&str_view, valPtr, sizeof(View));
        if (!str_view.ptr || str_view.size == 0) return "";
        return std::string(static_cast<char*>(str_view.ptr), str_view.size);
    }

    static inline int FindCameraIndexByName(const std::string& targetName) {
        if (!state || StateC <= 0) return -1;
        for (int i = 0; i < StateC; ++i) {
            if (state[i].name == targetName) {
                return i;
            }
        }
        return -1;
    }

    static inline Object ClearShadersHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 1 || !x[0].value) return dummy;

        std::string reqName = ExtractScriptString(x[0].value);
        int camIdx = FindCameraIndexByName(reqName);
        if (camIdx < 0) {
            printf("ClearShaders ERROR: no camera named '%s'\n", reqName.c_str());
            return dummy;
        }
        SHADER_MODE = 3;
        state[camIdx].sky_shaders.clear();
        state[camIdx].ground_shaders.clear();
        return dummy;
    }
    inline static Object (*ClearShadersHandlerF)(Interpreter *vm, Object *x, size_t n) = ClearShadersHandler;

    static inline Object NewShaderHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 3 || !x[0].value || !x[1].value || !x[2].value) return dummy;

        std::string reqName = ExtractScriptString(x[0].value);
        int camIdx = FindCameraIndexByName(reqName);
        if (camIdx < 0) {
            printf("NewShader ERROR: no camera named '%s'\n", reqName.c_str());
            return dummy;
        }

        long long shaderTypeRaw = 0;
        memcpy(&shaderTypeRaw, x[1].value, sizeof(long long));
        int shaderType = static_cast<int>(shaderTypeRaw);

        View argsView{};
        memcpy(&argsView, x[2].value, sizeof(View));
        std::vector<float> floatArgs;
        if (argsView.ptr && argsView.size > 0) {
            size_t count = argsView.size / sizeof(double);
            floatArgs.reserve(count);
            for (size_t i = 0; i < count; ++i) {
                double d = 0.0;
                memcpy(&d, static_cast<char*>(argsView.ptr) + i * sizeof(double), sizeof(double));
                floatArgs.push_back(static_cast<float>(d));
            }
        }
        if (shaderType != 34 && shaderType != 35) {
            if (SHADER_MODE & 2)
                state[camIdx].ground_shaders.push_back(Shader{shaderType, floatArgs});
            if (SHADER_MODE & 1)
                state[camIdx].sky_shaders.push_back(Shader{shaderType, floatArgs});
        }
        if (shaderType == 34) {
            SHADER_MODE = round(SHADER_MODE/2*2 + round(floatArgs[0]));
        }
        if (shaderType == 35) {
            SHADER_MODE = round(SHADER_MODE%2 + round(floatArgs[0]) * 2);
        }
        return dummy;
    }
    inline static Object (*NewShaderHandlerF)(Interpreter *vm, Object *x, size_t n) = NewShaderHandler;

    static inline Object NewCameraHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 1 || !x[0].value) return dummy;

        std::string reqName = ExtractScriptString(x[0].value);
        if (StateC < 1) StateC = 1;

        int nextCount = StateC + 1;
        PhysicalCamera *nextState = new PhysicalCamera[nextCount];

        if (state) {
            for (int h = 0; h < StateC; ++h) {
                nextState[h] = state[h];
            }
            delete[] state;
        }
        state = nextState;
        StateC = nextCount;

        int newIdx = StateC - 1;
        SDL_PixelFormat fmt = (state[0].outputSurface && state[0].outputSurface->format)
            ? state[0].outputSurface->format
            : SDL_PIXELFORMAT_RGBA8888;

        state[newIdx].outputSurface = SDL_CreateSurface(960, 640, fmt);
        state[newIdx].depthBuffer = new float[static_cast<size_t>(960) * static_cast<size_t>(640)];
        memset(state[newIdx].depthBuffer, 0, sizeof(float) * static_cast<size_t>(960) * static_cast<size_t>(640));
        state[newIdx].fov = 75.0f;
        state[newIdx].name = reqName.empty()
            ? (std::string("Dynamic") + std::to_string(newIdx))
            : reqName;

        if (!meshs.empty() && activeSelection.index >= 0 &&
            static_cast<size_t>(activeSelection.index) < meshs.size() &&
            !meshs[activeSelection.index].vertices.empty()) {
            state[newIdx].position = meshs[activeSelection.index].vertices[0].position + glm::vec3(0.0f, 999.0f, 0.0f);
        } else {
            state[newIdx].position = state[0].position + glm::vec3(0.0f, 999.0f, 0.0f);
        }
        state[newIdx].rotation = glm::vec3(0, 0, 0);

        return dummy;
    }
    inline static Object (*NewCameraHandlerF)(Interpreter *vm, Object *x, size_t n) = NewCameraHandler;

    static inline Object ReadCameraHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 1 || !x[0].value) return dummy;

        auto it = vm->scope[0].map.find("ReadCamera(CHAR_T[0], )");
        if (it == vm->scope[0].map.end()) return dummy;

        Type retval = it->second.type;
        if (!retval.declarator.empty()) retval.declarator.pop_back();
        if (retval.type < 0 || static_cast<size_t>(retval.type) >= vm->T_array.size()) return dummy;

        long long sz = vm->GetSizeOf(retval);
        if (sz <= 0) return dummy;

        PhysicalCamera cam;
        std::string reqName = ExtractScriptString(x[0].value);
        int camIdx = FindCameraIndexByName(reqName);
        if (camIdx >= 0) cam = state[camIdx];
        else printf("ReadCamera ERROR: no camera named '%s'\n", reqName.c_str());

        Object newObj = { retval, vm->cache + vm->cache_ptr };
        newObj.srcPos = x[0].srcPos;
        vm->InitializeObjectFunctionPointers(vm, &newObj, 0);

        auto& pos_map = vm->T_array[retval.type].positions;
        char* dest = reinterpret_cast<char*>(vm->cache + vm->cache_ptr);
        memset(dest, 0, static_cast<size_t>(sz));

        auto write_raw = [&](const std::string& key, const void* src, size_t bytes, size_t byteOff = 0) {
            if (auto* tp = pos_map.find(key)) {
                if (tp->x + byteOff + bytes <= static_cast<size_t>(sz))
                    memcpy(dest + tp->x + byteOff, src, bytes);
            }
        };
        auto write_f64 = [&](const std::string& key, double v, size_t byteOff = 0) {
            write_raw(key, &v, sizeof(double), byteOff);
        };
        auto write_vec3 = [&](const std::string& key, const glm::vec3& v) {
            write_f64(key, v.x, 0);
            write_f64(key, v.y, sizeof(double));
            write_f64(key, v.z, sizeof(double) * 2);
        };

        write_vec3("position", cam.position);
        write_vec3("rotation", cam.rotation);
        write_f64("fov", cam.fov);

        uintptr_t surf = reinterpret_cast<uintptr_t>(cam.outputSurface);
        write_raw("outputSurface", &surf, sizeof(surf));
        write_raw("surface", &surf, sizeof(surf));

        if (pos_map.find("name") && !cam.name.empty()) {
            unsigned char* buf = new unsigned char[cam.name.size()];
            memcpy(buf, cam.name.data(), cam.name.size());
            View view = { cam.name.size(), buf };
            write_raw("name", &view, sizeof(View));
        }

        vm->cache_ptr += sz;
        return newObj;
    }
    inline static Object (*ReadCameraHandlerF)(Interpreter *vm, Object *x, size_t n) = ReadCameraHandler;

    static inline Object WriteCameraHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 2 || !x[0].value || !x[1].value) return dummy;

        std::string reqName = ExtractScriptString(x[0].value);
        int camIdx = FindCameraIndexByName(reqName);
        if (camIdx < 0) {
            printf("WriteCamera ERROR: no camera named '%s'\n", reqName.c_str());
            return dummy;
        }
        if (x[1].type.type < 0 || static_cast<size_t>(x[1].type.type) >= vm->T_array.size()) return dummy;

        auto& pos_map = vm->T_array[x[1].type.type].positions;
        char* src = static_cast<char*>(x[1].value);
        PhysicalCamera& cam = state[camIdx];

        auto read_f64 = [&](const std::string& key, double fallback, size_t byteOff = 0) -> double {
            double v = fallback;
            if (auto* tp = pos_map.find(key)) memcpy(&v, src + tp->x + byteOff, sizeof(double));
            else printf("WriteCamera ERROR: missing key '%s'\n", key.c_str());
            return v;
        };
        auto read_vec3 = [&](const std::string& key, const glm::vec3& fb) -> glm::vec3 {
            return glm::vec3(
                static_cast<float>(read_f64(key, fb.x, 0)),
                static_cast<float>(read_f64(key, fb.y, sizeof(double))),
                static_cast<float>(read_f64(key, fb.z, sizeof(double) * 2))
            );
        };

        cam.position = read_vec3("position", cam.position);
        cam.rotation = read_vec3("rotation", cam.rotation);
        cam.fov = static_cast<float>(read_f64("fov", cam.fov));

        auto* surfTp = pos_map.find("outputSurface");
        if (!surfTp) surfTp = pos_map.find("surface");
        if (surfTp) {
            uintptr_t raw = 0;
            memcpy(&raw, src + surfTp->x, sizeof(raw));
            SDL_Surface* surf = reinterpret_cast<SDL_Surface*>(raw);
            if (surf && surf != cam.outputSurface) {
                if (cam.outputSurface && surf->format != cam.outputSurface->format) {
                    printf("WriteCamera ERROR: surface pixel format doesn't match\n");
                } else {
                    if (!cam.outputSurface || surf->w != cam.outputSurface->w || surf->h != cam.outputSurface->h) {
                        float* depth = new float[static_cast<size_t>(surf->w) * static_cast<size_t>(surf->h)]();
                        delete[] cam.depthBuffer;
                        cam.depthBuffer = depth;
                    }
                    cam.outputSurface = surf;
                }
            }
        }

        if (auto* tp = pos_map.find("name")) {
            std::string newName = ExtractScriptString(src + tp->x);
            if (!newName.empty()) cam.name = newName;
        }

        return dummy;
    }
    inline static Object (*WriteCameraHandlerF)(Interpreter *vm, Object *x, size_t n) = WriteCameraHandler;

    static void ApplyScriptVertexToPhysical(Interpreter *vm, Object &vertObj, PhysicalVertex &vert) {
        if (!vm || !vertObj.value) return;
        if (vertObj.type.type < 0 || static_cast<size_t>(vertObj.type.type) >= vm->T_array.size()) return;

        auto& pos_map = vm->T_array[vertObj.type.type].positions;
        char* vertex_ptr = static_cast<char*>(vertObj.value);

        uintptr_t surface_raw = 0;
        if (auto* tp = pos_map.find("surface")) {
            if (tp->x >= 0) memcpy(&surface_raw, vertex_ptr + tp->x, sizeof(uintptr_t));
        } else {
            printf("ERROR\n");
        }
        vert.surface = reinterpret_cast<SDL_Surface*>(surface_raw);

        auto get_interpreter_double = [&](const std::string& key, size_t offset_multiplier = 0) {
            double d = 0.0;
            if (auto* tp = pos_map.find(key)) {
                if (tp->x >= 0) memcpy(&d, vertex_ptr + tp->x + offset_multiplier, sizeof(double));
            } else {
                printf("ERROR\n");
            }
            return d;
        };

        vert.position.x = static_cast<float>(get_interpreter_double("position", 0));
        vert.position.y = static_cast<float>(get_interpreter_double("position", sizeof(double)));
        vert.position.z = static_cast<float>(get_interpreter_double("position", sizeof(double) * 2));
        vert.prevPosition = vert.position;

        vert.UV.x = static_cast<float>(get_interpreter_double("UV", 0));
        vert.UV.y = static_cast<float>(get_interpreter_double("UV", sizeof(double)));

        vert.velocity.x = static_cast<float>(get_interpreter_double("velocity", 0));
        vert.velocity.y = static_cast<float>(get_interpreter_double("velocity", sizeof(double)));
        vert.velocity.z = static_cast<float>(get_interpreter_double("velocity", sizeof(double) * 2));

        vert.mass = static_cast<float>(get_interpreter_double("mass"));
        vert.invMass = (vert.mass != 0.0f) ? (1.0f / vert.mass) : 0.0f;
        vert.friction = static_cast<float>(get_interpreter_double("friction"));
        vert.restitution = static_cast<float>(get_interpreter_double("restitution"));
        vert.flammability = static_cast<float>(get_interpreter_double("flammability"));
    }

    struct ScriptContactSnapshot {
        long long id1;
        long long id2;
        glm::vec3 position;
        double uv[3];
    };

    static inline void CollectContactsForID(long long inputID, std::vector<ScriptContactSnapshot>& outContacts) {
        outContacts.clear();
        for (const auto& m : meshs) {
            for (const auto& c : m.contacts) {
                glm::vec3 interpPos{0.0f};
                if (c.tri0 && c.tri1 && c.tri2) {
                    interpPos = c.u * c.tri0->position + c.v * c.tri1->position + c.w * c.tri2->position;
                }

                ScriptContactSnapshot snap{};
                snap.id1 = inputID;
                snap.id2 = static_cast<long long>(c.ID);
                snap.position = interpPos;
                snap.uv[0] = 0.0;
                snap.uv[1] = 0.0;
                snap.uv[2] = 0.0;
                if (c.vertex) {
                    snap.uv[0] = static_cast<double>(c.vertex->UV.x);
                    snap.uv[1] = static_cast<double>(c.vertex->UV.y);
                }
                outContacts.push_back(snap);
            }
        }
    }

    static inline Object GetContactAmountHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 1 || !x[0].value) {
            return dummy;
        }

        long long inputID = 0;
        memcpy(&inputID, x[0].value, sizeof(long long));

        std::vector<ScriptContactSnapshot> contacts;
        CollectContactsForID(inputID, contacts);
        long long result = static_cast<long long>(contacts.size());

        Object newObj = { {INT_T, {}}, vm->cache + vm->cache_ptr };
        newObj.srcPos = x[0].srcPos;
        vm->InitializeObjectFunctionPointers(vm, &newObj);
        memcpy(vm->cache + vm->cache_ptr, &result, sizeof(long long));
        vm->cache_ptr += sizeof(long long);
        return newObj;
    }
    inline static Object (*GetContactAmountHandlerF)(Interpreter *vm, Object *x, size_t n) = GetContactAmountHandler;

    static inline Object ReadContactHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 2 || !x[0].value || !x[1].value) {
            return dummy;
        }
        long long inputID = 0;
        long long index = 0;
        memcpy(&inputID, x[0].value, sizeof(long long));
        memcpy(&index, x[1].value, sizeof(long long));

        auto it = vm->scope[0].map.find("readContact(INT_T, INT_T, )");
        if (it == vm->scope[0].map.end()) {
            printf("readContact ERROR: signature not found in scope\n");
            return dummy;
        }

        Type retval = it->second.type;
        if (!retval.declarator.empty()) retval.declarator.pop_back();

        if (retval.type < 0 || static_cast<size_t>(retval.type) >= vm->T_array.size()) {
            printf("readContact ERROR: invalid Contact type index %d\n", retval.type);
            return dummy;
        }

        std::vector<ScriptContactSnapshot> contacts;
        CollectContactsForID(inputID, contacts);

        if (index < 0 || static_cast<size_t>(index) >= contacts.size()) {
            printf("readContact ERROR: index %lld out of range (count=%zu)\n", index, contacts.size());
            return dummy;
        }

        const ScriptContactSnapshot& snap = contacts[static_cast<size_t>(index)];
        long long sz = vm->GetSizeOf(retval);
        if (sz <= 0) {
            printf("readContact ERROR: invalid Contact size %lld\n", sz);
            return dummy;
        }

        Object newObj = { retval, vm->cache + vm->cache_ptr };
        newObj.srcPos = x[0].srcPos;
        vm->InitializeObjectFunctionPointers(vm, &newObj);

        auto& pos_map = vm->T_array[retval.type].positions;
        char* dest_ptr = reinterpret_cast<char*>(vm->cache + vm->cache_ptr);
        memset(dest_ptr, 0, static_cast<size_t>(sz));

        auto write_i64 = [&](const std::string& key, long long v) {
            if (auto* tp = pos_map.find(key)) {
                if (tp->x >= 0 && static_cast<size_t>(tp->x) + sizeof(long long) <= static_cast<size_t>(sz)) {
                    memcpy(dest_ptr + tp->x, &v, sizeof(long long));
                }
            } else {
                printf("readContact ERROR: missing key '%s'\n", key.c_str());
            }
        };

        auto write_f64 = [&](const std::string& key, double v, size_t byteOff = 0) {
            if (auto* tp = pos_map.find(key)) {
                if (tp->x >= 0 && static_cast<size_t>(tp->x) + byteOff + sizeof(double) <= static_cast<size_t>(sz)) {
                    memcpy(dest_ptr + tp->x + byteOff, &v, sizeof(double));
                }
            } else {
                printf("readContact ERROR: missing key '%s'\n", key.c_str());
            }
        };

        write_i64("ID_1", snap.id1);
        write_i64("ID_2", snap.id2);

        write_f64("position", static_cast<double>(snap.position.x), 0);
        write_f64("position", static_cast<double>(snap.position.y), sizeof(double));
        write_f64("position", static_cast<double>(snap.position.z), sizeof(double) * 2);

        write_f64("UV", snap.uv[0], 0);
        write_f64("UV", snap.uv[1], sizeof(double));
        write_f64("UV", snap.uv[2], sizeof(double) * 2);

        vm->cache_ptr += sz;
        return newObj;
    }
    inline static Object (*ReadContactHandlerF)(Interpreter *vm, Object *x, size_t n) = ReadContactHandler;

    static inline Object DeleteHandle(Interpreter *vm, Object *x, size_t n) {
        if (!x || n < 1 || !x[0].value) return dummy;
        long long handle = 0;
        memcpy(&handle, x[0].value, sizeof(long long));

        for (size_t i = 0; i < meshs.size(); ++i) {
            if (meshs[i].ID == handle) {
                if (activeSelection.type == SELECT_MESH) {
                    if (activeSelection.index == static_cast<int>(i)) activeSelection.Clear();
                    else if (activeSelection.index > static_cast<int>(i)) activeSelection.index--;
                }
                meshs.erase(meshs.begin() + i);
                return dummy;
            }
        }

        for (size_t i = 0; i < body.size(); ++i) {
            if (body[i].ID == handle) {
                if (activeSelection.type == SELECT_BODY) {
                    if (activeSelection.index == static_cast<int>(i)) activeSelection.Clear();
                    else if (activeSelection.index > static_cast<int>(i)) activeSelection.index--;
                }
                body.erase(body.begin() + i);
                return dummy;
            }
        }

        if (handle >= 0 && static_cast<size_t>(handle) < ropePairs.size()) {
            ropePairs.erase(ropePairs.begin() + static_cast<size_t>(handle));
            return dummy;
        }

        return dummy;
    }
    inline static Object (*DeleteHandleF)(Interpreter *vm, Object *x, size_t n) = DeleteHandle;

    static inline Object DeleteRopeHandler(Interpreter *vm, Object *x, size_t n) {
        if (!x || n < 1 || !x[0].value) return dummy;
        long long idx = 0;
        memcpy(&idx, x[0].value, sizeof(long long));
        if (idx >= 0 && static_cast<size_t>(idx) < ropePairs.size()) {
            ropePairs.erase(ropePairs.begin() + static_cast<size_t>(idx));
        }
        return dummy;
    }
    inline static Object (*DeleteRopeHandlerF)(Interpreter *vm, Object *x, size_t n) = DeleteRopeHandler;

    static inline Object GetRopeCountHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm) return dummy;
        long long result = static_cast<long long>(ropePairs.size());
        Object newObj = { {INT_T, {}}, vm->cache + vm->cache_ptr };
        newObj.srcPos = dummy.srcPos;
        vm->InitializeObjectFunctionPointers(vm, &newObj);
        memcpy(vm->cache + vm->cache_ptr, &result, sizeof(long long));
        vm->cache_ptr += sizeof(long long);
        return newObj;
    }
    inline static Object (*GetRopeCountHandlerF)(Interpreter *vm, Object *x, size_t n) = GetRopeCountHandler;

    static inline Object GetFireCountHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm) return dummy;
        long long result = static_cast<long long>(fires.size());
        Object newObj = { {INT_T, {}}, vm->cache + vm->cache_ptr };
        newObj.srcPos = dummy.srcPos;
        vm->InitializeObjectFunctionPointers(vm, &newObj);
        memcpy(vm->cache + vm->cache_ptr, &result, sizeof(long long));
        vm->cache_ptr += sizeof(long long);
        return newObj;
    }
    inline static Object (*GetFireCountHandlerF)(Interpreter *vm, Object *x, size_t n) = GetFireCountHandler;

    static inline Object NewFireHandler(Interpreter *vm, Object *x, size_t n) {
        fires.emplace_back();
        return dummy;
    }
    inline static Object (*NewFireHandlerF)(Interpreter *vm, Object *x, size_t n) = NewFireHandler;

    static inline Object ReadFireHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 1 || !x[0].value) {
            return dummy;
        }

        long long idx = 0;
        memcpy(&idx, x[0].value, sizeof(long long));

        auto it = vm->scope[0].map.find("ReadFire(INT_T, )");
        if (it == vm->scope[0].map.end()) {
            printf("ReadFire ERROR: signature not found in scope\n");
            return dummy;
        }

        Type retval = it->second.type;
        if (!retval.declarator.empty()) retval.declarator.pop_back();

        if (retval.type < 0 || static_cast<size_t>(retval.type) >= vm->T_array.size()) {
            printf("ReadFire ERROR: invalid Fire type index %d\n", retval.type);
            return dummy;
        }

        if (idx < 0 || static_cast<size_t>(idx) >= fires.size()) {
            printf("ReadFire ERROR: index %lld out of range (count=%zu)\n", idx, fires.size());
            return dummy;
        }

        const Fire& f = fires[static_cast<size_t>(idx)];
        long long sz = vm->GetSizeOf(retval);
        if (sz <= 0) {
            printf("ReadFire ERROR: invalid Fire size %lld\n", sz);
            return dummy;
        }

        Object newObj = { retval, vm->cache + vm->cache_ptr };
        newObj.srcPos = x[0].srcPos;
        vm->InitializeObjectFunctionPointers(vm, &newObj);

        auto& pos_map = vm->T_array[retval.type].positions;
        char* dest_ptr = reinterpret_cast<char*>(vm->cache + vm->cache_ptr);
        memset(dest_ptr, 0, static_cast<size_t>(sz));

        auto write_f64 = [&](const std::string& key, double v, size_t byteOff = 0) {
            if (auto* tp = pos_map.find(key)) {
                if (tp->x >= 0 && static_cast<size_t>(tp->x) + byteOff + sizeof(double) <= static_cast<size_t>(sz)) {
                    memcpy(dest_ptr + tp->x + byteOff, &v, sizeof(double));
                }
            } else {
                printf("ReadFire ERROR: missing key '%s'\n", key.c_str());
            }
        };

        auto write_i64 = [&](const std::string& key, long long v) {
            if (auto* tp = pos_map.find(key)) {
                if (tp->x >= 0 && static_cast<size_t>(tp->x) + sizeof(long long) <= static_cast<size_t>(sz)) {
                    memcpy(dest_ptr + tp->x, &v, sizeof(long long));
                }
            } else {
                printf("ReadFire ERROR: missing key '%s'\n", key.c_str());
            }
        };

        auto write_vec3 = [&](const std::string& key, const glm::vec3& v) {
            write_f64(key, static_cast<double>(v.x), 0);
            write_f64(key, static_cast<double>(v.y), sizeof(double));
            write_f64(key, static_cast<double>(v.z), sizeof(double) * 2);
        };

        write_vec3("position", f.position);
        write_vec3("velocity", f.velocity);
        write_vec3("OGpos", f.OGpos);
        write_f64("radius", static_cast<double>(f.radius));
        write_f64("life", static_cast<double>(f.life));
        write_f64("restitution", static_cast<double>(f.restitution));
        write_i64("doubleme", static_cast<long long>(f.doubleme));

        vm->cache_ptr += sz;
        return newObj;
    }
    inline static Object (*ReadFireHandlerF)(Interpreter *vm, Object *x, size_t n) = ReadFireHandler;

    static inline Object WriteFireHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 2 || !x[0].value || !x[1].value) {
            return dummy;
        }

        long long idx = 0;
        memcpy(&idx, x[0].value, sizeof(long long));

        if (idx < 0 || static_cast<size_t>(idx) >= fires.size()) {
            printf("WriteFire ERROR: index %lld out of range (count=%zu)\n", idx, fires.size());
            return dummy;
        }

        if (x[1].type.type < 0 || static_cast<size_t>(x[1].type.type) >= vm->T_array.size()) {
            printf("WriteFire ERROR: invalid Fire type index %d\n", x[1].type.type);
            return dummy;
        }

        auto& pos_map = vm->T_array[x[1].type.type].positions;
        char* src_ptr = static_cast<char*>(x[1].value);
        Fire& f = fires[static_cast<size_t>(idx)];

        auto read_f64 = [&](const std::string& key, double fallback, size_t byteOff = 0) -> double {
            double v = fallback;
            if (auto* tp = pos_map.find(key)) {
                if (tp->x >= 0) memcpy(&v, src_ptr + tp->x + byteOff, sizeof(double));
            } else {
                printf("WriteFire ERROR: missing key '%s'\n", key.c_str());
            }
            return v;
        };

        auto read_i64 = [&](const std::string& key, long long fallback) -> long long {
            long long v = fallback;
            if (auto* tp = pos_map.find(key)) {
                if (tp->x >= 0) memcpy(&v, src_ptr + tp->x, sizeof(long long));
            } else {
                printf("WriteFire ERROR: missing key '%s'\n", key.c_str());
            }
            return v;
        };

        auto read_vec3 = [&](const std::string& key, const glm::vec3& fallback) -> glm::vec3 {
            return glm::vec3(
                static_cast<float>(read_f64(key, fallback.x, 0)),
                static_cast<float>(read_f64(key, fallback.y, sizeof(double))),
                static_cast<float>(read_f64(key, fallback.z, sizeof(double) * 2))
            );
        };

        f.position = read_vec3("position", f.position);
        f.velocity = read_vec3("velocity", f.velocity);
        f.OGpos = read_vec3("OGpos", f.OGpos);
        f.radius = static_cast<float>(read_f64("radius", f.radius));
        f.life = static_cast<float>(read_f64("life", f.life));
        f.restitution = static_cast<float>(read_f64("restitution", f.restitution));
        f.doubleme = static_cast<int>(read_i64("doubleme", f.doubleme));

        return dummy;
    }
    inline static Object (*WriteFireHandlerF)(Interpreter *vm, Object *x, size_t n) = WriteFireHandler;

    static inline Object RopeAddHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 1 || !x[0].value) return dummy;
        if (x[0].type.type < 0 || static_cast<size_t>(x[0].type.type) >= vm->T_array.size()) return dummy;

        auto& pos_map = vm->T_array[x[0].type.type].positions;
        char* ptr = static_cast<char*>(x[0].value);

        auto get_long = [&](const std::string& key) -> long long {
            long long v = -1;
            if (auto* tp = pos_map.find(key)) {
                if (tp->x >= 0) memcpy(&v, ptr + tp->x, sizeof(long long));
            }
            return v;
        };
        auto get_double = [&](const std::string& key) -> double {
            double v = 0.0;
            if (auto* tp = pos_map.find(key)) {
                if (tp->x >= 0) memcpy(&v, ptr + tp->x, sizeof(double));
            }
            return v;
        };

        int a = static_cast<int>(get_long("A"));
        int b = static_cast<int>(get_long("B"));
        float stiff = static_cast<float>(get_double("stiff"));
        float damp = static_cast<float>(get_double("damp"));
        float rest = static_cast<float>(get_double("rest"));

        ropePairs.push_back(Rope{std::pair<int, int>(a, b), stiff, damp, rest});
        return dummy;
    }
    inline static Object (*RopeAddHandlerF)(Interpreter *vm, Object *x, size_t n) = RopeAddHandler;

    static inline Object ReadRopeHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 1 || !x[0].value) return dummy;
        long long idx = 0;
        memcpy(&idx, x[0].value, sizeof(long long));

        auto it = vm->scope[0].map.find("ReadRope(INT_T, )");
        if (it == vm->scope[0].map.end()) return dummy;

        Type retval = it->second.type;
        if (!retval.declarator.empty()) retval.declarator.pop_back();
        if (retval.type < 0 || static_cast<size_t>(retval.type) >= vm->T_array.size()) return dummy;

        if (idx < 0 || static_cast<size_t>(idx) >= ropePairs.size()) {
            printf("Index out of range\n");
            return dummy;
        }

        const Rope& r = ropePairs[static_cast<size_t>(idx)];
        long long sz = vm->GetSizeOf(retval);
        if (sz <= 0) return dummy;

        Object newObj = { retval, vm->cache + vm->cache_ptr };
        newObj.srcPos = x[0].srcPos;
        vm->InitializeObjectFunctionPointers(vm, &newObj);

        auto& pos_map = vm->T_array[retval.type].positions;
        char* dest_ptr = reinterpret_cast<char*>(vm->cache + vm->cache_ptr);
        memset(dest_ptr, 0, static_cast<size_t>(sz));

        auto set_long = [&](const std::string& key, long long l_val) {
            if (auto* tp = pos_map.find(key)) {
                if (tp->x >= 0 && static_cast<size_t>(tp->x) + sizeof(long long) <= static_cast<size_t>(sz)) {
                    memcpy(dest_ptr + tp->x, &l_val, sizeof(long long));
                }
            }
        };
        auto set_double = [&](const std::string& key, double d_val) {
            if (auto* tp = pos_map.find(key)) {
                if (tp->x >= 0 && static_cast<size_t>(tp->x) + sizeof(double) <= static_cast<size_t>(sz)) {
                    memcpy(dest_ptr + tp->x, &d_val, sizeof(double));
                }
            }
        };

        set_long("A", r.ids.first);
        set_long("B", r.ids.second);
        set_double("stiff", static_cast<double>(r.stiffness));
        set_double("damp", static_cast<double>(r.damping));
        set_double("rest", static_cast<double>(r.restLength));

        vm->cache_ptr += sz;
        return newObj;
    }
    inline static Object (*ReadRopeHandlerF)(Interpreter *vm, Object *x, size_t n) = ReadRopeHandler;

    static inline Object WriteRopeHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 2 || !x[0].value || !x[1].value) return dummy;
        long long idx = 0;
        memcpy(&idx, x[0].value, sizeof(long long));

        if (idx < 0 || static_cast<size_t>(idx) >= ropePairs.size()) {
            return dummy;
        }
        if (x[1].type.type < 0 || static_cast<size_t>(x[1].type.type) >= vm->T_array.size()) {
            return dummy;
        }

        auto& pos_map = vm->T_array[x[1].type.type].positions;
        char* ptr = static_cast<char*>(x[1].value);

        auto get_long = [&](const std::string& key) -> long long {
            long long v = 0;
            if (auto* tp = pos_map.find(key)) {
                if (tp->x >= 0) memcpy(&v, ptr + tp->x, sizeof(long long));
            }
            return v;
        };
        auto get_double = [&](const std::string& key) -> double {
            double v = 0.0;
            if (auto* tp = pos_map.find(key)) {
                if (tp->x >= 0) memcpy(&v, ptr + tp->x, sizeof(double));
            }
            return v;
        };

        Rope& r = ropePairs[static_cast<size_t>(idx)];
        r.ids.first = static_cast<int>(get_long("A"));
        r.ids.second = static_cast<int>(get_long("B"));
        r.stiffness = static_cast<float>(get_double("stiff"));
        r.damping = static_cast<float>(get_double("damp"));
        r.restLength = static_cast<float>(get_double("rest"));
        return dummy;
    }
    inline static Object (*WriteRopeHandlerF)(Interpreter *vm, Object *x, size_t n) = WriteRopeHandler;

    static inline Object LoadSurfaceHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 1 || !x[0].value) return dummy;
        View str_view{};
        memcpy(&str_view, x[0].value, sizeof(View));
        std::string path((str_view.ptr && str_view.size > 0) ? static_cast<char*>(str_view.ptr) : "", str_view.size);

        SDL_Surface* surf = !path.empty() ? IMG_Load(path.c_str()) : nullptr;
        uintptr_t ptr_val = reinterpret_cast<uintptr_t>(surf);

        Type retType = x[0].type;
        retType.type = INT_T;
        retType.declarator = {{POINTER}};

        Object newObj = { retType, vm->cache + vm->cache_ptr };
        newObj.srcPos = x[0].srcPos;
        vm->InitializeObjectFunctionPointers(vm, &newObj);
        memcpy(vm->cache + vm->cache_ptr, &ptr_val, sizeof(uintptr_t));
        vm->cache_ptr += sizeof(uintptr_t);
        return newObj;
    }
    inline static Object (*LoadSurfaceHandlerF)(Interpreter *vm, Object *x, size_t n) = LoadSurfaceHandler;

    static inline Object GetTriangleCountHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 1 || !x[0].value) return dummy;
        long long meshID = 0;
        memcpy(&meshID, x[0].value, sizeof(long long));

        for (const auto& m : meshs) {
            if (m.ID == meshID) {
                long long result = static_cast<long long>(m.triangles.size());
                Object newObj = { {INT_T, {}}, vm->cache + vm->cache_ptr };
                newObj.srcPos = x[0].srcPos;
                vm->InitializeObjectFunctionPointers(vm, &newObj);
                memcpy(vm->cache + vm->cache_ptr, &result, sizeof(long long));
                vm->cache_ptr += sizeof(long long);
                return newObj;
            }
        }
        printf("GetTriangleCount ERROR: invalid mesh handle %lld\n", meshID);
        return dummy;
    }
    inline static Object (*GetTriangleCountHandlerF)(Interpreter *vm, Object *x, size_t n) = GetTriangleCountHandler;

    static inline Object ReadTriangleHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 2 || !x[0].value || !x[1].value) return dummy;
        long long meshID = 0, index = 0;
        memcpy(&meshID, x[0].value, sizeof(long long));
        memcpy(&index, x[1].value, sizeof(long long));

        for (const auto& m : meshs) {
            if (m.ID == meshID) {
                if (index < 0 || static_cast<size_t>(index) >= m.triangles.size()) {
                    printf("ReadTriangle ERROR: index %lld out of range (count=%zu)\n", index, m.triangles.size());
                    return dummy;
                }

                const TriangleFace& tri = m.triangles[static_cast<size_t>(index)];
                // Replace .v0/.v1/.v2 if TriangleFace in lib/mod.cpp uses different field names
                long long indices[3] = {
                    static_cast<long long>(tri.v0),
                    static_cast<long long>(tri.v1),
                    static_cast<long long>(tri.v2)
                };

                constexpr size_t triBytes = sizeof(long long) * 3;
                Object newObj = { {INT_T, {{ARRAY, 3}}}, vm->cache + vm->cache_ptr };
                newObj.srcPos = x[0].srcPos;
                vm->InitializeObjectFunctionPointers(vm, &newObj);
                memcpy(vm->cache + vm->cache_ptr, indices, triBytes);
                vm->cache_ptr += triBytes;
                return newObj;
            }
        }
        printf("ReadTriangle ERROR: invalid mesh handle %lld\n", meshID);
        return dummy;
    }
    inline static Object (*ReadTriangleHandlerF)(Interpreter *vm, Object *x, size_t n) = ReadTriangleHandler;

    static inline Object WriteTriangleHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 3 || !x[0].value || !x[1].value || !x[2].value) return dummy;
        long long meshID = 0, index = 0;
        memcpy(&meshID, x[0].value, sizeof(long long));
        memcpy(&index, x[1].value, sizeof(long long));

        long long indices[3] = {0, 0, 0};
        memcpy(indices, x[2].value, sizeof(long long) * 3);

        for (auto& m : meshs) {
            if (m.ID == meshID) {
                if (index < 0 || static_cast<size_t>(index) >= m.triangles.size()) {
                    printf("WriteTriangle ERROR: index %lld out of range (count=%zu)\n", index, m.triangles.size());
                    return dummy;
                }
                if (indices[0] < 0 || static_cast<size_t>(indices[0]) >= m.vertices.size() ||
                    indices[1] < 0 || static_cast<size_t>(indices[1]) >= m.vertices.size() ||
                    indices[2] < 0 || static_cast<size_t>(indices[2]) >= m.vertices.size()) {
                    printf("WriteTriangle ERROR: vertex index out of range for mesh %lld\n", meshID);
                    return dummy;
                }

                TriangleFace& tri = m.triangles[static_cast<size_t>(index)];
                tri.v0 = static_cast<int>(indices[0]);
                tri.v1 = static_cast<int>(indices[1]);
                tri.v2 = static_cast<int>(indices[2]);
                m.RecalculateBounds();
                return dummy;
            }
        }
        printf("WriteTriangle ERROR: invalid mesh handle %lld\n", meshID);
        return dummy;
    }
    inline static Object (*WriteTriangleHandlerF)(Interpreter *vm, Object *x, size_t n) = WriteTriangleHandler;

    static inline Object AddMeshHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 3 || !x[0].value || !x[1].value || !x[2].value) return dummy;
        View vView{}, cView{}, tView{};
        memcpy(&vView, x[0].value, sizeof(View));
        memcpy(&cView, x[1].value, sizeof(View));
        memcpy(&tView, x[2].value, sizeof(View));

        PhysicalMesh newMesh;

        Type vElemType = x[0].type;
        if (!vElemType.declarator.empty()) vElemType.declarator.pop_back();
        size_t vElemSize = vm->GetSizeOf(vElemType);
        size_t vCount = (vElemSize > 0 && vView.ptr) ? (vView.size / vElemSize) : 0;

        for (size_t i = 0; i < vCount; ++i) {
            Object vObj = { vElemType, static_cast<char*>(vView.ptr) + i * vElemSize };
            PhysicalVertex pv{};
            ApplyScriptVertexToPhysical(vm, vObj, pv);
            newMesh.vertices.push_back(pv);
        }

        Type cElemType = x[1].type;
        if (!cElemType.declarator.empty()) cElemType.declarator.pop_back();
        size_t cElemSize = vm->GetSizeOf(cElemType);
        size_t cCount = (cElemSize > 0 && cView.ptr) ? (cView.size / cElemSize) : 0;

        if (cElemType.type >= 0 && static_cast<size_t>(cElemType.type) < vm->T_array.size()) {
            auto& c_pos = vm->T_array[cElemType.type].positions;
            for (size_t i = 0; i < cCount; ++i) {
                char* cPtr = static_cast<char*>(cView.ptr) + i * cElemSize;
                long long ia = 0, ib = 0;
                double rest = 0.0, stiff = 10.0, damp = 0.3;
                if (auto* tp = c_pos.find("indexA")) {
                    if (tp->x >= 0 && static_cast<size_t>(tp->x) + sizeof(long long) <= cElemSize)
                        memcpy(&ia, cPtr + tp->x, sizeof(long long));
                }
                if (auto* tp = c_pos.find("indexB")) {
                    if (tp->x >= 0 && static_cast<size_t>(tp->x) + sizeof(long long) <= cElemSize)
                        memcpy(&ib, cPtr + tp->x, sizeof(long long));
                }
                if (auto* tp = c_pos.find("restLength")) {
                    if (tp->x >= 0 && static_cast<size_t>(tp->x) + sizeof(double) <= cElemSize)
                        memcpy(&rest, cPtr + tp->x, sizeof(double));
                }
                if (auto* tp = c_pos.find("stiffness")) {
                    if (tp->x >= 0 && static_cast<size_t>(tp->x) + sizeof(double) <= cElemSize)
                        memcpy(&stiff, cPtr + tp->x, sizeof(double));
                }
                if (auto* tp = c_pos.find("damping")) {
                    if (tp->x >= 0 && static_cast<size_t>(tp->x) + sizeof(double) <= cElemSize)
                        memcpy(&damp, cPtr + tp->x, sizeof(double));
                }

                DistanceConstraint dc{};
                dc.indexA = static_cast<int>(ia);
                dc.indexB = static_cast<int>(ib);
                dc.restLength = static_cast<float>(rest);
                dc.stiffness = static_cast<float>(stiff);
                dc.damping = static_cast<float>(damp);
                dc.lambda = 0.0f;
                newMesh.constraints.push_back(dc);
            }
        }

        size_t triElemSize = sizeof(long long) * 3;
        size_t tCount = (tView.ptr && triElemSize > 0) ? (tView.size / triElemSize) : 0;
        for (size_t i = 0; i < tCount; ++i) {
            long long idx3[3] = {0, 0, 0};
            memcpy(idx3, static_cast<char*>(tView.ptr) + i * triElemSize, triElemSize);
            newMesh.triangles.push_back(TriangleFace{
                static_cast<int>(idx3[0]),
                static_cast<int>(idx3[1]),
                static_cast<int>(idx3[2]),
                0.0f
            });
        }

        newMesh.InitialVertices = newMesh.vertices;
        newMesh.RecalculateBounds();
        k1++;
        sID++;
        long long assignedID = sID;
        newMesh.ID = static_cast<int>(assignedID);
        meshs.push_back(std::move(newMesh));

        Object newObj = { {INT_T, {}}, vm->cache + vm->cache_ptr };
        newObj.srcPos = x[0].srcPos;
        vm->InitializeObjectFunctionPointers(vm, &newObj);
        memcpy(vm->cache + vm->cache_ptr, &assignedID, sizeof(long long));
        vm->cache_ptr += sizeof(long long);
        return newObj;
    }
    inline static Object (*AddMeshHandlerF)(Interpreter *vm, Object *x, size_t n) = AddMeshHandler;

    static inline Object PushPopupHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 4 || !x[0].value || !x[1].value || !x[2].value || !x[3].value) return dummy;
        long long x_val = 0, y_val = 0, w_val = 0, h_val = 0;
        memcpy(&x_val, x[0].value, sizeof(long long));
        memcpy(&y_val, x[1].value, sizeof(long long));
        memcpy(&w_val, x[2].value, sizeof(long long));
        memcpy(&h_val, x[3].value, sizeof(long long));

        void *bgbuf = vm->scope[0].map["style_background"].value;
        void *fgbuf = vm->scope[0].map["style_foreground"].value;
        void *pbuf = vm->scope[0].map["style_pressed"].value;

        long long bgc[4]{0};
        long long fgc[4]{0};
        long long pgc[4]{0};
        if (bgbuf) memcpy(bgc, bgbuf, sizeof(bgc));
        if (fgbuf) memcpy(fgc, fgbuf, sizeof(fgc));
        if (pbuf) memcpy(pgc, pbuf, sizeof(pgc));
        background_color_var.r = static_cast<Uint8>(bgc[3]);
        background_color_var.g = static_cast<Uint8>(bgc[2]);
        background_color_var.b = static_cast<Uint8>(bgc[1]);
        background_color_var.a = static_cast<Uint8>(bgc[0]);

        foreground_color_var.r = static_cast<Uint8>(fgc[3]);
        foreground_color_var.g = static_cast<Uint8>(fgc[2]);
        foreground_color_var.b = static_cast<Uint8>(fgc[1]);
        foreground_color_var.a = static_cast<Uint8>(fgc[0]);

        pressed_color_var.r = static_cast<Uint8>(pgc[3]);
        pressed_color_var.g = static_cast<Uint8>(pgc[2]);
        pressed_color_var.b = static_cast<Uint8>(pgc[1]);
        pressed_color_var.a = static_cast<Uint8>(pgc[0]);

        long long sumX = 0, sumY = 0;
        for (auto& k : relatives) { sumX += k.x; sumY += k.y; }
        R_requests.push_back(
            Request{
                Request::POPUP, x_val + sumX, y_val + sumY, w_val, h_val, "", 0, 0, pressed_color_var, background_color_var, foreground_color_var
            }
        );

        relatives.push_back({x_val, y_val});
        return x[0];
    }

    static inline Object PopPopupHandler(Interpreter *vm, Object *x, size_t n) {
        if (!relatives.empty()) relatives.pop_back();
        return dummy;
    }

    static inline Object GetMeshArrayHandle(Interpreter *vm, Object *x, size_t n) {
        if (!vm) return dummy;
        unsigned char *res = meshs.empty() ? nullptr : new unsigned char[sizeof(long long) * meshs.size()];
        for (size_t i = 0; i < meshs.size(); ++i) {
            long long I = meshs[i].ID;
            memcpy(res + i * sizeof(long long), &I, sizeof(long long));
        }
        View view = { meshs.size() * sizeof(long long), res };

        Object newObj = { Type{INT_T, {{ARRAY}}}, vm->cache + vm->cache_ptr };
        newObj.srcPos = dummy.srcPos;
        vm->InitializeObjectFunctionPointers(vm, &newObj);
        memcpy(vm->cache + vm->cache_ptr, &view, sizeof(View));
        vm->cache_ptr += sizeof(View);
        return newObj;
    }

    static inline Object ReadMeshFlag(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 1 || !x[0].value) return dummy;
        long long val = 0;
        memcpy(&val, x[0].value, sizeof(long long));
        for (auto& m : meshs) {
            if (m.ID == val) {
                long long result = m.FLAGS;
                Object newObj = { {INT_T, {}}, vm->cache + vm->cache_ptr };
                newObj.srcPos = x[0].srcPos;
                vm->InitializeObjectFunctionPointers(vm, &newObj);
                memcpy(vm->cache + vm->cache_ptr, &result, sizeof(long long));
                vm->cache_ptr += sizeof(long long);
                return newObj;
            }
        }
        printf("Invalid Handle Fault");
        return dummy;
    }

    static inline Object ReadMeshVertex(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 2 || !x[0].value || !x[1].value) return dummy;
        long long val = 0, index = 0;
        memcpy(&val, x[0].value, sizeof(long long));
        memcpy(&index, x[1].value, sizeof(long long));

        auto it = vm->scope[0].map.find("ReadVertex(INT_T, INT_T, )");
        if (it == vm->scope[0].map.end()) return dummy;
        Type retval = it->second.type;
        if (!retval.declarator.empty()) retval.declarator.pop_back();
        if (retval.type < 0 || static_cast<size_t>(retval.type) >= vm->T_array.size()) return dummy;

        for (auto& m : meshs) {
            if (m.ID == val) {
                if (index < 0 || static_cast<size_t>(index) >= m.vertices.size()) {
                    printf("Index out of range");
                    return dummy;
                }
                PhysicalVertex &vert = m.vertices[static_cast<size_t>(index)];
                long long sz = vm->GetSizeOf(retval);
                if (sz <= 0) return dummy;

                Object newObj = { retval, vm->cache + vm->cache_ptr };
                newObj.srcPos = x[0].srcPos;
                vm->InitializeObjectFunctionPointers(vm, &newObj);

                auto& pos_map = vm->T_array[retval.type].positions;
                char* dest_ptr = reinterpret_cast<char*>(vm->cache + vm->cache_ptr);
                memset(dest_ptr, 0, static_cast<size_t>(sz));

                auto set_double = [&](const std::string& key, double d_val, size_t offset_multiplier = 0) {
                    if (auto* tp = pos_map.find(key)) {
                        if (tp->x >= 0 && static_cast<size_t>(tp->x) + offset_multiplier + sizeof(double) <= static_cast<size_t>(sz))
                            memcpy(dest_ptr + tp->x + offset_multiplier, &d_val, sizeof(double));
                    } else {
                        printf("ERROR");
                    }
                };

                auto set_long = [&](const std::string& key, long long *l_val) {
                    if (auto* tp = pos_map.find(key)) {
                        if (tp->x >= 0 && static_cast<size_t>(tp->x) + sizeof(long long *) <= static_cast<size_t>(sz))
                            memcpy(dest_ptr + tp->x, &l_val, sizeof(long long *));
                    } else {
                        printf("ERROR");
                    }
                };

                set_double("position", static_cast<double>(vert.position.x), 0);
                set_double("position", static_cast<double>(vert.position.y), sizeof(double));
                set_double("position", static_cast<double>(vert.position.z), sizeof(double) * 2);

                set_long("surface", reinterpret_cast<long long *>(vert.surface));

                set_double("UV", static_cast<double>(vert.UV.x), 0);
                set_double("UV", static_cast<double>(vert.UV.y), sizeof(double));

                set_double("velocity", static_cast<double>(vert.velocity.x), 0);
                set_double("velocity", static_cast<double>(vert.velocity.y), sizeof(double));
                set_double("velocity", static_cast<double>(vert.velocity.z), sizeof(double) * 2);

                set_double("mass", static_cast<double>(vert.mass));
                set_double("friction", static_cast<double>(vert.friction));
                set_double("restitution", static_cast<double>(vert.restitution));
                set_double("flammability", static_cast<double>(vert.flammability));

                vm->cache_ptr += sz;
                return newObj;
            }
        }
        printf("Invalid Handle Fault");
        return dummy;
    }

    static inline Object ReadInitialVertex(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 2 || !x[0].value || !x[1].value) return dummy;
        long long val = 0, index = 0;
        memcpy(&val, x[0].value, sizeof(long long));
        memcpy(&index, x[1].value, sizeof(long long));

        auto itInit = vm->scope[0].map.find("ReadInitialVertex(INT_T, INT_T, )");
        auto itVert = vm->scope[0].map.find("ReadVertex(INT_T, INT_T, )");
        if (itInit == vm->scope[0].map.end() && itVert == vm->scope[0].map.end()) return dummy;

        Type retval = (itInit != vm->scope[0].map.end()) ? itInit->second.type : itVert->second.type;
        if (retval.type == VOID_T && itVert != vm->scope[0].map.end()) {
            retval = itVert->second.type;
        }
        if (!retval.declarator.empty()) retval.declarator.pop_back();
        if (retval.type < 0 || static_cast<size_t>(retval.type) >= vm->T_array.size()) return dummy;

        for (auto& m : meshs) {
            if (m.ID == val) {
                if (index < 0 || static_cast<size_t>(index) >= m.InitialVertices.size()) {
                    printf("Index out of range");
                    return dummy;
                }
                PhysicalVertex &vert = m.InitialVertices[static_cast<size_t>(index)];
                long long sz = vm->GetSizeOf(retval);
                if (sz <= 0) return dummy;

                Object newObj = { retval, vm->cache + vm->cache_ptr };
                newObj.srcPos = x[0].srcPos;
                vm->InitializeObjectFunctionPointers(vm, &newObj);

                auto& pos_map = vm->T_array[retval.type].positions;
                char* dest_ptr = reinterpret_cast<char*>(vm->cache + vm->cache_ptr);
                memset(dest_ptr, 0, static_cast<size_t>(sz));

                auto set_double = [&](const std::string& key, double d_val, size_t offset_multiplier = 0) {
                    if (auto* tp = pos_map.find(key)) {
                        if (tp->x >= 0 && static_cast<size_t>(tp->x) + offset_multiplier + sizeof(double) <= static_cast<size_t>(sz))
                            memcpy(dest_ptr + tp->x + offset_multiplier, &d_val, sizeof(double));
                    } else {
                        printf("ERROR");
                    }
                };

                auto set_long = [&](const std::string& key, long long *l_val) {
                    if (auto* tp = pos_map.find(key)) {
                        if (tp->x >= 0 && static_cast<size_t>(tp->x) + sizeof(long long *) <= static_cast<size_t>(sz))
                            memcpy(dest_ptr + tp->x, &l_val, sizeof(long long *));
                    } else {
                        printf("ERROR");
                    }
                };

                set_double("position", static_cast<double>(vert.position.x), 0);
                set_double("position", static_cast<double>(vert.position.y), sizeof(double));
                set_double("position", static_cast<double>(vert.position.z), sizeof(double) * 2);

                set_long("surface", reinterpret_cast<long long *>(vert.surface));

                set_double("UV", static_cast<double>(vert.UV.x), 0);
                set_double("UV", static_cast<double>(vert.UV.y), sizeof(double));

                set_double("velocity", static_cast<double>(vert.velocity.x), 0);
                set_double("velocity", static_cast<double>(vert.velocity.y), sizeof(double));
                set_double("velocity", static_cast<double>(vert.velocity.z), sizeof(double) * 2);

                set_double("mass", static_cast<double>(vert.mass));
                set_double("friction", static_cast<double>(vert.friction));
                set_double("restitution", static_cast<double>(vert.restitution));
                set_double("flammability", static_cast<double>(vert.flammability));

                vm->cache_ptr += sz;
                return newObj;
            }
        }
        printf("Invalid Handle Fault");
        return dummy;
    }

    static inline Object WriteMeshVertex(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 3 || !x[0].value || !x[1].value || !x[2].value) return dummy;
        long long val = 0, index = 0;
        memcpy(&val, x[0].value, sizeof(long long));
        memcpy(&index, x[1].value, sizeof(long long));

        for (auto& m : meshs) {
            if (m.ID == val) {
                if (index >= 0 && static_cast<size_t>(index) < m.vertices.size()) {
                    ApplyScriptVertexToPhysical(vm, x[2], m.vertices[static_cast<size_t>(index)]);
                }
                break;
            }
        }
        return dummy;
    }

    static inline Object Ropefd(Interpreter *vm, Object *x, size_t n) {
        if (!x || n < 5 || !x[0].value || !x[1].value || !x[2].value || !x[3].value || !x[4].value) return dummy;
        long long a = 0, b = 0;
        memcpy(&a, x[0].value, sizeof(long long));
        memcpy(&b, x[1].value, sizeof(long long));

        double stiff = 0.0, damp = 0.0, dist = 0.0;
        memcpy(&stiff, x[2].value, sizeof(double));
        memcpy(&damp, x[3].value, sizeof(double));
        memcpy(&dist, x[4].value, sizeof(double));
        Rope rope = (Rope){(std::pair<int, int>{static_cast<int>(a), static_cast<int>(b)}), static_cast<float>(stiff), static_cast<float>(damp), static_cast<float>(dist)};
        ropePairs.push_back(rope);
        return dummy;
    }

    static inline Object WriteInitialVertex(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 3 || !x[0].value || !x[1].value || !x[2].value) return dummy;
        long long val = 0, index = 0;
        memcpy(&val, x[0].value, sizeof(long long));
        memcpy(&index, x[1].value, sizeof(long long));

        for (auto& m : meshs) {
            if (m.ID == val) {
                if (index >= 0 && static_cast<size_t>(index) < m.InitialVertices.size()) {
                    ApplyScriptVertexToPhysical(vm, x[2], m.InitialVertices[static_cast<size_t>(index)]);
                }
                break;
            }
        }
        return dummy;
    }

    inline static Object (*WriteMeshVertexF)(Interpreter *vm, Object *x, size_t n) = WriteMeshVertex;
    inline static Object (*WriteInitialVertexF)(Interpreter *vm, Object *x, size_t n) = WriteInitialVertex;
    inline static Object (*Ropefdf)(Interpreter *vm, Object *x, size_t n) = Ropefd;

    static inline Object GetVertexCount(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 1 || !x[0].value) return dummy;
        long long val = 0;
        memcpy(&val, x[0].value, sizeof(long long));
        for (auto& m : meshs) {
            if (m.ID == val) {
                long long result = static_cast<long long>(m.vertices.size());
                Object newObj = { {INT_T, {}}, vm->cache + vm->cache_ptr };
                newObj.srcPos = x[0].srcPos;
                vm->InitializeObjectFunctionPointers(vm, &newObj);
                memcpy(vm->cache + vm->cache_ptr, &result, sizeof(long long));
                vm->cache_ptr += sizeof(long long);
                return newObj;
            }
        }
        printf("Invalid Handle Fault");
        return dummy;
    }

    static inline Object Reset(Interpreter *vm, Object *x, size_t n) {
        if (!x || n < 1 || !x[0].value) return dummy;
        long long val = 0;
        memcpy(&val, x[0].value, sizeof(long long));

        SelectionType foundType = SELECT_NONE;
        int foundIdx = -1;

        for (size_t i = 0; i < meshs.size(); ++i) {
            if (meshs[i].ID == val) {
                foundType = SELECT_MESH;
                foundIdx = static_cast<int>(i);
                break;
            }
        }

        if (foundIdx == -1) {
            for (size_t i = 0; i < body.size(); ++i) {
                if (body[i].ID == val) {
                    foundType = SELECT_BODY;
                    foundIdx = static_cast<int>(i);
                    break;
                }
            }
        }

        if (foundIdx == -1) {
            printf("invalid handle fault\n");
            return dummy;
        }

        SelectedTarget prevSelection = activeSelection;
        activeSelection.type = foundType;
        activeSelection.index = foundIdx;

        ResetMesh(meshs, body);

        activeSelection = prevSelection;
        return dummy;
    }

    static inline Object GetDistanceConstraintCount(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 1 || !x[0].value) return dummy;
        long long val = 0;
        memcpy(&val, x[0].value, sizeof(long long));
        for (auto& m : meshs) {
            if (m.ID == val) {
                long long result = static_cast<long long>(m.constraints.size());
                Object newObj = { {INT_T, {}}, vm->cache + vm->cache_ptr };
                newObj.srcPos = x[0].srcPos;
                vm->InitializeObjectFunctionPointers(vm, &newObj);
                memcpy(vm->cache + vm->cache_ptr, &result, sizeof(long long));
                vm->cache_ptr += sizeof(long long);
                return newObj;
            }
        }
        printf("Invalid Handle Fault");
        return dummy;
    }

    static inline Object ReadDistanceConstraint(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 2 || !x[0].value || !x[1].value) return dummy;
        long long val = 0, index = 0;
        memcpy(&val, x[0].value, sizeof(long long));
        memcpy(&index, x[1].value, sizeof(long long));

        auto it = vm->scope[0].map.find("ReadDistanceConstraint(INT_T, INT_T, )");
        if (it == vm->scope[0].map.end()) return dummy;
        Type retval = it->second.type;
        if (!retval.declarator.empty()) retval.declarator.pop_back();
        if (retval.type < 0 || static_cast<size_t>(retval.type) >= vm->T_array.size()) return dummy;

        for (auto& m : meshs) {
            if (m.ID == val) {
                if (index < 0 || static_cast<size_t>(index) >= m.constraints.size()) {
                    printf("Index out of range");
                    return dummy;
                }
                DistanceConstraint &con = m.constraints[static_cast<size_t>(index)];
                long long sz = vm->GetSizeOf(retval);
                if (sz <= 0) return dummy;

                Object newObj = { retval, vm->cache + vm->cache_ptr };
                newObj.srcPos = x[0].srcPos;
                vm->InitializeObjectFunctionPointers(vm, &newObj);

                auto& pos_map = vm->T_array[retval.type].positions;
                char* dest_ptr = reinterpret_cast<char*>(vm->cache + vm->cache_ptr);
                memset(dest_ptr, 0, static_cast<size_t>(sz));

                auto set_double = [&](const std::string& key, double d_val) {
                    if (auto* tp = pos_map.find(key)) {
                        if (tp->x >= 0 && static_cast<size_t>(tp->x) + sizeof(double) <= static_cast<size_t>(sz))
                            memcpy(dest_ptr + tp->x, &d_val, sizeof(double));
                    } else {
                        printf("ERROR");
                    }
                };

                auto set_long = [&](const std::string& key, long long l_val) {
                    if (auto* tp = pos_map.find(key)) {
                        if (tp->x >= 0 && static_cast<size_t>(tp->x) + sizeof(long long) <= static_cast<size_t>(sz))
                            memcpy(dest_ptr + tp->x, &l_val, sizeof(long long));
                    } else {
                        printf("ERROR");
                    }
                };

                set_long("indexA", con.indexA);
                set_long("indexB", con.indexB);
                set_double("restLength", static_cast<double>(con.restLength));
                set_double("stiffness", static_cast<double>(con.stiffness));
                set_double("damping", static_cast<double>(con.damping));

                vm->cache_ptr += sz;
                return newObj;
            }
        }
        printf("Invalid Handle Fault");
        return dummy;
    }

    static inline Object WriteDistanceConstraint(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 3 || !x[0].value || !x[1].value || !x[2].value) return dummy;
        long long val = 0, index = 0;
        memcpy(&val, x[0].value, sizeof(long long));
        memcpy(&index, x[1].value, sizeof(long long));

        if (x[2].type.type < 0 || static_cast<size_t>(x[2].type.type) >= vm->T_array.size()) return dummy;

        auto& pos_map = vm->T_array[x[2].type.type].positions;
        char* constraint_ptr = static_cast<char*>(x[2].value);

        for (auto& m : meshs) {
            if (m.ID == val) {
                if (index >= 0 && static_cast<size_t>(index) < m.constraints.size()) {
                    DistanceConstraint &con = m.constraints[static_cast<size_t>(index)];

                    auto get_interpreter_long = [&](const std::string& key, long long fallback) {
                        long long l = fallback;
                        if (auto* tp = pos_map.find(key)) {
                            if (tp->x >= 0) memcpy(&l, constraint_ptr + tp->x, sizeof(long long));
                        } else {
                            printf("ERROR");
                        }
                        return l;
                    };

                    auto get_interpreter_double = [&](const std::string& key, double fallback) {
                        double d = fallback;
                        if (auto* tp = pos_map.find(key)) {
                            if (tp->x >= 0) memcpy(&d, constraint_ptr + tp->x, sizeof(double));
                        } else {
                            printf("ERROR");
                        }
                        return d;
                    };

                    con.indexA     = static_cast<int>(get_interpreter_long("indexA", con.indexA));
                    con.indexB     = static_cast<int>(get_interpreter_long("indexB", con.indexB));
                    con.restLength = static_cast<float>(get_interpreter_double("restLength", con.restLength));
                    con.stiffness  = static_cast<float>(get_interpreter_double("stiffness", con.stiffness));
                    con.damping    = static_cast<float>(get_interpreter_double("damping", con.damping));
                }
                break;
            }
        }
        return dummy;
    }

    inline static Object (*ResetF)(Interpreter *vm, Object *x, size_t n) = Reset;
    inline static Object (*GetDistanceConstraintCountF)(Interpreter *vm, Object *x, size_t n) = GetDistanceConstraintCount;
    inline static Object (*ReadDistanceConstraintF)(Interpreter *vm, Object *x, size_t n) = ReadDistanceConstraint;
    inline static Object (*WriteDistanceConstraintF)(Interpreter *vm, Object *x, size_t n) = WriteDistanceConstraint;

    static inline Object GetInitialVertexCount(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 1 || !x[0].value) return dummy;
        long long val = 0;
        memcpy(&val, x[0].value, sizeof(long long));
        for (auto& m : meshs) {
            if (m.ID == val) {
                long long result = static_cast<long long>(m.InitialVertices.size());
                Object newObj = { {INT_T, {}}, vm->cache + vm->cache_ptr };
                newObj.srcPos = x[0].srcPos;
                vm->InitializeObjectFunctionPointers(vm, &newObj);
                memcpy(vm->cache + vm->cache_ptr, &result, sizeof(long long));
                vm->cache_ptr += sizeof(long long);
                return newObj;
            }
        }
        printf("Invalid Handle Fault");
        return dummy;
    }

    static inline Object ReadMeshTime(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 1 || !x[0].value) return dummy;
        long long val = 0;
        memcpy(&val, x[0].value, sizeof(long long));
        for (auto& m : meshs) {
            if (m.ID == val) {
                double result = m.time;
                Object newObj = { {FLOAT_T, {}}, vm->cache + vm->cache_ptr };
                newObj.srcPos = x[0].srcPos;
                vm->InitializeObjectFunctionPointers(vm, &newObj);
                memcpy(vm->cache + vm->cache_ptr, &result, sizeof(double));
                vm->cache_ptr += sizeof(double);
                return newObj;
            }
        }
        printf("Invalid Handle Fault");
        return dummy;
    }

    static inline Object WriteMeshTime(Interpreter *vm, Object *x, size_t n) {
        if (!x || n < 2 || !x[0].value || !x[1].value) return dummy;
        long long val = 0;
        memcpy(&val, x[0].value, sizeof(long long));
        for (auto& m : meshs) {
            if (m.ID == val) {
                double time_val = 0.0;
                memcpy(&time_val, x[1].value, sizeof(double));
                m.time = static_cast<float>(time_val);
            }
        }
        return dummy;
    }

    static inline Object ReadMeshPower(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 1 || !x[0].value) return dummy;
        long long val = 0;
        memcpy(&val, x[0].value, sizeof(long long));
        for (auto& m : meshs) {
            if (m.ID == val) {
                double result = m.power;
                Object newObj = { {FLOAT_T, {}}, vm->cache + vm->cache_ptr };
                newObj.srcPos = x[0].srcPos;
                vm->InitializeObjectFunctionPointers(vm, &newObj);
                memcpy(vm->cache + vm->cache_ptr, &result, sizeof(double));
                vm->cache_ptr += sizeof(double);
                return newObj;
            }
        }
        printf("Invalid Handle Fault");
        return dummy;
    }

    static inline Object WriteMeshPower(Interpreter *vm, Object *x, size_t n) {
        if (!x || n < 2 || !x[0].value || !x[1].value) return dummy;
        long long val = 0;
        memcpy(&val, x[0].value, sizeof(long long));
        for (auto& m : meshs) {
            if (m.ID == val) {
                double power_val = 0.0;
                memcpy(&power_val, x[1].value, sizeof(double));
                m.power = static_cast<float>(power_val);
            }
        }
        return dummy;
    }

    static inline Object ReadMeshGravity(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 1 || !x[0].value) return dummy;
        long long val = 0;
        memcpy(&val, x[0].value, sizeof(long long));
        for (auto& m : meshs) {
            if (m.ID == val) {
                double result = m.gravityScale;
                Object newObj = { {FLOAT_T, {}}, vm->cache + vm->cache_ptr };
                newObj.srcPos = x[0].srcPos;
                vm->InitializeObjectFunctionPointers(vm, &newObj);
                memcpy(vm->cache + vm->cache_ptr, &result, sizeof(double));
                vm->cache_ptr += sizeof(double);
                return newObj;
            }
        }
        printf("Invalid Handle Fault");
        return dummy;
    }

    static inline Object WriteMeshGravity(Interpreter *vm, Object *x, size_t n) {
        if (!x || n < 2 || !x[0].value || !x[1].value) return dummy;
        long long val = 0;
        memcpy(&val, x[0].value, sizeof(long long));
        for (auto& m : meshs) {
            if (m.ID == val) {
                double power_val = 0.0;
                memcpy(&power_val, x[1].value, sizeof(double));
                m.gravityScale = static_cast<float>(power_val);
            }
        }
        return dummy;
    }

    inline static Object (*ReadMeshVertexF)(Interpreter *vm, Object *x, size_t n) = ReadMeshVertex;
    inline static Object (*ReadInitialVertexF)(Interpreter *vm, Object *x, size_t n) = ReadInitialVertex;
    inline static Object (*ReadMeshTimeF)(Interpreter *vm, Object *x, size_t n) = ReadMeshTime;
    inline static Object (*WriteMeshTimeF)(Interpreter *vm, Object *x, size_t n) = WriteMeshTime;
    inline static Object (*ReadMeshPowerF)(Interpreter *vm, Object *x, size_t n) = ReadMeshPower;
    inline static Object (*WriteMeshPowerF)(Interpreter *vm, Object *x, size_t n) = WriteMeshPower;
    inline static Object (*ReadMeshGravityF)(Interpreter *vm, Object *x, size_t n) = ReadMeshGravity;
    inline static Object (*WriteMeshGravityF)(Interpreter *vm, Object *x, size_t n) = WriteMeshGravity;
    inline static Object (*GetVertexCountF)(Interpreter *vm, Object *x, size_t n) = GetVertexCount;
    inline static Object (*GetInitialVertexCountF)(Interpreter *vm, Object *x, size_t n) = GetInitialVertexCount;

    static inline Object WriteMeshFlag(Interpreter *vm, Object *x, size_t n) {
        if (!x || n < 2 || !x[0].value || !x[1].value) return dummy;
        long long val = 0;
        memcpy(&val, x[0].value, sizeof(long long));
        for (auto& m : meshs) {
            if (m.ID == val) {
                long long fval = 0;
                memcpy(&fval, x[1].value, sizeof(long long));
                m.FLAGS = static_cast<int>(fval);
            }
        }
        return dummy;
    }

    inline static Object (*GetMeshArrayHandleF)(Interpreter *vm, Object *x, size_t n) = GetMeshArrayHandle;
    inline static Object (*PushPopupHandlerF)(Interpreter *vm, Object *x, size_t n) = PushPopupHandler;
    inline static Object (*PopPopupHandlerF)(Interpreter *vm, Object *x, size_t n) = PopPopupHandler;
    inline static Object (*ReadMeshFlagF)(Interpreter *vm, Object *x, size_t n) = ReadMeshFlag;
    inline static Object (*WriteMeshFlagF)(Interpreter *vm, Object *x, size_t n) = WriteMeshFlag;

    static inline Object GenericButtonHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 5 || !x[0].value || !x[1].value || !x[2].value || !x[3].value || !x[4].value) return dummy;
        View name_view{};
        memcpy(&name_view, x[0].value, sizeof(View));

        std::string name((name_view.ptr && name_view.size > 0) ? static_cast<char*>(name_view.ptr) : "", name_view.size);

        long long x_val = 0, y_val = 0, w_val = 0, h_val = 0;
        memcpy(&x_val, x[1].value, sizeof(long long));
        memcpy(&y_val, x[2].value, sizeof(long long));
        memcpy(&w_val, x[3].value, sizeof(long long));
        memcpy(&h_val, x[4].value, sizeof(long long));
        long long d = 0;
        for (Request &request : R_requests) {
            if (request.requestType == request.BUTTON && request.past && request.str1 == name && request.feedback) {
                d = 1;
            }
        }
        void *bgbuf = vm->scope[0].map["style_background"].value;
        void *fgbuf = vm->scope[0].map["style_foreground"].value;
        void *pbuf = vm->scope[0].map["style_pressed"].value;

        long long bgc[4]{0}, fgc[4]{0}, pgc[4]{0};
        if (bgbuf) memcpy(bgc, bgbuf, sizeof(bgc));
        if (fgbuf) memcpy(fgc, fgbuf, sizeof(fgc));
        if (pbuf) memcpy(pgc, pbuf, sizeof(pgc));
        background_color_var.r = static_cast<Uint8>(bgc[0]);
        background_color_var.g = static_cast<Uint8>(bgc[1]);
        background_color_var.b = static_cast<Uint8>(bgc[2]);
        background_color_var.a = static_cast<Uint8>(bgc[3]);

        foreground_color_var.r = static_cast<Uint8>(fgc[0]);
        foreground_color_var.g = static_cast<Uint8>(fgc[1]);
        foreground_color_var.b = static_cast<Uint8>(fgc[2]);
        foreground_color_var.a = static_cast<Uint8>(fgc[3]);

        pressed_color_var.r = static_cast<Uint8>(pgc[0]);
        pressed_color_var.g = static_cast<Uint8>(pgc[1]);
        pressed_color_var.b = static_cast<Uint8>(pgc[2]);
        pressed_color_var.a = static_cast<Uint8>(pgc[3]);
        long long sumX = 0, sumY = 0;
        for (auto& k : relatives) { sumX += k.x; sumY += k.y; }
        R_requests.push_back(
            Request{
                Request::BUTTON, x_val + sumX, y_val + sumY, w_val, h_val, name, 0, 0, pressed_color_var, background_color_var, foreground_color_var, SDL_Color{0, 0, 0, 0}, NULL
            }
        );

        Object newObj = { {INT_T, {}}, vm->cache + vm->cache_ptr };
        newObj.srcPos = x[0].srcPos;
        vm->InitializeObjectFunctionPointers(vm, &newObj);

        memcpy(vm->cache + vm->cache_ptr, &d, sizeof(long long));
        vm->cache_ptr += sizeof(long long);
        return newObj;
    }

    static inline Object MeshButtonHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 3 || !x[0].value || !x[1].value || !x[2].value) return dummy;
        View name_view{};
        memcpy(&name_view, x[0].value, sizeof(View));

        std::string name((name_view.ptr && name_view.size > 0) ? static_cast<char*>(name_view.ptr) : "", name_view.size);

        memcpy(&name_view, x[1].value, sizeof(View));

        std::string name2((name_view.ptr && name_view.size > 0) ? static_cast<char*>(name_view.ptr) : "", name_view.size);

        long long int handle = 0;
        memcpy(&handle, x[2].value, sizeof(long long));

        PhysicalMesh mesh;
        for (auto& v: meshs) {
            if (v.ID == handle) mesh = v;
        }
        R_requests.push_back(
            Request{
                Request::MESH_BUTTON, 0, 0, 0, 0, name, 0, 0, pressed_color_var, background_color_var, foreground_color_var, SDL_Color{0, 0, 0, 0}, NULL, name2, mesh
            }
        );
        return dummy;
    }

    static inline Object GetSurfaceDimensionsHandler(Interpreter *vm, Object *x, size_t n) {
        void *out;
        memcpy(&out, x[0].value, sizeof(void *));
        SDL_Surface *surf = (SDL_Surface *)out;
        doodoobug[0] = 0;
        doodoobug[1] = 0;
        if (surf != NULL) {
            doodoobug[0] = surf->w;
            doodoobug[1] = surf->h;
        }

        Object newObj = { {INT_T, {{ARRAY, 2}}}, doodoobug};
        newObj.srcPos = x[0].srcPos;
        vm->InitializeObjectFunctionPointers(vm, &newObj);
        return newObj;
    }
    inline static Object (*GetSurfaceDimensionsHandlerF)(Interpreter *vm, Object *x, size_t n) = GetSurfaceDimensionsHandler;

    static inline Object PrintHandler(Interpreter *vm, Object *x, size_t n) {
        if (!x || n < 1 || !x[0].value) return dummy;
        View name_view{};
        memcpy(&name_view, x[0].value, sizeof(View));

        if (name_view.ptr && name_view.size > 0) {
            printf("%.*s", static_cast<int>(name_view.size), static_cast<char*>(name_view.ptr));
        }
        return dummy;
    }

    static inline Object IsKeyPressedHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 1 || !x[0].value) return dummy;
        View name_view{};
        memcpy(&name_view, x[0].value, sizeof(View));

        std::string keyName((name_view.ptr && name_view.size > 0) ? static_cast<char*>(name_view.ptr) : "", name_view.size);

        int numkeys = 0;
        const bool *keys = SDL_GetKeyboardState(&numkeys);
        long long pressed = 0;

        if (keys && !keyName.empty()) {
            SDL_Scancode sc = SDL_GetScancodeFromName(keyName.c_str());
            int scIdx = static_cast<int>(sc);
            if (sc != SDL_SCANCODE_UNKNOWN && scIdx >= 0 && scIdx < numkeys) {
                pressed = keys[scIdx] ? 1 : 0;
            }
        }

        Object newObj = { {INT_T, {}}, vm->cache + vm->cache_ptr };
        newObj.srcPos = x[0].srcPos;
        vm->InitializeObjectFunctionPointers(vm, &newObj);
        memcpy(vm->cache + vm->cache_ptr, &pressed, sizeof(long long));
        vm->cache_ptr += sizeof(long long);
        return newObj;
    }
    inline static Object (*IsKeyPressedHandlerF)(Interpreter *vm, Object *x, size_t n) = IsKeyPressedHandler;

    static inline Object GenericTInputHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 5 || !x->value || !x[1].value || !x[2].value || !x[3].value || !x[4].value) return dummy;
        View *a = nullptr;
        memcpy(&a, x->value, sizeof(View *));
        if (!a) return x[0];
        std::string name((a->ptr && a->size > 0) ? static_cast<char*>(a->ptr) : "", a->size);

        long long x_val = 0, y_val = 0, w_val = 0, h_val = 0;
        memcpy(&x_val, x[1].value, sizeof(long long));
        memcpy(&y_val, x[2].value, sizeof(long long));
        memcpy(&w_val, x[3].value, sizeof(long long));
        memcpy(&h_val, x[4].value, sizeof(long long));
        void *bgbuf = vm->scope[0].map["style_background"].value;
        void *fgbuf = vm->scope[0].map["style_foreground"].value;
        void *pbuf = vm->scope[0].map["style_selected"].value;
        void *abuf = vm->scope[0].map["style_aceil"].value;

        long long bgc[4]{0}, fgc[4]{0}, pgc[4]{0}, agc[4]{0};
        if (bgbuf) memcpy(bgc, bgbuf, sizeof(bgc));
        if (fgbuf) memcpy(fgc, fgbuf, sizeof(fgc));
        if (pbuf) memcpy(pgc, pbuf, sizeof(pgc));
        if (abuf) memcpy(agc, abuf, sizeof(agc));
        background_color_var.r = static_cast<Uint8>(bgc[0]);
        background_color_var.g = static_cast<Uint8>(bgc[1]);
        background_color_var.b = static_cast<Uint8>(bgc[2]);
        background_color_var.a = static_cast<Uint8>(bgc[3]);

        foreground_color_var.r = static_cast<Uint8>(fgc[0]);
        foreground_color_var.g = static_cast<Uint8>(fgc[1]);
        foreground_color_var.b = static_cast<Uint8>(fgc[2]);
        foreground_color_var.a = static_cast<Uint8>(fgc[3]);

        selecte_color_var.r = static_cast<Uint8>(pgc[0]);
        selecte_color_var.g = static_cast<Uint8>(pgc[1]);
        selecte_color_var.b = static_cast<Uint8>(pgc[2]);
        selecte_color_var.a = static_cast<Uint8>(pgc[3]);

        aciel_color_var.r = static_cast<Uint8>(agc[0]);
        aciel_color_var.g = static_cast<Uint8>(agc[1]);
        aciel_color_var.b = static_cast<Uint8>(agc[2]);
        aciel_color_var.a = static_cast<Uint8>(agc[3]);
        long long sumX = 0, sumY = 0;
        for (auto& k : relatives) { sumX += k.x; sumY += k.y; }
        int feeback = 0;
        for (auto& req : R_requests) {
            if (a == req.view && req.feedback) feeback = 1;
        }
        R_requests.push_back(
            Request{
                Request::TINPUT, x_val + sumX, y_val + sumY, w_val, h_val, name, 0, feeback, selecte_color_var, background_color_var, foreground_color_var, aciel_color_var, a
            }
        );
        return x[0];
    }
    inline static Object (*GenericTInputHandlerF)(Interpreter *vm, Object *x, size_t n) = GenericTInputHandler;

    static inline Object AddSettingHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 3 || !x[0].value || !x[1].value || !x[2].value) return dummy;

        View name_view{};
        memcpy(&name_view, x[0].value, sizeof(View));
        std::string setting_name((name_view.ptr && name_view.size > 0) ? static_cast<char*>(name_view.ptr) : "", name_view.size);

        View default_view{};
        memcpy(&default_view, x[1].value, sizeof(View));
        std::string default_val((default_view.ptr && default_view.size > 0) ? static_cast<char*>(default_view.ptr) : "", default_view.size);

        View *src_view = nullptr;
        memcpy(&src_view, x[2].value, sizeof(View *));

        R_requests.push_back(
            Request{
                Request::SETTINGS,
                0, 0, 0, 0,
                setting_name,
                0,
                0,
                pressed_color_var,
                background_color_var,
                foreground_color_var,
                aciel_color_var,
                src_view,
                default_val
            }
        );
        return dummy;
    }
    inline static Object (*AddSettingHandlerF)(Interpreter *vm, Object *x, size_t n) = AddSettingHandler;

    static inline Object TextHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 4 || !x[0].value || !x[1].value || !x[2].value || !x[3].value) return dummy;
        View name_view{};
        memcpy(&name_view, x[0].value, sizeof(View));

        std::string name((name_view.ptr && name_view.size > 0) ? static_cast<char*>(name_view.ptr) : "", name_view.size);

        long long x_val = 0, y_val = 0, sz_val = 0;
        memcpy(&x_val, x[1].value, sizeof(long long));
        memcpy(&y_val, x[2].value, sizeof(long long));
        memcpy(&sz_val, x[3].value, sizeof(long long));

        void *bgbuf = vm->scope[0].map["style_background"].value;
        void *fgbuf = vm->scope[0].map["style_foreground"].value;
        void *pbuf = vm->scope[0].map["style_pressed"].value;

        long long bgc[4]{0}, fgc[4]{0}, pgc[4]{0};
        if (bgbuf) memcpy(bgc, bgbuf, sizeof(bgc));
        if (fgbuf) memcpy(fgc, fgbuf, sizeof(fgc));
        if (pbuf) memcpy(pgc, pbuf, sizeof(pgc));
        background_color_var.r = static_cast<Uint8>(bgc[0]);
        background_color_var.g = static_cast<Uint8>(bgc[1]);
        background_color_var.b = static_cast<Uint8>(bgc[2]);
        background_color_var.a = static_cast<Uint8>(bgc[3]);

        foreground_color_var.r = static_cast<Uint8>(fgc[0]);
        foreground_color_var.g = static_cast<Uint8>(fgc[1]);
        foreground_color_var.b = static_cast<Uint8>(fgc[2]);
        foreground_color_var.a = static_cast<Uint8>(fgc[3]);

        pressed_color_var.r = static_cast<Uint8>(pgc[0]);
        pressed_color_var.g = static_cast<Uint8>(pgc[1]);
        pressed_color_var.b = static_cast<Uint8>(pgc[2]);
        pressed_color_var.a = static_cast<Uint8>(pgc[3]);

        long long sumX = 0, sumY = 0;
        for (auto& k : relatives) { sumX += k.x; sumY += k.y; }
        R_requests.push_back(
            Request{
                Request::TEXT, x_val + sumX, y_val + sumY, sz_val, 0, name, 0, 0, pressed_color_var, background_color_var, foreground_color_var, SDL_Color{0, 0, 0, 0}, NULL
            }
        );
        return x[0];
    }
    inline static Object (*MeshButtonHandlerF)(Interpreter *vm, Object *x, size_t n) = MeshButtonHandler;
    inline static Object (*GenericButtonHandlerF)(Interpreter *vm, Object *x, size_t n) = GenericButtonHandler;
    inline static Object (*TextHandlerF)(Interpreter *vm, Object *x, size_t n) = TextHandler;
    inline static Object (*PrintHandlerF)(Interpreter *vm, Object *x, size_t n) = PrintHandler;

    static inline Object AtoiHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 1 || !x[0].value) return dummy;
        View str_view{};
        memcpy(&str_view, x[0].value, sizeof(View));
        std::string s((str_view.ptr && str_view.size > 0) ? static_cast<char*>(str_view.ptr) : "", str_view.size);

        long long result = 0;
        try {
            result = std::stoll(s);
        } catch (...) {
            result = 0;
        }

        Object newObj = { {INT_T, {}}, vm->cache + vm->cache_ptr };
        newObj.srcPos = x[0].srcPos;
        vm->InitializeObjectFunctionPointers(vm, &newObj);
        memcpy(vm->cache + vm->cache_ptr, &result, sizeof(long long));
        vm->cache_ptr += sizeof(long long);
        return newObj;
    }
    inline static Object (*AtoiHandlerF)(Interpreter *vm, Object *x, size_t n) = AtoiHandler;

    static inline Object AtofHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 1 || !x[0].value) return dummy;
        View str_view{};
        memcpy(&str_view, x[0].value, sizeof(View));
        std::string s((str_view.ptr && str_view.size > 0) ? static_cast<char*>(str_view.ptr) : "", str_view.size);

        double result = 0.0;
        try {
            result = std::stod(s);
        } catch (...) {
            result = 0.0;
        }

        Object newObj = { {FLOAT_T, {}}, vm->cache + vm->cache_ptr };
        newObj.srcPos = x[0].srcPos;
        vm->InitializeObjectFunctionPointers(vm, &newObj);
        memcpy(vm->cache + vm->cache_ptr, &result, sizeof(double));
        vm->cache_ptr += sizeof(double);
        return newObj;
    }
    inline static Object (*AtofHandlerF)(Interpreter *vm, Object *x, size_t n) = AtofHandler;

    static inline Object ItoaHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 1 || !x[0].value) return dummy;
        long long val = 0;
        memcpy(&val, x[0].value, sizeof(long long));
        std::string s = std::to_string(val);

        char* str_buf = s.empty() ? nullptr : new char[s.size()];
        if (str_buf) memcpy(str_buf, s.data(), s.size());

        View out_view = { s.size(), str_buf };

        Object newObj = { Type{CHAR_T, {{ARRAY}}}, vm->cache + vm->cache_ptr };
        newObj.srcPos = x[0].srcPos;
        vm->InitializeObjectFunctionPointers(vm, &newObj);
        memcpy(vm->cache + vm->cache_ptr, &out_view, sizeof(View));
        vm->cache_ptr += sizeof(View);
        return newObj;
    }
    inline static Object (*ItoaHandlerF)(Interpreter *vm, Object *x, size_t n) = ItoaHandler;

    static inline Object FtoaHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 1 || !x[0].value) return dummy;
        double val = 0.0;
        memcpy(&val, x[0].value, sizeof(double));

        char temp[64];
        int len = snprintf(temp, sizeof(temp), "%g", val);
        if (len < 0) len = 0;
        size_t ulen = static_cast<size_t>(len);

        char* str_buf = ulen > 0 ? new char[ulen] : nullptr;
        if (str_buf) memcpy(str_buf, temp, ulen);

        View out_view = { ulen, str_buf };

        Object newObj = { Type{CHAR_T, {{ARRAY}}}, vm->cache + vm->cache_ptr };
        newObj.srcPos = x[0].srcPos;
        vm->InitializeObjectFunctionPointers(vm, &newObj);
        memcpy(vm->cache + vm->cache_ptr, &out_view, sizeof(View));
        vm->cache_ptr += sizeof(View);
        return newObj;
    }
    inline static Object (*FtoaHandlerF)(Interpreter *vm, Object *x, size_t n) = FtoaHandler;

    static inline Object AbsHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 1 || !x[0].value) return dummy;
        long long val = 0;
        memcpy(&val, x[0].value, sizeof(long long));
        long long result = std::llabs(val);

        Object newObj = { {INT_T, {}}, vm->cache + vm->cache_ptr };
        newObj.srcPos = x[0].srcPos;
        vm->InitializeObjectFunctionPointers(vm, &newObj);
        memcpy(vm->cache + vm->cache_ptr, &result, sizeof(long long));
        vm->cache_ptr += sizeof(long long);
        return newObj;
    }
    inline static Object (*AbsHandlerF)(Interpreter *vm, Object *x, size_t n) = AbsHandler;

    #define DEFINE_MATH_HANDLER_1(name, func) \
    static inline Object name##Handler(Interpreter *vm, Object *x, size_t n) { \
        if (!vm || !x || n < 1 || !x[0].value) return dummy; \
        double val = 0.0; \
        memcpy(&val, x[0].value, sizeof(double)); \
        double result = func(val); \
        Object newObj = { {FLOAT_T, {}}, vm->cache + vm->cache_ptr }; \
        newObj.srcPos = x[0].srcPos; \
        vm->InitializeObjectFunctionPointers(vm, &newObj); \
        memcpy(vm->cache + vm->cache_ptr, &result, sizeof(double)); \
        vm->cache_ptr += sizeof(double); \
        return newObj; \
    } \
    inline static Object (*name##HandlerF)(Interpreter *vm, Object *x, size_t n) = name##Handler;

    DEFINE_MATH_HANDLER_1(Sqrt, std::sqrt)
    DEFINE_MATH_HANDLER_1(Sin, std::sin)
    DEFINE_MATH_HANDLER_1(Cos, std::cos)
    DEFINE_MATH_HANDLER_1(Tan, std::tan)
    DEFINE_MATH_HANDLER_1(Asin, std::asin)
    DEFINE_MATH_HANDLER_1(Acos, std::acos)
    DEFINE_MATH_HANDLER_1(Atan, std::atan)
    DEFINE_MATH_HANDLER_1(Sinh, std::sinh)
    DEFINE_MATH_HANDLER_1(Cosh, std::cosh)
    DEFINE_MATH_HANDLER_1(Tanh, std::tanh)
    DEFINE_MATH_HANDLER_1(Exp, std::exp)
    DEFINE_MATH_HANDLER_1(Ln, std::log)
    DEFINE_MATH_HANDLER_1(Log10, std::log10)
    DEFINE_MATH_HANDLER_1(Ceil, std::ceil)
    DEFINE_MATH_HANDLER_1(Floor, std::floor)
    DEFINE_MATH_HANDLER_1(Round, std::round)

    #define DEFINE_MATH_HANDLER_2(name, func) \
    static inline Object name##Handler(Interpreter *vm, Object *x, size_t n) { \
        if (!vm || !x || n < 2 || !x[0].value || !x[1].value) return dummy; \
        double v1 = 0.0, v2 = 0.0; \
        memcpy(&v1, x[0].value, sizeof(double)); \
        memcpy(&v2, x[1].value, sizeof(double)); \
        double result = func(v1, v2); \
        Object newObj = { {FLOAT_T, {}}, vm->cache + vm->cache_ptr }; \
        newObj.srcPos = x[0].srcPos; \
        vm->InitializeObjectFunctionPointers(vm, &newObj); \
        memcpy(vm->cache + vm->cache_ptr, &result, sizeof(double)); \
        vm->cache_ptr += sizeof(double); \
        return newObj; \
    } \
    inline static Object (*name##HandlerF)(Interpreter *vm, Object *x, size_t n) = name##Handler;

    DEFINE_MATH_HANDLER_2(Atan2, std::atan2)
    DEFINE_MATH_HANDLER_2(Pow, std::pow)

    static inline Object LogBaseHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 2 || !x[0].value || !x[1].value) return dummy;
        double val = 0.0, base = 0.0;
        memcpy(&val, x[0].value, sizeof(double));
        memcpy(&base, x[1].value, sizeof(double));
        double result = std::log(val) / std::log(base);

        Object newObj = { {FLOAT_T, {}}, vm->cache + vm->cache_ptr };
        newObj.srcPos = x[0].srcPos;
        vm->InitializeObjectFunctionPointers(vm, &newObj);
        memcpy(vm->cache + vm->cache_ptr, &result, sizeof(double));
        vm->cache_ptr += sizeof(double);
        return newObj;
    }
    inline static Object (*LogBaseHandlerF)(Interpreter *vm, Object *x, size_t n) = LogBaseHandler;

    static inline Object RandHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm) return dummy;
        double result = static_cast<double>(std::rand()) / (RAND_MAX + 1.0);
        Object newObj = { {FLOAT_T, {}}, vm->cache + vm->cache_ptr };
        newObj.srcPos = dummy.srcPos;
        vm->InitializeObjectFunctionPointers(vm, &newObj);
        memcpy(vm->cache + vm->cache_ptr, &result, sizeof(double));
        vm->cache_ptr += sizeof(double);
        return newObj;
    }
    inline static Object (*RandHandlerF)(Interpreter *vm, Object *x, size_t n) = RandHandler;

    static inline Object SelectedMeshID(Interpreter *vm, Object *x, size_t n) {
        if (!vm) return dummy;
        long long result = -1;
        if (activeSelection.type == SelectionType::SELECT_MESH && activeSelection.index >= 0 && activeSelection.index < static_cast<int>(meshs.size())) {
            result = meshs[activeSelection.index].ID;
        }
        Object newObj = { {INT_T, {}}, vm->cache + vm->cache_ptr };
        newObj.srcPos = dummy.srcPos;
        vm->InitializeObjectFunctionPointers(vm, &newObj);
        memcpy(vm->cache + vm->cache_ptr, &result, sizeof(long long));
        vm->cache_ptr += sizeof(long long);
        return newObj;
    }
    inline static Object (*SelectedMeshIDF)(Interpreter *vm, Object *x, size_t n) = SelectedMeshID;

    static inline Object SelectedBodyhID(Interpreter *vm, Object *x, size_t n) {
        if (!vm) return dummy;
        long long result = -1;
        if (activeSelection.type == SelectionType::SELECT_BODY && activeSelection.index >= 0 && activeSelection.index < static_cast<int>(body.size())) {
            result = body[activeSelection.index].ID;
        }
        Object newObj = { {INT_T, {}}, vm->cache + vm->cache_ptr };
        newObj.srcPos = dummy.srcPos;
        vm->InitializeObjectFunctionPointers(vm, &newObj);
        memcpy(vm->cache + vm->cache_ptr, &result, sizeof(long long));
        vm->cache_ptr += sizeof(long long);
        return newObj;
    }
    inline static Object (*SelectedBodyIDF)(Interpreter *vm, Object *x, size_t n) = SelectedBodyhID;

    static inline Object RandIntHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 2 || !x[0].value || !x[1].value) return dummy;
        long long mn = 0, mx = 0;
        memcpy(&mn, x[0].value, sizeof(long long));
        memcpy(&mx, x[1].value, sizeof(long long));

        long long result = mn;
        if (mx >= mn) {
            unsigned long long span = static_cast<unsigned long long>(mx - mn) + 1ULL;
            result = mn + static_cast<long long>(static_cast<unsigned long long>(std::rand()) % span);
        }

        Object newObj = { {INT_T, {}}, vm->cache + vm->cache_ptr };
        newObj.srcPos = x[0].srcPos;
        vm->InitializeObjectFunctionPointers(vm, &newObj);
        memcpy(vm->cache + vm->cache_ptr, &result, sizeof(long long));
        vm->cache_ptr += sizeof(long long);
        return newObj;
    }
    inline static Object (*RandIntHandlerF)(Interpreter *vm, Object *x, size_t n) = RandIntHandler;

    static inline Object ClampHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 3 || !x[0].value || !x[1].value || !x[2].value) return dummy;
        double val = 0.0, mn = 0.0, mx = 0.0;
        memcpy(&val, x[0].value, sizeof(double));
        memcpy(&mn, x[1].value, sizeof(double));
        memcpy(&mx, x[2].value, sizeof(double));

        double result = std::clamp(val, mn, mx);

        Object newObj = { {FLOAT_T, {}}, vm->cache + vm->cache_ptr };
        newObj.srcPos = x[0].srcPos;
        vm->InitializeObjectFunctionPointers(vm, &newObj);
        memcpy(vm->cache + vm->cache_ptr, &result, sizeof(double));
        vm->cache_ptr += sizeof(double);
        return newObj;
    }
    inline static Object (*ClampHandlerF)(Interpreter *vm, Object *x, size_t n) = ClampHandler;

    static inline Object MinHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 2 || !x[0].value || !x[1].value) return dummy;
        double a = 0.0, b = 0.0;
        memcpy(&a, x[0].value, sizeof(double));
        memcpy(&b, x[1].value, sizeof(double));
        double result = std::min(a, b);

        Object newObj = { {FLOAT_T, {}}, vm->cache + vm->cache_ptr };
        newObj.srcPos = x[0].srcPos;
        vm->InitializeObjectFunctionPointers(vm, &newObj);
        memcpy(vm->cache + vm->cache_ptr, &result, sizeof(double));
        vm->cache_ptr += sizeof(double);
        return newObj;
    }
    inline static Object (*MinHandlerF)(Interpreter *vm, Object *x, size_t n) = MinHandler;

    static inline Object MaxHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 2 || !x[0].value || !x[1].value) return dummy;
        double a = 0.0, b = 0.0;
        memcpy(&a, x[0].value, sizeof(double));
        memcpy(&b, x[1].value, sizeof(double));
        double result = std::max(a, b);

        Object newObj = { {FLOAT_T, {}}, vm->cache + vm->cache_ptr };
        newObj.srcPos = x[0].srcPos;
        vm->InitializeObjectFunctionPointers(vm, &newObj);
        memcpy(vm->cache + vm->cache_ptr, &result, sizeof(double));
        vm->cache_ptr += sizeof(double);
        return newObj;
    }
    inline static Object (*MaxHandlerF)(Interpreter *vm, Object *x, size_t n) = MaxHandler;

    static inline Object LerpHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 3 || !x[0].value || !x[1].value || !x[2].value) return dummy;
        double a = 0.0, b = 0.0, t = 0.0;
        memcpy(&a, x[0].value, sizeof(double));
        memcpy(&b, x[1].value, sizeof(double));
        memcpy(&t, x[2].value, sizeof(double));

        double result = a + t * (b - a);

        Object newObj = { {FLOAT_T, {}}, vm->cache + vm->cache_ptr };
        newObj.srcPos = x[0].srcPos;
        vm->InitializeObjectFunctionPointers(vm, &newObj);
        memcpy(vm->cache + vm->cache_ptr, &result, sizeof(double));
        vm->cache_ptr += sizeof(double);
        return newObj;
    }
    inline static Object (*LerpHandlerF)(Interpreter *vm, Object *x, size_t n) = LerpHandler;

    static inline Object SeedHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 1 || !x[0].value) return dummy;
        long long val = 0;
        memcpy(&val, x[0].value, sizeof(long long));
        std::srand(static_cast<unsigned int>(val));

        long long result = 0;
        Object newObj = { {INT_T, {}}, vm->cache + vm->cache_ptr };
        newObj.srcPos = x[0].srcPos;
        vm->InitializeObjectFunctionPointers(vm, &newObj);
        memcpy(vm->cache + vm->cache_ptr, &result, sizeof(long long));
        vm->cache_ptr += sizeof(long long);
        return newObj;
    }
    inline static Object (*SeedHandlerF)(Interpreter *vm, Object *x, size_t n) = SeedHandler;

    static void bindCffi(Interpreter *interp, const std::string &sig, void *fnPtr) {
        if (!interp || interp->scope.empty()) return;
        auto it = interp->scope[0].map.find(sig);
        if (it != interp->scope[0].map.end() && it->second.value) {
            Node **nodePtr = static_cast<Node **>(it->second.value);
            if (nodePtr && *nodePtr) {
                **nodePtr = Node{C_CALL_NODE};
                (**nodePtr).SourceToken.value = fnPtr;
            }
        } else {
            PollScope(interp);
            printf("%s is undefined\n", sig.c_str());
        }
    }

    static inline Object GetBodyArrayHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm) return dummy;
        unsigned char *res = body.empty() ? nullptr : new unsigned char[sizeof(long long) * body.size()];
        for (size_t i = 0; i < body.size(); ++i) {
            long long idVal = static_cast<long long>(body[i].ID);
            memcpy(res + i * sizeof(long long), &idVal, sizeof(long long));
        }
        View view = { body.size() * sizeof(long long), res };

        Object newObj = { Type{INT_T, {{ARRAY}}}, vm->cache + vm->cache_ptr };
        newObj.srcPos = dummy.srcPos;
        vm->InitializeObjectFunctionPointers(vm, &newObj);
        memcpy(vm->cache + vm->cache_ptr, &view, sizeof(View));
        vm->cache_ptr += sizeof(View);
        return newObj;
    }
    inline static Object (*GetBodyArrayHandlerF)(Interpreter *vm, Object *x, size_t n) = GetBodyArrayHandler;

    static inline Object NewBodyHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm) return dummy;
        decltype(body)::value_type newBody{};
        k1++;
        sID++;
        long long assignedID = sID;
        newBody.ID = static_cast<int>(assignedID);
        body.push_back(std::move(newBody));

        Object newObj = { {INT_T, {}}, vm->cache + vm->cache_ptr };
        newObj.srcPos = dummy.srcPos;
        vm->InitializeObjectFunctionPointers(vm, &newObj);
        memcpy(vm->cache + vm->cache_ptr, &assignedID, sizeof(long long));
        vm->cache_ptr += sizeof(long long);
        return newObj;
    }
    inline static Object (*NewBodyHandlerF)(Interpreter *vm, Object *x, size_t n) = NewBodyHandler;

    static inline Object KillBodyHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 1 || !x[0].value) return dummy;
        long long handle = 0;
        memcpy(&handle, x[0].value, sizeof(long long));

        for (size_t i = 0; i < body.size(); ++i) {
            if (body[i].ID == handle) {
                bool isGrounded = (body[i].groundedTimer > 0.0f);
                std::vector<PhysicalMesh> spawnedMeshes = body[i].GenerateMesh(isGrounded);

                std::vector<long long> spawnedIDs;
                spawnedIDs.reserve(spawnedMeshes.size());

                for (PhysicalMesh& m : spawnedMeshes) {
                    if (m.vertices.empty()) continue;
                    m.br = 1;
                    for (PhysicalVertex& v : m.vertices) {
                        v.prevPosition = v.position;
                    }
                    if (m.InitialVertices.empty()) {
                        m.InitialVertices = m.vertices;
                    }
                    m.RecalculateBounds();

                    k1++;
                    sID++;
                    long long assignedID = sID;
                    m.ID = static_cast<int>(assignedID);
                    spawnedIDs.push_back(assignedID);
                    meshs.push_back(std::move(m));
                }

                if (activeSelection.type == SELECT_BODY) {
                    if (activeSelection.index == static_cast<int>(i)) activeSelection.Clear();
                    else if (activeSelection.index > static_cast<int>(i)) activeSelection.index--;
                }
                body.erase(body.begin() + i);

                unsigned char *res = nullptr;
                if (!spawnedIDs.empty()) {
                    res = new unsigned char[sizeof(long long) * spawnedIDs.size()];
                    memcpy(res, spawnedIDs.data(), sizeof(long long) * spawnedIDs.size());
                }
                View view = { sizeof(long long) * spawnedIDs.size(), res };

                Object newObj = { Type{INT_T, {{ARRAY}}}, vm->cache + vm->cache_ptr };
                newObj.srcPos = x[0].srcPos;
                vm->InitializeObjectFunctionPointers(vm, &newObj);
                memcpy(vm->cache + vm->cache_ptr, &view, sizeof(View));
                vm->cache_ptr += sizeof(View);
                return newObj;
            }
        }

        View emptyView = { 0, nullptr };
        Object newObj = { Type{INT_T, {{ARRAY}}}, vm->cache + vm->cache_ptr };
        newObj.srcPos = x[0].srcPos;
        vm->InitializeObjectFunctionPointers(vm, &newObj);
        memcpy(vm->cache + vm->cache_ptr, &emptyView, sizeof(View));
        vm->cache_ptr += sizeof(View);
        return newObj;
    }
    inline static Object (*KillBodyHandlerF)(Interpreter *vm, Object *x, size_t n) = KillBodyHandler;

    static inline void DumpPlayerBodyPosMap(const char* tag, Interpreter *vm, Type t) {
        static bool dumped = false;
        if (dumped || !vm) return;
        dumped = true;
        if (t.type < 0 || static_cast<size_t>(t.type) >= vm->T_array.size()) {
            printf("[%s] Invalid type index %d\n", tag, t.type);
            return;
        }
        auto& pos_map = vm->T_array[t.type].positions;
        printf("[%s] pos_map entries for type %d:\n", tag, t.type);
        for (const auto& kv : pos_map.map) {
            printf("  '%s' -> offset %lld\n", kv.first.c_str(), kv.second.x);
        }
    }

    static inline bool ResolveSuppliedInputsMap(
        Interpreter *vm,
        Type structType,
        size_t &outBaseOffset,
        decltype(vm->T_array[0].positions) *&outSubPosMap
    ) {
        outBaseOffset = 0;
        outSubPosMap = nullptr;

        if (!vm || structType.type < 0 || static_cast<size_t>(structType.type) >= vm->T_array.size()) {
            printf("SuppliedInputs ERROR: invalid body struct type %d\n", structType.type);
            return false;
        }

        auto &bodyTypeEntry = vm->T_array[structType.type];
        auto *subTp = bodyTypeEntry.positions.find("suppliedInputs");
        if (!subTp || subTp->x < 0) {
            printf("SuppliedInputs ERROR: 'suppliedInputs' not found in body type %d\n", structType.type);
            return false;
        }

        outBaseOffset = static_cast<size_t>(subTp->x);

        int subTypeIdx = subTp->T.type;
        if (subTypeIdx < 0 || static_cast<size_t>(subTypeIdx) >= vm->T_array.size()) {
            printf("SuppliedInputs ERROR: invalid sub-type %d for 'suppliedInputs'\n", subTypeIdx);
            return false;
        }

        outSubPosMap = &vm->T_array[subTypeIdx].positions;
        return true;
    }

    static inline Object ReadPlayerBodyHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 1 || !x[0].value) return dummy;
        long long handle = 0;
        memcpy(&handle, x[0].value, sizeof(long long));

        auto it = vm->scope[0].map.find("ReadPlayerBody(INT_T, )");
        if (it == vm->scope[0].map.end()) return dummy;
        Type retval = it->second.type;
        if (!retval.declarator.empty()) retval.declarator.pop_back();
        if (retval.type < 0 || static_cast<size_t>(retval.type) >= vm->T_array.size()) return dummy;

        for (const auto& b : body) {
            if (b.ID == handle) {
                long long sz = vm->GetSizeOf(retval);
                if (sz <= 0) return dummy;
                Object newObj = { retval, vm->cache + vm->cache_ptr };
                newObj.srcPos = x[0].srcPos;
                vm->InitializeObjectFunctionPointers(vm, &newObj);

                auto& pos_map = vm->T_array[retval.type].positions;
                char* dest = reinterpret_cast<char*>(vm->cache + vm->cache_ptr);
                memset(dest, 0, static_cast<size_t>(sz));

                auto write_i64 = [&](const std::string& key, long long v) {
                    if (auto* tp = pos_map.find(key)) {
                        if (tp->x >= 0 && static_cast<size_t>(tp->x) + sizeof(long long) <= static_cast<size_t>(sz))
                            memcpy(dest + tp->x, &v, sizeof(long long));
                    } else {
                        printf("ReadPlayerBody ERROR: missing key '%s'\n", key.c_str());
                    }
                };
                auto write_f64 = [&](const std::string& key, double v, size_t byteOff = 0) {
                    if (auto* tp = pos_map.find(key)) {
                        if (tp->x >= 0 && static_cast<size_t>(tp->x) + byteOff + sizeof(double) <= static_cast<size_t>(sz))
                            memcpy(dest + tp->x + byteOff, &v, sizeof(double));
                    } else {
                        printf("ReadPlayerBody ERROR: missing key '%s'\n", key.c_str());
                    }
                };
                auto write_ptr = [&](const std::string& key, uintptr_t p) {
                    if (auto* tp = pos_map.find(key)) {
                        if (tp->x >= 0 && static_cast<size_t>(tp->x) + sizeof(uintptr_t) <= static_cast<size_t>(sz))
                            memcpy(dest + tp->x, &p, sizeof(uintptr_t));
                    } else {
                        printf("ReadPlayerBody ERROR: missing key '%s'\n", key.c_str());
                    }
                };
                auto write_vec3 = [&](const std::string& key, const glm::vec3& v) {
                    write_f64(key, static_cast<double>(v.x), 0);
                    write_f64(key, static_cast<double>(v.y), sizeof(double));
                    write_f64(key, static_cast<double>(v.z), sizeof(double) * 2);
                };

                write_i64("ID", b.ID);
                write_vec3("minP", b.position.minP);
                write_vec3("maxP", b.position.maxP);
                write_vec3("velocity", b.velocity);
                write_vec3("rotation", b.rotation);
                write_vec3("angularVelocity", b.angularVelocity);

                write_f64("speed", b.speed);
                write_f64("jumpForce", b.jumpForce);
                write_f64("buffness", b.buffness);
                write_f64("mplrad", b.mplrad);
                write_f64("deadly_radius", b.deadly_radius);
                write_f64("currentGroundFriction", b.currentGroundFriction);
                write_f64("groundedTimer", b.groundedTimer);
                write_f64("walkCycleTime", b.walkCycleTime);
                write_i64("firecount", b.firecount);
                write_ptr("sprite", reinterpret_cast<uintptr_t>(b.sprite));

                size_t subBase = 0;
                decltype(vm->T_array[0].positions) *subPos = nullptr;
                if (ResolveSuppliedInputsMap(vm, retval, subBase, subPos)) {
                    auto write_in_f64 = [&](const std::string& k, double v, size_t off = 0) {
                        if (auto* p = subPos->find(k)) {
                            if (p->x >= 0 && subBase + static_cast<size_t>(p->x) + off + sizeof(double) <= static_cast<size_t>(sz))
                                memcpy(dest + subBase + p->x + off, &v, sizeof(double));
                        } else {
                            printf("ReadPlayerBody ERROR: missing suppliedInputs field '%s'\n", k.c_str());
                        }
                    };
                    auto write_in_i64 = [&](const std::string& k, long long v) {
                        if (auto* p = subPos->find(k)) {
                            if (p->x >= 0 && subBase + static_cast<size_t>(p->x) + sizeof(long long) <= static_cast<size_t>(sz))
                                memcpy(dest + subBase + p->x, &v, sizeof(long long));
                        } else {
                            printf("ReadPlayerBody ERROR: missing suppliedInputs field '%s'\n", k.c_str());
                        }
                    };

                    write_in_f64("motion", static_cast<double>(b.suppliedInputs.motion.x), 0);
                    write_in_f64("motion", static_cast<double>(b.suppliedInputs.motion.y), sizeof(double));
                    write_in_f64("rotation_move", static_cast<double>(b.suppliedInputs.rotation_move.x), 0);
                    write_in_f64("rotation_move", static_cast<double>(b.suppliedInputs.rotation_move.y), sizeof(double));
                    write_in_f64("rotation_move", static_cast<double>(b.suppliedInputs.rotation_move.z), sizeof(double) * 2);
                    write_in_i64("jump", b.suppliedInputs.jump);
                    write_in_i64("equip", b.suppliedInputs.equip);
                    write_in_i64("click", b.suppliedInputs.click);
                    write_in_i64("lequip", b.suppliedInputs.lequip);
                    write_in_i64("lclick", b.suppliedInputs.lclick);
                    write_in_i64("mclick", b.suppliedInputs.mclick);
                    write_in_i64("unit", static_cast<long long>(b.suppliedInputs.unit));
                }

                vm->cache_ptr += sz;
                return newObj;
            }
        }

        printf("ReadPlayerBody ERROR: body handle %lld not found\n", handle);
        return dummy;
    }
    inline static Object (*ReadPlayerBodyHandlerF)(Interpreter *vm, Object *x, size_t n) = ReadPlayerBodyHandler;

    static inline Object WritePlayerBodyHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 2 || !x[0].value || !x[1].value) return dummy;
        long long handle = 0;
        memcpy(&handle, x[0].value, sizeof(long long));

        if (x[1].type.type < 0 || static_cast<size_t>(x[1].type.type) >= vm->T_array.size()) return dummy;

        auto& pos_map = vm->T_array[x[1].type.type].positions;
        char* src = static_cast<char*>(x[1].value);

        for (auto& b : body) {
            if (b.ID == handle) {
                auto read_i64 = [&](const std::string& key, long long fallback = 0) -> long long {
                    long long v = fallback;
                    if (auto* tp = pos_map.find(key)) {
                        if (tp->x >= 0) memcpy(&v, src + tp->x, sizeof(long long));
                    } else {
                        printf("WritePlayerBody ERROR: missing key '%s'\n", key.c_str());
                    }
                    return v;
                };
                auto read_f64 = [&](const std::string& key, double fallback = 0.0, size_t byteOff = 0) -> double {
                    double v = fallback;
                    if (auto* tp = pos_map.find(key)) {
                        if (tp->x >= 0) memcpy(&v, src + tp->x + byteOff, sizeof(double));
                    } else {
                        printf("WritePlayerBody ERROR: missing key '%s'\n", key.c_str());
                    }
                    return v;
                };
                auto read_ptr = [&](const std::string& key, uintptr_t fallback = 0) -> uintptr_t {
                    uintptr_t p = fallback;
                    if (auto* tp = pos_map.find(key)) {
                        if (tp->x >= 0) memcpy(&p, src + tp->x, sizeof(uintptr_t));
                    } else {
                        printf("WritePlayerBody ERROR: missing key '%s'\n", key.c_str());
                    }
                    return p;
                };
                auto read_vec3 = [&](const std::string& key, const glm::vec3& fallback) -> glm::vec3 {
                    return {
                        static_cast<float>(read_f64(key, fallback.x, 0)),
                        static_cast<float>(read_f64(key, fallback.y, sizeof(double))),
                        static_cast<float>(read_f64(key, fallback.z, sizeof(double) * 2))
                    };
                };

                b.position.minP = read_vec3("minP", b.position.minP);
                b.position.maxP = read_vec3("maxP", b.position.maxP);
                b.velocity = read_vec3("velocity", b.velocity);
                b.rotation = read_vec3("rotation", b.rotation);
                b.angularVelocity = read_vec3("angularVelocity", b.angularVelocity);

                b.speed = static_cast<float>(read_f64("speed", b.speed));
                b.jumpForce = static_cast<float>(read_f64("jumpForce", b.jumpForce));
                b.buffness = static_cast<float>(read_f64("buffness", b.buffness));
                b.mplrad = static_cast<float>(read_f64("mplrad", b.mplrad));
                b.deadly_radius = static_cast<float>(read_f64("deadly_radius", b.deadly_radius));
                b.currentGroundFriction = static_cast<float>(read_f64("currentGroundFriction", b.currentGroundFriction));
                b.groundedTimer = static_cast<float>(read_f64("groundedTimer", b.groundedTimer));
                b.walkCycleTime = static_cast<float>(read_f64("walkCycleTime", b.walkCycleTime));
                b.firecount = static_cast<int>(read_i64("firecount", b.firecount));

                uintptr_t spriteRaw = read_ptr("sprite", reinterpret_cast<uintptr_t>(b.sprite));
                b.sprite = reinterpret_cast<SDL_Surface*>(spriteRaw);

                size_t subBase = 0;
                decltype(vm->T_array[0].positions) *subPos = nullptr;
                if (ResolveSuppliedInputsMap(vm, x[1].type, subBase, subPos)) {
                    auto read_in_f64 = [&](const std::string& k, double fb, size_t off = 0) -> double {
                        double v = fb;
                        if (auto* p = subPos->find(k)) {
                            if (p->x >= 0) memcpy(&v, src + subBase + p->x + off, sizeof(double));
                        } else {
                            printf("WritePlayerBody ERROR: missing suppliedInputs field '%s'\n", k.c_str());
                        }
                        return v;
                    };
                    auto read_in_i64 = [&](const std::string& k, long long fb) -> long long {
                        long long v = fb;
                        if (auto* p = subPos->find(k)) {
                            if (p->x >= 0) memcpy(&v, src + subBase + p->x, sizeof(long long));
                        } else {
                            printf("WritePlayerBody ERROR: missing suppliedInputs field '%s'\n", k.c_str());
                        }
                        return v;
                    };

                    b.suppliedInputs.motion.x = static_cast<float>(read_in_f64("motion", b.suppliedInputs.motion.x, 0));
                    b.suppliedInputs.motion.y = static_cast<float>(read_in_f64("motion", b.suppliedInputs.motion.y, sizeof(double)));
                    b.suppliedInputs.rotation_move.x = static_cast<float>(read_in_f64("rotation_move", b.suppliedInputs.rotation_move.x, 0));
                    b.suppliedInputs.rotation_move.y = static_cast<float>(read_in_f64("rotation_move", b.suppliedInputs.rotation_move.y, sizeof(double)));
                    b.suppliedInputs.rotation_move.z = static_cast<float>(read_in_f64("rotation_move", b.suppliedInputs.rotation_move.z, sizeof(double) * 2));
                    b.suppliedInputs.jump = static_cast<int>(read_in_i64("jump", b.suppliedInputs.jump));
                    b.suppliedInputs.equip = static_cast<int>(read_in_i64("equip", b.suppliedInputs.equip));
                    b.suppliedInputs.click = static_cast<int>(read_in_i64("click", b.suppliedInputs.click));
                    b.suppliedInputs.lequip = static_cast<int>(read_in_i64("lequip", b.suppliedInputs.lequip));
                    b.suppliedInputs.lclick = static_cast<int>(read_in_i64("lclick", b.suppliedInputs.lclick));

                    b.suppliedInputs.mclick = static_cast<int>(read_in_i64("mclick", b.suppliedInputs.mclick));
                    long long unitVal = read_in_i64("unit", static_cast<long long>(b.suppliedInputs.unit));
                    b.suppliedInputs.unit = static_cast<Input::InputUnit>(unitVal);
                }

                return dummy;
            }
        }

        printf("WritePlayerBody ERROR: body handle %lld not found\n", handle);
        return dummy;
    }
    inline static Object (*WritePlayerBodyHandlerF)(Interpreter *vm, Object *x, size_t n) = WritePlayerBodyHandler;

    static inline Object ExtractOwnedMeshesHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 1 || !x[0].value) return dummy;

        long long bodyID = 0;
        memcpy(&bodyID, x[0].value, sizeof(long long));

        auto sig = vm->scope[0].map.find("ExtractOwnedMeshes(INT_T, )");
        if (sig == vm->scope[0].map.end()) return dummy;

        Type resultType = sig->second.type;
        if (resultType.declarator.empty()) return dummy;
        resultType.declarator.pop_back();

        for (auto& player : body) {
            if (player.ID != bodyID) continue;

            std::vector<long long> ids;
            ids.reserve(player.owned_mesh.size());

            for (PhysicalMesh& mesh : player.owned_mesh) {
                ++sID;
                mesh.ID = static_cast<int>(sID);
                ids.push_back(static_cast<long long>(mesh.ID));
                meshs.push_back(std::move(mesh));
            }
            player.owned_mesh.clear();

            const size_t bytes = ids.size() * sizeof(long long);
            unsigned char* data = bytes ? new unsigned char[bytes] : nullptr;
            if (bytes) memcpy(data, ids.data(), bytes);

            View view{bytes, data};
            Object result{resultType, vm->cache + vm->cache_ptr};
            result.srcPos = x[0].srcPos;
            vm->InitializeObjectFunctionPointers(vm, &result);
            memcpy(vm->cache + vm->cache_ptr, &view, sizeof(View));
            vm->cache_ptr += sizeof(View);
            return result;
        }

        printf("ExtractOwnedMeshes ERROR: PlayerBody %lld not found\n", bodyID);
        return dummy;
    }
    inline static Object (*ExtractOwnedMeshesHandlerF)(Interpreter *vm, Object *x, size_t n) = ExtractOwnedMeshesHandler;

    static inline Object ReturnOwnedMeshHandler(Interpreter *vm, Object *x, size_t n) {
        if (!vm || !x || n < 2 || !x[0].value || !x[1].value) return dummy;

        long long bodyID = 0;
        memcpy(&bodyID, x[0].value, sizeof(long long));

        View idView{};
        memcpy(&idView, x[1].value, sizeof(View));
        if (!idView.ptr || idView.size < sizeof(long long)) return dummy;
        if (idView.size % sizeof(long long) != 0) {
            printf("ReturnOwnedMesh ERROR: malformed mesh ID array\n");
            return dummy;
        }

        PlayerBody* target = nullptr;
        for (auto& player : body) {
            if (player.ID == bodyID) {
                target = &player;
                break;
            }
        }
        if (!target) {
            printf("ReturnOwnedMesh ERROR: PlayerBody %lld not found\n", bodyID);
            return dummy;
        }

        const size_t count = idView.size / sizeof(long long);
        const auto* rawIDs = static_cast<const long long*>(idView.ptr);
        std::vector<int> ids;
        ids.reserve(count);
        std::unordered_set<int> wanted;
        wanted.reserve(count);

        for (size_t i = 0; i < count; ++i) {
            const int id = static_cast<int>(rawIDs[i]);
            if (wanted.insert(id).second) ids.push_back(id);
        }

        std::vector<PhysicalMesh> returned;
        returned.reserve(ids.size());
        for (int id : ids) {
            auto it = std::find_if(meshs.begin(), meshs.end(),
                [id](const PhysicalMesh& mesh) { return mesh.ID == id; });
            if (it != meshs.end()) returned.push_back(std::move(*it));
        }

        for (size_t i = meshs.size(); i > 0; --i) {
            const size_t index = i - 1;
            if (wanted.find(meshs[index].ID) == wanted.end()) continue;

            if (activeSelection.type == SELECT_MESH) {
                if (activeSelection.index == static_cast<int>(index)) {
                    activeSelection.Clear();
                } else if (activeSelection.index > static_cast<int>(index)) {
                    activeSelection.index--;
                }
            }
            meshs.erase(meshs.begin() + static_cast<std::ptrdiff_t>(index));
        }

        target->owned_mesh.insert(
            target->owned_mesh.end(),
            std::make_move_iterator(returned.begin()),
            std::make_move_iterator(returned.end())
        );
        return dummy;
    }
    inline static Object (*ReturnOwnedMeshHandlerF)(Interpreter *vm, Object *x, size_t n) = ReturnOwnedMeshHandler;

    static void setCffiGeneric(Interpreter *interp) {
        if (!interp || interp->scope.empty()) return;
        printf("\nloading stdlib.");
        Type VertexType{};
        for (auto& v : interp->scope[0].map) {
            if (v.first == "ReadVertex(INT_T, INT_T, )" || v.first == "ReadInitialVertex(INT_T, INT_T, )") {
                VertexType = v.second.type;
                if (!VertexType.declarator.empty()) VertexType.declarator.pop_back();
                break;
            }
        }

        std::string vertexTypeStr = get_Type_String(VertexType);
        std::string write_sig = "WriteVertex(INT_T, INT_T, " + vertexTypeStr + ", )";
        std::string write_initial_sig = "WriteInitialVertex(INT_T, INT_T, " + vertexTypeStr + ", )";

        Type ConstraintType{};
        for (auto& v : interp->scope[0].map) {
            if (v.first == "ReadDistanceConstraint(INT_T, INT_T, )") {
                ConstraintType = v.second.type;
                if (!ConstraintType.declarator.empty()) ConstraintType.declarator.pop_back();
                break;
            }
        }
        std::string constraintTypeStr = get_Type_String(ConstraintType);
        std::string write_constraint_sig = "WriteDistanceConstraint(INT_T, INT_T, " + constraintTypeStr + ", )";
        std::string addMeshSig = "AddMesh(" + vertexTypeStr + "[0], " + constraintTypeStr + "[0], INT_T[3][0], )";
        Type RopeType{};
        for (auto& v : interp->scope[0].map) {
            if (v.first == "ReadRope(INT_T, )") {
                RopeType = v.second.type;
                if (!RopeType.declarator.empty()) RopeType.declarator.pop_back();
                break;
            }
        }
        std::string ropeTypeStr = get_Type_String(RopeType);
        std::string ropeAddSig = "RopeAdd(" + ropeTypeStr + ", )";
        std::string writeRopeSig = "WriteRope(INT_T, " + ropeTypeStr + ", )";

        Type CameraType{};
        for (auto& v : interp->scope[0].map) {
            if (v.first == "ReadCamera(CHAR_T[0], )") {
                CameraType = v.second.type;
                if (!CameraType.declarator.empty()) CameraType.declarator.pop_back();
                break;
            }
        }
        std::string cameraTypeStr = get_Type_String(CameraType);
        std::string writeCameraSig = "WriteCamera(CHAR_T[0], " + cameraTypeStr + ", )";

        bindCffi(interp, "Open(CHAR_T[0], CHAR_T[0], )", &OpenFileHandlerF);
        bindCffi(interp, "Read(INT_T, INT_T, )", &ReadFileHandlerF);
        bindCffi(interp, "Write(INT_T, CHAR_T[0], )", &WriteFileHandlerF);
        bindCffi(interp, "Close(INT_T, )", &CloseFileHandlerF);

        bindCffi(interp, "ClearShaders(CHAR_T[0], )", &ClearShadersHandlerF);
        bindCffi(interp, "NewShader(CHAR_T[0], INT_T, FLOAT_T[0], )", &NewShaderHandlerF);
        bindCffi(interp, "NewCamera(CHAR_T[0], )", &NewCameraHandlerF);
        bindCffi(interp, "ReadCamera(CHAR_T[0], )", &ReadCameraHandlerF);
        bindCffi(interp, writeCameraSig, &WriteCameraHandlerF);

        bindCffi(interp, "GetContactAmount(INT_T, )", &GetContactAmountHandlerF);

        bool hasReadContact = false;
        for (auto& v : interp->scope[0].map) {
            if (v.first == "readContact(INT_T, INT_T, )") {
                hasReadContact = true;
                break;
            }
        }
        if (hasReadContact) {
            bindCffi(interp, "readContact(INT_T, INT_T, )", &ReadContactHandlerF);
        }

        bindCffi(interp, "GetFireCount()", &GetFireCountHandlerF);
        bindCffi(interp, "NewFire()", &NewFireHandlerF);
        Type FireType{};
        for (auto& v : interp->scope[0].map) {
            if (v.first == "ReadFire(INT_T, )") {
                FireType = v.second.type;
                if (!FireType.declarator.empty()) FireType.declarator.pop_back();
                break;
            }
        }
        std::string fireTypeStr = get_Type_String(FireType);
        std::string writeFireSig = "WriteFire(INT_T, " + fireTypeStr + ", )";
        bindCffi(interp, "ReadFire(INT_T, )", &ReadFireHandlerF);
        bindCffi(interp, writeFireSig, &WriteFireHandlerF);

        bindCffi(interp, addMeshSig, &AddMeshHandlerF);
        bindCffi(interp, "Delete(INT_T, )", &DeleteHandleF);
        bindCffi(interp, "DeleteRope(INT_T, )", &DeleteRopeHandlerF);
        bindCffi(interp, "GetRopeCount()", &GetRopeCountHandlerF);
        bindCffi(interp, "ReadRope(INT_T, )", &ReadRopeHandlerF);
        bindCffi(interp, ropeAddSig, &RopeAddHandlerF);
        bindCffi(interp, writeRopeSig, &WriteRopeHandlerF);
        bindCffi(interp, "LoadSurface(CHAR_T[0], )", &LoadSurfaceHandlerF);

        bindCffi(interp, write_constraint_sig, &WriteDistanceConstraintF);
        bindCffi(interp, "GetDistanceConstraintCount(INT_T, )", &GetDistanceConstraintCountF);
        bindCffi(interp, "ReadDistanceConstraint(INT_T, INT_T, )", &ReadDistanceConstraintF);
        bindCffi(interp, write_sig, &WriteMeshVertexF);
        bindCffi(interp, write_initial_sig, &WriteInitialVertexF);
        bindCffi(interp, "Reset(INT_T, )", &ResetF);
        bindCffi(interp, "print(CHAR_T[0], )", &PrintHandlerF);
        bindCffi(interp, "IsKeyPressed(CHAR_T[0], )", &IsKeyPressedHandlerF);
        bindCffi(interp, "GetVertexCount(INT_T, )", &GetVertexCountF);
        bindCffi(interp, "GetInitialVertexCount(INT_T, )", &GetInitialVertexCountF);
        bindCffi(interp, "ReadVertex(INT_T, INT_T, )", &ReadMeshVertexF);
        bindCffi(interp, "ReadInitialVertex(INT_T, INT_T, )", &ReadInitialVertexF);
        bindCffi(interp, "ReadMeshFlag(INT_T, )", &ReadMeshFlagF);
        bindCffi(interp, "WriteMeshFlag(INT_T, INT_T, )", &WriteMeshFlagF);
        bindCffi(interp, "GetMeshArray()", &GetMeshArrayHandleF);
        bindCffi(interp, "GenericButton(CHAR_T[0], INT_T, INT_T, INT_T, INT_T, )", &GenericButtonHandlerF);
        bindCffi(interp, "AddMeshButton(CHAR_T[0], CHAR_T[0], INT_T, )", &MeshButtonHandlerF);
        bindCffi(interp, "GenericInputText(CHAR_T[0]*, INT_T, INT_T, INT_T, INT_T, )", &GenericTInputHandlerF);
        bindCffi(interp, "AddSetting(CHAR_T[0], CHAR_T[0], CHAR_T[0]*, )", &AddSettingHandlerF);
        bindCffi(interp, "GenericLabel(CHAR_T[0], INT_T, INT_T, INT_T, )", &TextHandlerF);
        bindCffi(interp, "PushPopup(INT_T, INT_T, INT_T, INT_T, )", &PushPopupHandlerF);
        bindCffi(interp, "PopPopup()", &PopPopupHandlerF);
        bindCffi(interp, "ReadMeshTime(INT_T, )", &ReadMeshTimeF);
        bindCffi(interp, "WriteMeshTime(INT_T, FLOAT_T, )", &WriteMeshTimeF);
        bindCffi(interp, "ReadMeshPower(INT_T, )", &ReadMeshPowerF);
        bindCffi(interp, "WriteMeshPower(INT_T, FLOAT_T, )", &WriteMeshPowerF);
        bindCffi(interp, "ReadMeshGravity(INT_T, )", &ReadMeshGravityF);
        bindCffi(interp, "WriteMeshGravity(INT_T, FLOAT_T, )", &WriteMeshGravityF);
        bindCffi(interp, "GetSelectedMesh()", &SelectedMeshIDF);
        bindCffi(interp, "GetSelectedBody()", &SelectedBodyIDF);
        bindCffi(interp, "SurfaceDimensions(INT_T*, )", &GetSurfaceDimensionsHandlerF);

        Type BodyType{};
        for (auto& v : interp->scope[0].map) {
            if (v.first == "ReadPlayerBody(INT_T, )") {
                BodyType = v.second.type;
                if (!BodyType.declarator.empty()) BodyType.declarator.pop_back();
                break;
            }
        }
        std::string bodyTypeStr = get_Type_String(BodyType);
        std::string writeBodySig = "WritePlayerBody(INT_T, " + bodyTypeStr + ", )";

        bindCffi(interp, "GetBodyArray()", &GetBodyArrayHandlerF);
        bindCffi(interp, "NewBody()", &NewBodyHandlerF);
        bindCffi(interp, "Kill(INT_T, )", &KillBodyHandlerF);
        bindCffi(interp, "ReadPlayerBody(INT_T, )", &ReadPlayerBodyHandlerF);
        bindCffi(interp, writeBodySig, &WritePlayerBodyHandlerF);
        bindCffi(interp, "ExtractOwnedMeshes(INT_T, )", &ExtractOwnedMeshesHandlerF);
        bindCffi(interp, "ReturnOwnedMesh(INT_T, INT_T[0], )", &ReturnOwnedMeshHandlerF);
        bindCffi(interp, "GetTriangleCount(INT_T, )", &GetTriangleCountHandlerF);
        bindCffi(interp, "ReadTriangle(INT_T, INT_T, )", &ReadTriangleHandlerF);
        bindCffi(interp, "WriteTriangle(INT_T, INT_T, INT_T[3], )", &WriteTriangleHandlerF);

        #define BIND_MATH(sig, funcName) bindCffi(interp, sig, &funcName##HandlerF);

        BIND_MATH("abs(INT_T, )", Abs)
        BIND_MATH("sqrt(FLOAT_T, )", Sqrt)
        BIND_MATH("sin(FLOAT_T, )", Sin)
        BIND_MATH("cos(FLOAT_T, )", Cos)
        BIND_MATH("tan(FLOAT_T, )", Tan)
        BIND_MATH("asin(FLOAT_T, )", Asin)
        BIND_MATH("acos(FLOAT_T, )", Acos)
        BIND_MATH("atan(FLOAT_T, )", Atan)
        BIND_MATH("atan2(FLOAT_T, FLOAT_T, )", Atan2)
        BIND_MATH("sinh(FLOAT_T, )", Sinh)
        BIND_MATH("cosh(FLOAT_T, )", Cosh)
        BIND_MATH("tanh(FLOAT_T, )", Tanh)
        BIND_MATH("exp(FLOAT_T, )", Exp)
        BIND_MATH("ln(FLOAT_T, )", Ln)
        BIND_MATH("log10(FLOAT_T, )", Log10)
        BIND_MATH("log(FLOAT_T, FLOAT_T, )", LogBase)
        BIND_MATH("pow(FLOAT_T, FLOAT_T, )", Pow)
        BIND_MATH("ceil(FLOAT_T, )", Ceil)
        BIND_MATH("floor(FLOAT_T, )", Floor)
        BIND_MATH("round(FLOAT_T, )", Round)
        BIND_MATH("atoi(CHAR_T[0], )", Atoi)
        BIND_MATH("atof(CHAR_T[0], )", Atof)
        BIND_MATH("itoa(INT_T, )", Itoa)
        BIND_MATH("ftoa(FLOAT_T, )", Ftoa)
        BIND_MATH("rand()", Rand)
        BIND_MATH("randInt(INT_T, INT_T, )", RandInt)
        BIND_MATH("clamp(FLOAT_T, FLOAT_T, FLOAT_T, )", Clamp)
        BIND_MATH("min(FLOAT_T, FLOAT_T, )", Min)
        BIND_MATH("max(FLOAT_T, FLOAT_T, )", Max)
        BIND_MATH("lerp(FLOAT_T, FLOAT_T, FLOAT_T, )", Lerp)
        BIND_MATH("seed(INT_T, )", Seed)
    }

    Node f;
    TypeChecker s;
    void init() {
        ResetOpenFiles();

        Lexer S = Lexer(code.c_str(), "code");
        S.lex();

        Parser x = Parser(S);
        f = x.line();
        s = {{{}}, S.filename, S.code};
        s.Check(f);
        if (s.has_error) {
            std::cerr << "Semantic check failed. Halting compiler execution.\n";
            return;
        }

        s.Check2(f);
        s.Check3(f);
        s.Check4(f);
        if (s.has_error) {
            std::cerr << "Semantic check failed during tree alterations. Halting.\n";
            return;
        }

        f = s.OptimizeReferences(f);
        track_interpreter_allocs = true;
        Interpreter vmC = Interpreter(s.Large, S.filename, S.code);
        vmC.T_array = s.T_array;
        if (modtype == ModType::GENERIC)
            C_InteruptHandler(setCffiGeneric);
        vm = vmC;
        Object result = vm.Evaluate(f);
        FILECACHE.clear();
        NAMECACHE.clear();

        vm.cache_ptr = 0;
        vm.temps.clear();
        dummy.srcPos.Code = code.c_str();
        dummy.srcPos.Fname = "code";
        callfunc("setup()");
    }

    void update(SDL_Window  *window) {
        dummy.srcPos.Code = code.c_str();
        dummy.srcPos.Fname = "code";
        auto it = vm.scope[0].map.find("mouse_position");
        long long t[2];
        if (it != vm.scope[0].map.end() && it->second.value != nullptr) {
            float a, b;
            SDL_GetMouseState(&a, &b);
            t[0] = a;
            t[1] = b;
            it->second.value = t;
        }

        it = vm.scope[0].map.find("window_size");
        long long c[2];
        if (it != vm.scope[0].map.end() && it->second.value != nullptr) {
            int a, b;
            SDL_GetWindowSize(window, &a, &b);
            c[0] = a;
            c[1] = b;
            it->second.value = c;
        }

        it = vm.scope[0].map.find("mouse_click");
        long long d[3];
        if (it != vm.scope[0].map.end() && it->second.value != nullptr) {
            int dv = SDL_GetMouseState(NULL, NULL);
            d[0] = dv & SDL_BUTTON_MASK(SDL_BUTTON_LEFT);
            d[1] = dv & SDL_BUTTON_MASK(SDL_BUTTON_MIDDLE);
            d[2] = dv & SDL_BUTTON_MASK(SDL_BUTTON_RIGHT);
            it->second.value = d;
        }

        it = vm.scope[0].map.find("dt");
        double det = deltaTime;
        if (it != vm.scope[0].map.end() && it->second.value != nullptr) {
            it->second.value = &det;
        }
        if (profile) {    int ticks_1 = SDL_GetTicks();
        callfunc("update()");
            int ticks_2 = SDL_GetTicks();
            printf("%u\n", ticks_2-ticks_1);
        } else {
            callfunc("update()");
        }
    }

    void callfunc(const std::string& name) {
        if (vm.scope.empty()) return;
        vm.cache_ptr = 0;
        vm.temps.clear();
        auto it = vm.scope[0].map.find(name);
        if (it != vm.scope[0].map.end() && it->second.value != nullptr) {
            vm.cache_ptr = 0;
            vm.temps.clear();
            Node* func_node = *static_cast<Node**>(it->second.value);
            if (func_node != nullptr) {
                vm.Evaluate(*func_node);
            }
        }
    }
};