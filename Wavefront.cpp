#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <algorithm>
#include <limits>
#include <glm/glm.hpp>


PhysicalMesh LoadPhysicalMeshFromOBJ(
    const std::string& filepath,
    const glm::vec3& center,
    const glm::vec3& size,
    float mpv,
    float stiffness,
    float damping,
    float friction,
    float restitution,
    SDL_Surface* surface = nullptr
) {
    PhysicalMesh mesh;
    std::ifstream file(filepath);

    if (!file.is_open()) {
        return mesh; 
    }

    std::vector<glm::vec3> raw_positions;
    std::vector<glm::vec2> raw_uvs;
    struct RawFaceRef { int v; int vt; };
    std::vector<std::vector<RawFaceRef>> raw_faces;

    std::string line;
    while (std::getline(file, line)) {
        std::istringstream iss(line);
        std::string prefix;
        iss >> prefix;

        if (prefix == "v") {
            glm::vec3 pos;
            iss >> pos.x >> pos.y >> pos.z;
            raw_positions.push_back(pos);
        } 
        else if (prefix == "vt") {
            glm::vec2 uv;
            iss >> uv.x >> uv.y;
            raw_uvs.push_back(uv);
        } 
        else if (prefix == "f") {
            std::vector<RawFaceRef> face;
            std::string vertexStr;

            while (iss >> vertexStr) {
                std::replace(vertexStr.begin(), vertexStr.end(), '/', ' ');
                std::istringstream vss(vertexStr);

                int v = 0, vt = 0, vn = 0;
                vss >> v;
                if (v < 0) v = (int)raw_positions.size() + v + 1;

                if (vss >> vt) {
                    if (vt < 0) vt = (int)raw_uvs.size() + vt + 1;
                }
                face.push_back({v - 1, vt - 1});
            }
            if (face.size() >= 3) {
                raw_faces.push_back(face);
            }
        }
    }

    if (raw_positions.empty() || raw_faces.empty()) {
        return mesh;
    }

    // 1. Compute local bounds and transform directly to target bounding box [center, center + size]
    glm::vec3 localMin(std::numeric_limits<float>::max());
    glm::vec3 localMax(std::numeric_limits<float>::lowest());
    for (const auto& p : raw_positions) {
        localMin = glm::min(localMin, p);
        localMax = glm::max(localMax, p);
    }

    glm::vec3 localSize = localMax - localMin;
    if (localSize.x < 0.0001f) localSize.x = 1.0f;
    if (localSize.y < 0.0001f) localSize.y = 1.0f;
    if (localSize.z < 0.0001f) localSize.z = 1.0f;

    std::vector<glm::vec3> transformed_positions(raw_positions.size());
    for (size_t i = 0; i < raw_positions.size(); ++i) {
        glm::vec3 norm = (raw_positions[i] - localMin) / localSize;
        transformed_positions[i] = center + norm * size;
    }

    // 2. Vertex Creation Helper
    auto createVertex = [&](const glm::vec3& pos, const glm::vec2& uv) -> int {
        PhysicalVertex v;
        v.position = pos;
        v.prevPosition = pos;
        v.velocity = glm::vec3(0.0f);
        v.mass = mpv;
        v.invMass = (mpv > 0.0001f) ? 1.0f / mpv : 0.0f;
        v.friction = friction;
        v.restitution = restitution;
        v.surface = surface;
        v.UV = uv;

        int index = (int)mesh.vertices.size();
        mesh.vertices.push_back(v);
        return index;
    };

    // 3. Spatial Vertex Welding
    float weldThreshold = 0.001f;
    auto getOrAddWeldedVertex = [&](const glm::vec3& pos, const glm::vec2& uv) -> int {
        for (int i = 0; i < (int)mesh.vertices.size(); ++i) {
            if (glm::distance(mesh.vertices[i].position, pos) <= weldThreshold) {
                return i;
            }
        }
        return createVertex(pos, uv);
    };

    // 4. Process faces and filter degenerate geometry
    for (const auto& face : raw_faces) {
        std::vector<int> weldedIndices;
        for (const auto& ref : face) {
            glm::vec3 pos = (ref.v >= 0 && ref.v < (int)transformed_positions.size()) ? transformed_positions[ref.v] : glm::vec3(0.0f);
            glm::vec2 uv = (ref.vt >= 0 && ref.vt < (int)raw_uvs.size()) ? raw_uvs[ref.vt] : glm::vec2(0.0f);
            weldedIndices.push_back(getOrAddWeldedVertex(pos, uv));
        }

        int i0 = weldedIndices[0];
        for (size_t i = 1; i < weldedIndices.size() - 1; ++i) {
            int i1 = weldedIndices[i];
            int i2 = weldedIndices[i + 1];

            if (i0 != i1 && i1 != i2 && i2 != i0) {
                mesh.triangles.push_back({i0, i1, i2});
            }
        }
    }

    // 5. Compute Centroid Core
    glm::vec3 centroid(0.0f);
    if (!mesh.vertices.empty()) {
        for (const auto& v : mesh.vertices) {
            centroid += v.position;
        }
        centroid /= static_cast<float>(mesh.vertices.size());
    }
    int internalCenter = createVertex(centroid, glm::vec2(0.5f));

    // 6. Constraints Generation
    std::unordered_set<uint64_t> uniqueEdgePairs;

    auto addConstraint = [&](int a, int b, float s, float d) {
        if (a == b || a < 0 || b < 0)
            return;

        int lo = std::min(a, b);
        int hi = std::max(a, b);
        uint64_t key = ((uint64_t)(uint32_t)lo << 32) | (uint32_t)hi;

        if (!uniqueEdgePairs.insert(key).second)
            return;

        float restLen = glm::length(
            mesh.vertices[a].position -
            mesh.vertices[b].position
        );

        if (restLen < 0.001f) 
            return;

        mesh.constraints.push_back({
            a, b, restLen, s, d, 0.0f
        });
    };

    // A. Surface triangle edge constraints
    for (const auto& tri : mesh.triangles) {
        addConstraint(tri.v0, tri.v1, stiffness, damping);
        addConstraint(tri.v1, tri.v2, stiffness, damping);
        addConstraint(tri.v2, tri.v0, stiffness, damping);
    }

    
    // B. Tetrahedral cross-bracing
    struct EdgeKey {
        int v0, v1;
        bool operator==(const EdgeKey& o) const { return v0 == o.v0 && v1 == o.v1; }
    };
    struct EdgeHash {
        size_t operator()(const EdgeKey& k) const { return std::hash<int>()(k.v0) ^ (std::hash<int>()(k.v1) << 1); }
    };

    std::unordered_map<EdgeKey, std::vector<int>, EdgeHash> edgeToThirdVertexMap;
    auto registerEdge = [&](int a, int b, int third) {
        int lo = std::min(a, b);
        int hi = std::max(a, b);
        edgeToThirdVertexMap[{lo, hi}].push_back(third);
    };

    for (const auto& tri : mesh.triangles) {
        registerEdge(tri.v0, tri.v1, tri.v2);
        registerEdge(tri.v1, tri.v2, tri.v0);
        registerEdge(tri.v2, tri.v0, tri.v1);
    }

    for (const auto& pair : edgeToThirdVertexMap) {
        const auto& thirds = pair.second;
        if (thirds.size() == 2 &&thirds[0] != thirds[1]) {
            addConstraint(thirds[0], thirds[1], stiffness, damping);
        }
    }

    // C. OPTIMIZED SPARSENESS: Only anchor vertices that sit on the outer extremes (peaks/corners) 
    // to the center, or sample every Nth vertex to prevent lag while keeping volume locked.
    for (int i = 0; i < internalCenter; ++i) {
        float distFromCenter = glm::distance(mesh.vertices[i].position, centroid);
        
        // Only connect surface vertices that are far out toward the shell boundary, 
        // and skip vertices in between to keep constraint count minimal and lightning-fast.
        if (distFromCenter > 0.3f * std::max({size.x, size.y, size.z}) && (i % 4 == 0)) {
            addConstraint(internalCenter, i, stiffness, damping);
        }
    }

    mesh.RecalculateBounds();
    mesh.FLAGS = 0;

    return mesh;
}






















