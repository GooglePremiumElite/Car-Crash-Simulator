
#define GLM_ENABLE_EXPERIMENTAL 
#include <stdio.h>
#include <math.h>
#include <float.h>
#include <algorithm>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <string>
#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h> 
#include <SDL3_ttf/SDL_ttf.h> 
#include <glm/glm.hpp>
#include <glm/common.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtx/euler_angles.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <optional>
#include <fstream>
SDL_Surface *grass;
SDL_Surface *explosion;
inline Uint8* GetPixelPtr(SDL_Surface* surface, int x, int y) {
    if (!surface || !surface->pixels) return nullptr;
    const SDL_PixelFormatDetails* details = SDL_GetPixelFormatDetails(surface->format);
    int bpp = details ? details->bytes_per_pixel : 4;
    return static_cast<Uint8*>(surface->pixels) + (y * surface->pitch) + (x * bpp);
}Uint32 ReadPixel(SDL_Surface* surface, int x, int y) {
    Uint8* p = GetPixelPtr(surface, x, y);
    if (!p) return 0;
    const SDL_PixelFormatDetails* details = SDL_GetPixelFormatDetails(surface->format);
    int bpp = details ? details->bytes_per_pixel : 4;    switch (bpp) {
        case 1: return *p;
        case 2: return *reinterpret_cast<Uint16*>(p);
        case 3:
            #if SDL_BYTEORDER == SDL_BIG_ENDIAN
                return (p[0] << 16) | (p[1] << 8) | p[2];
            #else
                return p[0] | (p[1] << 8) | (p[2] << 16);
            #endif
        case 4: return *reinterpret_cast<Uint32*>(p);
        default: return 0;
    }
}void WritePixel(SDL_Surface* surface, int x, int y, Uint32 pixelColor) {
    Uint8* p = GetPixelPtr(surface, x, y);
    if (!p) return;
    const SDL_PixelFormatDetails* details = SDL_GetPixelFormatDetails(surface->format);
    int bpp = details ? details->bytes_per_pixel : 4;    switch (bpp) {
        case 1: *p = static_cast<Uint8>(pixelColor); break;
        case 2: *reinterpret_cast<Uint16*>(p) = static_cast<Uint16>(pixelColor); break;
        case 3:
            #if SDL_BYTEORDER == SDL_BIG_ENDIAN
                p[0] = (pixelColor >> 16) & 0xFF;
                p[1] = (pixelColor >> 8) & 0xFF;
                p[2] = pixelColor & 0xFF;
            #else
                p[0] = pixelColor & 0xFF;
                p[1] = (pixelColor >> 8) & 0xFF;
                p[2] = (pixelColor >> 16) & 0xFF;
            #endif
            break;
        case 4: *reinterpret_cast<Uint32*>(p) = pixelColor; break;
    }
}struct PhysicalVertex {
    glm::vec3 position{0.0f};
    glm::vec3 prevPosition{0.0f}; 
    SDL_Surface* surface = nullptr;
    glm::vec2 UV{0.0f};
    glm::vec3 velocity{0.0f};
    float mass = 1.0f;
    float invMass = 1.0f;
    float friction = 0.5f;
    float restitution = 0.0f;
    float bFactor = 0.5;
    float coef = 1;
    float flammability = 10;
};struct DistanceConstraint {
    int indexA;
    int indexB;
    float restLength;
    float stiffness;
    float damping; 
    float lambda;
};struct TriangleFace {
    int v0;
    int v1;
    int v2;
    float flip = 0;
};
struct AABB {
    glm::vec3 minP{FLT_MAX};
    glm::vec3 maxP{-FLT_MAX};    void Expand(const glm::vec3& p) {
        minP = glm::min(minP, p);
        maxP = glm::max(maxP, p);
    }    bool Intersects(const AABB& other) const {
        return (minP.x <= other.maxP.x && maxP.x >= other.minP.x) &&
               (minP.y <= other.maxP.y && maxP.y >= other.minP.y) &&
               (minP.z <= other.maxP.z && maxP.z >= other.minP.z);
    }    bool IntersectsSegment(const glm::vec3& start, const glm::vec3& end) const {
        glm::vec3 d = end - start;
        float tmin = 0.0f, tmax = 1.0f;
        for (int i = 0; i < 3; ++i) {
            if (std::abs(d[i]) < 1e-7f) {
                if (start[i] < minP[i] || start[i] > maxP[i]) return false;
            } else {
                float ood = 1.0f / d[i];
                float t1 = (minP[i] - start[i]) * ood;
                float t2 = (maxP[i] - start[i]) * ood;
                if (t1 > t2) std::swap(t1, t2);
                tmin = std::max(tmin, t1);
                tmax = std::min(tmax, t2);
                if (tmin > tmax) return false;
            }
        }
        return true;
    }
};
int BOMB = 1;
int GUN = 2;
int EQUIPABLE = 4;
int HITBOMB = 8;
int ENGINE = 16;
int FLAMETHROWER = 32;
        glm::vec3 gravity = glm::vec3(
            0.0f,
            9.81f,
            0.0f
        );
struct PhysicalMesh {
    std::vector<PhysicalVertex> vertices;
    std::vector<DistanceConstraint> constraints;
    std::vector<TriangleFace> triangles;
    AABB boundingBox;
    float gravityScale = 1.0f;
    int OL = 0;
    int appliedForce = 0;
    int br = 1;
    int FLAGS = 0;
    float time = 0.0f;
    float power = 0.0f;
    int stop = 1;
    int ID = 0;
    std::vector<PhysicalVertex> InitialVertices;
    static constexpr float MAX_PENETRATION_DEPTH = 0.03f;
    static constexpr float MAX_SPEED = 25.0f;
    static constexpr float CONTACT_SLOP = 0.001f;
   static constexpr float BAUMGARTE = 0.12f;
    static constexpr float MAX_BIAS = 6.0f;
    static constexpr float MAX_CONTACT_IMPULSE = 1000000.0f;
   static constexpr float MAX_FRICTION_IMPULSE = 5000.0f;
   static constexpr float DISTANCE_BAUMGARTE = 0.4f;
   static constexpr float EPSILON = 1e-7f;
    float frq = 0.1;
    int HAS_COLLIDE;
    int carried;
    void RecalculateBounds() {
        boundingBox = AABB();
        for (const auto& v : vertices) {
            boundingBox.Expand(v.position);
            boundingBox.Expand(v.prevPosition);
        }
    }
   void ApplyForce(const glm::vec3& force) {
        for (auto& v : vertices) {
            if (v.invMass > 0.0f) {
                v.velocity += force * v.invMass;
            }
        }
    }
   struct Contact {
        PhysicalVertex* vertex = nullptr;
        PhysicalVertex* tri0 = nullptr;
        PhysicalVertex* tri1 = nullptr;
        PhysicalVertex* tri2 = nullptr;
        glm::vec3 normal{0.0f};
float u = 0.0f;
        float v = 0.0f;
        float w = 0.0f;
        float penetration = 0.0f;
        float friction = 0.0f;
        float restitution = 0.0f;
float normalImpulse = 0.0f;
        int ID;
glm::vec3 frictionImpulse{0.0f};
    };
std::vector<Contact> contacts;
   static bool GetBarycentric(
        const glm::vec3& p,
        const glm::vec3& a,
        const glm::vec3& b,
        const glm::vec3& c,
        float& u,
        float& v,
        float& w
    ) {
        glm::vec3 v0 = b - a;
        glm::vec3 v1 = c - a;
        glm::vec3 v2 = p - a;
        float d00 = glm::dot(v0, v0);
        float d01 = glm::dot(v0, v1);
        float d11 = glm::dot(v1, v1);
        float d20 = glm::dot(v2, v0);
        float d21 = glm::dot(v2, v1);
        float denom =
            d00 * d11 -
            d01 * d01;
        if (std::abs(denom) < EPSILON) {
            return false;
        }
        v =
            (d11 * d20 -
             d01 * d21) /
            denom;
        w =
            (d00 * d21 -
             d01 * d20) /
            denom;
        u = 1.0f - v - w;
        return
            u >= -0.05f &&
            v >= -0.05f &&
            w >= -0.05f;
    }
   static glm::vec3 GetTriangleVelocity(
        const Contact& c
    ) {
        return
            c.tri0->velocity * c.u +
            c.tri1->velocity * c.v +
            c.tri2->velocity * c.w;
    }
   static float GetTriangleInvMass(
        const Contact& c
    ) {
        return
            c.tri0->invMass * c.u * c.u +
            c.tri1->invMass * c.v * c.v +
            c.tri2->invMass * c.w * c.w;
    }
    static void ApplyTriangleImpulse(
        Contact& c,
        const glm::vec3& impulse
    ) {
        if (c.tri0->invMass > 0.0f) {
            c.tri0->velocity -=
                impulse *
                (c.tri0->invMass * c.u);
        }
        if (c.tri1->invMass > 0.0f) {
            c.tri1->velocity -=
                impulse *
                (c.tri1->invMass * c.v);
        }
        if (c.tri2->invMass > 0.0f) {
            c.tri2->velocity -=
                impulse *
                (c.tri2->invMass * c.w);
        }
    }
   static bool BuildContact(
        PhysicalVertex& vertex,
        PhysicalVertex* tri[3],
        const glm::vec3& inputNormal,
        Contact& contact
    ) {
        glm::vec3 normal = inputNormal;
        float normalLength =
            glm::length(normal);
        if (normalLength < EPSILON) {
            return false;
        }
        normal /= normalLength;
        float dist =
            glm::dot(
                vertex.position -
                tri[0]->position,
                normal
            );
        /*
            We only care about vertices that are on or slightly
            behind the triangle plane.
            The -0.25 limit prevents very distant geometry from
            suddenly becoming a collision constraint.
        */
        if (dist >= CONTACT_SLOP ||
            dist <= -0.25f) {
            return false;
        }
        glm::vec3 projected =
            vertex.position -
            normal * dist;
        float u;
        float v;
        float w;
        if (!GetBarycentric(
                projected,
                tri[0]->position,
                tri[1]->position,
                tri[2]->position,
                u,
                v,
                w)) {
            return false;
        }
        float penetration =
            -dist + CONTACT_SLOP;
        if (penetration <= 0.0f) {
            return false;
        }
        contact.vertex = &vertex;
        contact.tri0 = tri[0];
        contact.tri1 = tri[1];
        contact.tri2 = tri[2];
        contact.normal = normal;
        contact.u = u;
        contact.v = v;
        contact.w = w;
        contact.penetration =
            std::min(
                penetration,
                MAX_PENETRATION_DEPTH
            );
        float triangleFriction =
            u * tri[0]->friction +
            v * tri[1]->friction +
            w * tri[2]->friction;
        contact.friction =
            std::sqrt(
                std::max(
                    0.0f,
                    vertex.friction *
                    triangleFriction
                )
            );
        float triangleRestitution =
            u * tri[0]->restitution +
            v * tri[1]->restitution +
            w * tri[2]->restitution;
        contact.restitution =
            std::max(
                vertex.restitution,
                triangleRestitution
            );
        contact.normalImpulse = 0.0f;
        contact.frictionImpulse =
            glm::vec3(0.0f);
        return true;
    }
static void SolveDistancePGS(
    DistanceConstraint& c,
    std::vector<PhysicalVertex>& verts,
    float dt
) {
    if (c.indexA < 0 ||
        c.indexB < 0 ||
        c.indexA >= static_cast<int>(verts.size()) ||
        c.indexB >= static_cast<int>(verts.size())) {
        return;
    }
    PhysicalVertex& A = verts[c.indexA];
    PhysicalVertex& B = verts[c.indexB];
    const float wA = A.invMass;
    const float wB = B.invMass;
    const float wSum = wA + wB;
    if (wSum <= EPSILON)
        return;
   glm::vec3 delta = A.position - B.position;
    float length = glm::length(delta);
    if (length <= EPSILON)
        return;
    glm::vec3 normal = delta / length;
   const float C = length - c.restLength;
   const glm::vec3 relativeVelocity = A.velocity - B.velocity;
    const float relativeVelocityNormal =
        glm::dot(relativeVelocity, normal);
   float bias = 0.0f;
    if (dt > EPSILON && std::abs(C) > 0.0001f) {
        bias = DISTANCE_BAUMGARTE * C / dt * c.stiffness;
        bias = glm::clamp(bias, -MAX_BIAS / dt * 0.016f, MAX_BIAS / dt * 0.016f);
    }
   const float damping = std::max(0.0f, c.damping);
    const float rhs =
        relativeVelocityNormal * (1.0f + damping) +
        bias;
   const float deltaLambda = -rhs / wSum;
   const float oldLambda = c.lambda;
    c.lambda = glm::clamp(
        oldLambda + deltaLambda,
        -MAX_CONTACT_IMPULSE,
        MAX_CONTACT_IMPULSE
    );
   const float appliedLambda = c.lambda - oldLambda;
    const glm::vec3 impulse = normal * appliedLambda;
   if (wA > 0.0f)
        A.velocity += impulse * wA;
    if (wB > 0.0f)
        B.velocity -= impulse * wB;
}
   int tracker = 0;
    static void SolveContactPGS(
        Contact& c,
        float dt
    ) {
        if (!c.vertex ||
            !c.tri0 ||
            !c.tri1 ||
            !c.tri2) {
            return;
        }
        float wVertex =
            c.vertex->invMass;
        float wTriangle =
            GetTriangleInvMass(c);
        float effectiveMass =
            wVertex +
            wTriangle;
        if (effectiveMass <= EPSILON) {
            return;
        }
        glm::vec3 triangleVelocity =
            GetTriangleVelocity(c);
        glm::vec3 relativeVelocity =
            c.vertex->velocity -
            triangleVelocity;
        float normalVelocity =
            glm::dot(
                relativeVelocity,
                c.normal
            );
        float bias = 0.0f;
        float penetrationError =
            std::max(
                c.penetration -
                CONTACT_SLOP,
                0.0f
            );
        if (dt > EPSILON &&
            penetrationError > 0.0f) {
            bias =
                BAUMGARTE *
                penetrationError /
                dt;
            bias =
                std::min(
                    bias,
                    MAX_BIAS / dt * 0.016f
                );
        }
        /*
            Restitution only when actually approaching.
            Do not bounce objects that are merely resting.
        */
        float restitutionVelocity = 0.0f;
        if (normalVelocity < -0.5f) {
            restitutionVelocity =
                -c.restitution *
                normalVelocity;
        }
        /*
            Desired normal relative velocity:
                vn - restitution - bias >= 0
        */
        float lambda =
            -(
                normalVelocity -
                restitutionVelocity -
                bias
            ) /
            effectiveMass;
        /*
            Contact is unilateral.
            It can push.
            It cannot pull.
        */
        float oldImpulse =
            c.normalImpulse;
        float newImpulse =
            oldImpulse +
            lambda;
        newImpulse =
            glm::clamp(
                newImpulse,
                0.0f,
                MAX_CONTACT_IMPULSE
            );
        float deltaImpulse =
            newImpulse -
            oldImpulse;
        c.normalImpulse =
            newImpulse;
        if (std::abs(deltaImpulse) > EPSILON) {
            glm::vec3 impulse =
                c.normal *
                deltaImpulse;
            /*
                Vertex gets +J.
            */
            if (wVertex > 0.0f) {
                c.vertex->velocity +=
                    impulse *
                    wVertex;
            }
            /*
                Triangle gets -J.
            */
            ApplyTriangleImpulse(
                c,
                impulse
            );
        }
    }
static void SolveContactFrictionPGS(Contact& c)
{
    if (!c.vertex || !c.tri0 || !c.tri1 || !c.tri2)
        return;
    const float wv = c.vertex->invMass;
    const float w0 = c.tri0->invMass;
    const float w1 = c.tri1->invMass;
    const float w2 = c.tri2->invMass;
    const float K =
        wv +
        w0 * c.u * c.u +
        w1 * c.v * c.v +
        w2 * c.w * c.w;
    if (K <= EPSILON || c.normalImpulse <= EPSILON)
        return;
    glm::vec3 n = c.normal;
    const float nLength = glm::length(n);
    if (nLength <= EPSILON)
        return;
    n /= nLength;
    const float limit =
        std::min(
            std::max(0.0f, c.friction * c.normalImpulse),
            MAX_FRICTION_IMPULSE
        );
    if (limit <= EPSILON)
        return;
   const glm::vec3 relative =
        c.vertex->velocity - GetTriangleVelocity(c);
   const glm::vec3 tangent =
        relative - n * glm::dot(relative, n);
   glm::vec3 oldImpulse =
        c.frictionImpulse -
        n * glm::dot(c.frictionImpulse, n);
   glm::vec3 candidate =
        oldImpulse - tangent / K;
   const float candidateLength = glm::length(candidate);
    if (candidateLength > limit)
        candidate *= limit / candidateLength;
   candidate -= n * glm::dot(candidate, n);
    const glm::vec3 delta = candidate - oldImpulse;
    c.frictionImpulse = candidate;
   if (glm::length(delta) <= EPSILON)
        return;
    c.vertex->velocity += delta * wv;
    ApplyTriangleImpulse(c, delta);
}
   void Update(
        float dt,
        int iterations,
        std::vector<PhysicalMesh>& colliders
    ) {
        if (dt <= 0.0f) {
            return;
        }
        if (tracker) {
            printf("TRACKER LOG: TICK = %i, DT = %f", tracker, dt);
            tracker++;
            int i = -1;
            for (auto& k: vertices) {
                i++;
                printf("[%u]: [%f %f %f], [%f %f %f]\n", i, k.position.x, k.position.y, k.position.z, k.prevPosition.x, k.prevPosition.y, k.prevPosition.z);
            }
        }if (FLAGS & ENGINE && HAS_COLLIDE && fmod(time, frq) < fmod(time - dt, frq)) {
            glm::vec3 initCenter(0.0f);
            glm::vec3 currCenter(0.0f);
            size_t count = std::min(InitialVertices.size(), vertices.size());

            for (size_t i = 0; i < count; ++i) {
                initCenter += InitialVertices[i].position;
                currCenter += vertices[i].position;
            }

            if (count > 0) {
                initCenter /= static_cast<float>(count);
                currCenter /= static_cast<float>(count);

                glm::vec3 crossSum(0.0f);
                float dotSum = 0.0f;

                for (size_t i = 0; i < count; ++i) {
                    glm::vec3 r0 = InitialVertices[i].position - initCenter;
                    glm::vec3 r1 = vertices[i].position - currCenter;
                    crossSum += glm::cross(r0, r1);
                    dotSum += glm::dot(r0, r1);
                }

                float crossLen = glm::length(crossSum);
                if (crossLen > 1e-6f) {
                    glm::vec3 axis = crossSum / crossLen;
                    float angle = atan2(crossLen, dotSum);
                    glm::quat rotDelta = glm::angleAxis(angle, axis);

                    glm::vec3 forwardAxis(0.0f, 0.0f, -1.0f);
                    glm::vec3 offset = glm::normalize(rotDelta * forwardAxis);

                    ApplyForce(-offset * 0.03f / 40.0f * power);
                }
            }
        }
        glm::vec3 initMin(1e30f);
        glm::vec3 initMax(-1e30f);
        for (const auto& v : InitialVertices) {
            initMin = glm::min(initMin, v.position);
            initMax = glm::max(initMax, v.position);
        }
        float initialLength = glm::length(initMax - initMin);
        HAS_COLLIDE = 0;
        for (TriangleFace& s : triangles) {
            s.flip -= dt;
        }
        br = 0;
        time -= dt;
for (auto& c : constraints) {
            c.lambda = 0.0f;
        }
for (auto& vert : vertices) {
            if (vert.position.y > -99.0f) {
                br = 1;
            }
            if (vert.invMass <= 0.0f) {
                continue;
            }
            vert.prevPosition =
                vert.position;
            vert.velocity +=
                gravity * dt * gravityScale;
        }
if (
            time < 0.0f &&
            (FLAGS & BOMB) &&
            stop
        ) {
            stop = 0;
            if (!vertices.empty()) {
                glm::vec3 explosionCenter =
                    vertices[0].position;
                for (auto& collider : colliders) {
                    if (&collider != this)
                    for (auto& vert :
                         collider.vertices) {
                        if (vert.invMass <= 0.0f) {
                            continue;
                        }
                        glm::vec3 diff =
                            vert.position -
                            explosionCenter;
                        float distSq =
                            glm::dot(
                                diff,
                                diff
                            );
                        constexpr float epsSq =
                            0.01f;
                        float dist =
                            std::sqrt(
                                distSq +
                                epsSq
                            );
                        glm::vec3 direction =
                            diff / dist;
                        vert.velocity +=
                            vert.invMass *
                            direction *
                            (
                                power /
                                (distSq +
                                 epsSq)
                            );
                    }
                }
            }
        }
        for (auto& vert : vertices) {
            if (vert.invMass <= 0.0f) {
                vert.velocity = glm::vec3(0.0f);
                continue;
            }
            vert.position =
                vert.prevPosition +
                vert.velocity * dt;
        }
        RecalculateBounds();
        contacts.clear();
        contacts.reserve(
            triangles.size() * 2
        );
        for (PhysicalMesh& otherMesh :
             colliders) {
            if (&otherMesh == this) {
                continue;
            }
            otherMesh.RecalculateBounds();
            if (!boundingBox.Intersects(
                    otherMesh.boundingBox)) {
                continue;
            }
            for (const TriangleFace& triA :
                 triangles) {
                PhysicalVertex* va[3] = {
                    &vertices[triA.v0],
                    &vertices[triA.v1],
                    &vertices[triA.v2]
                };
                glm::vec3 minA =
                    glm::min(
                        va[0]->position,
                        glm::min(
                            va[1]->position,
                            va[2]->position
                        )
                    );
                glm::vec3 maxA =
                    glm::max(
                        va[0]->position,
                        glm::max(
                            va[1]->position,
                            va[2]->position
                        )
                    );
                for (const TriangleFace& triB :
                     otherMesh.triangles) {
                    PhysicalVertex* vb[3] = {
                        &otherMesh.vertices[triB.v0],
                        &otherMesh.vertices[triB.v1],
                        &otherMesh.vertices[triB.v2]
                    };
                    glm::vec3 minB =
                        glm::min(
                            vb[0]->position,
                            glm::min(
                                vb[1]->position,
                                vb[2]->position
                            )
                        );
                    glm::vec3 maxB =
                        glm::max(
                            vb[0]->position,
                            glm::max(
                                vb[1]->position,
                                vb[2]->position
                            )
                        );
                    if (
                        maxA.x < minB.x ||
                        minA.x > maxB.x ||
                        maxA.y < minB.y ||
                        minA.y > maxB.y ||
                        maxA.z < minB.z ||
                        minA.z > maxB.z
                    ) {
                        continue;
                    }
                    glm::vec3 normalB =
                        glm::cross(
                            vb[1]->position -
                                vb[0]->position,
                            vb[2]->position -
                                vb[0]->position
                        );
                    float areaB =
                        glm::length(normalB);
                    if (areaB > EPSILON) {
                        normalB /= areaB;
                        for (int i = 0;
                             i < 3;
                             ++i) {
                            if (
                                va[i]->invMass <=
                                0.0f
                            ) {
                                continue;
                            }
                            Contact contact;
                            contact.ID = otherMesh.ID;
                            if (BuildContact(
                                    *va[i],
                                    vb,
                                    normalB,
                                    contact)) {
                                if (FLAGS & HITBOMB) {
                                    FLAGS =
                                        BOMB;
                                    time =
                                        0.0f;
                                }
                                contacts.push_back(
                                    contact
                                );
                                HAS_COLLIDE = 1;
                            }
                        }
                    }
                    glm::vec3 normalA =
                        glm::cross(
                            va[1]->position -
                                va[0]->position,
                            va[2]->position -
                                va[0]->position
                        );
                    float areaA =
                        glm::length(normalA);
                    if (areaA > EPSILON) {
                        normalA /= areaA;
                        for (int i = 0;
                             i < 3;
                             ++i) {
                            if (
                                vb[i]->invMass <=
                                0.0f
                            ) {
                                continue;
                            }
                            Contact contact;
                            contact.ID = otherMesh.ID;
                            if (BuildContact(
                                    *vb[i],
                                    va,
                                    normalA,
                                    contact)) {
                                contacts.push_back(
                                    contact
                                );
                            }
                        }
                    }
                }
            }
        }
int solverIterations =
            std::max(
                iterations,
                1
            );
        for (int iter = 0;
             iter < solverIterations;
             ++iter) {
            for (auto& c :
                 constraints) {
                SolveDistancePGS(
                    c,
                    vertices,
                    dt
                );
            }
            for (Contact& c :
                 contacts) {
                SolveContactPGS(
                    c,
                    dt
                );
            }
            for (Contact& c :
                 contacts) {
                SolveContactFrictionPGS(
                    c
                );
            }
        }
for (auto& vert :
             vertices) {
            if (vert.invMass <= 0.0f) {
                continue;
            }
            float speed =
                glm::length(
                    vert.velocity
                );
            if (speed > MAX_SPEED) {
                if (speed > EPSILON) {
                    vert.velocity *=
                        MAX_SPEED /
                        speed;
                }
            }
        }
        for (auto& vert :
             vertices) {
            if (vert.invMass <= 0.0f) {
                continue;
            }
            vert.position =
                vert.prevPosition +
                vert.velocity * dt;
        }
RecalculateBounds();
    }
};
int TINT = 0;
struct Shader {
    int type;
    std::vector<float> args;
};
struct PhysicalCamera {
    glm::vec3 position{0.0f, 0.0f, 0.0f};   
    glm::vec3 rotation{0.0f, 0.0f, 0.0f};
    SDL_Surface* outputSurface = nullptr;
    float* depthBuffer = nullptr;
    float fov = 60.0f; 
    std::string name;
    std::vector<Shader> sky_shaders;
    std::vector<Shader> ground_shaders;
};struct WorldEnvironment {
    glm::vec3 ambient;
    glm::vec3 sun;
    glm::vec3 suncolor;
};

struct Color4 { float r, g, b, a; };
enum ShaderID {
    SHADER_TINT = 0,          // add (r, g, b)
    SHADER_GRAY = 1,          // (strength)
    SHADER_BRIGHTNESS = 2,    // (amount)
    SHADER_CONTRAST = 3,      // (factor) 1 = unchanged
    SHADER_INVERT = 4,        // (strength)
    SHADER_MULTIPLY = 5,      // scale (r, g, b)
    SHADER_SEPIA = 6,         // (strength)
    SHADER_SATURATION = 7,    // (factor) 0 = gray, 1 = unchanged
    SHADER_GAMMA = 8,         // (exponent) below 1 brightens
    SHADER_SWAP = 9,          // ()
    SHADER_CHANNEL = 10,      // keep channels, 1 or 0 each
    SHADER_ISOLATE_RED = 11,  // (how much redder than g and b)
    SHADER_POSTERIZE = 12,    // (levels) 2 or more
    SHADER_THRESHOLD = 13,    // (cutoff)
    SHADER_DUOTONE = 14,      // bright color (r, g, b); dark is navy
    SHADER_THERMAL = 15,      // ()
    SHADER_NIGHT_VISION = 16, // (gain)
    SHADER_SOLARIZE = 17,     // (cutoff)
    SHADER_GAMEBOY = 18,      // ()
    SHADER_VIGNETTE = 19,     // (strength)
    SHADER_SPOTLIGHT = 20,    // (center x, center y, radius)
    SHADER_GRADIENT = 21,     // (strength) cool top, warm bottom
    SHADER_SCANLINES = 22,    // (darkness, spacing)
    SHADER_GRID = 23,         // (darkness, spacing)
    SHADER_CHECKER = 24,      // (darkness, square size)
    SHADER_DITHER = 25,       // (amount) put before POSTERIZE
    SHADER_GRAIN = 26,        // (amount, seed, scale)
    SHADER_LETTERBOX = 27,    // (bar height)
    SHADER_SPLIT_GRAY = 28,   // (split x) gray on the left
    SHADER_CROSSHAIR = 29,    // (center x, center y, size)
    SHADER_STRIPES = 30,      // (darkness, stripe width)
    SHADER_FRINGE = 31,       // (strength)
};

inline float Sat(float v) { return std::min(std::max(v, 0.0f), 1.0f); }
inline float Mix(float from, float to, float t) { return from + (to - from) * t; }
inline float Luma(float r, float g, float b) { return 0.299f * r + 0.587f * g + 0.114f * b; }
float k(float x, float y, float a0, float a1, float a2) {
    const int octaves = 5;
    const int baseSeed = static_cast<int>(std::floor(a1));
    const float baseScale = (a2 != 0.0f) ? std::abs(a2) : 1.0f;

    float sum = 0.0f;
    float amp = 0.5f;
    float norm = 0.0f;
    float freq = 1.0f;

    for (int i = 0; i < octaves; ++i) {
        const float cell = baseScale / freq;
        const int octaveSeed = baseSeed + i * 101;
        const float ox = static_cast<float>(baseSeed) * 13.37f * static_cast<float>(i + 1);
        const float oy = static_cast<float>(baseSeed) * 7.91f * static_cast<float>(i + 1);

        const float gx = (x + ox) / cell;
        const float gy = (y + oy) / cell;

        const int x0 = static_cast<int>(std::floor(gx));
        const int y0 = static_cast<int>(std::floor(gy));
        const int x1 = x0 + 1;
        const int y1 = y0 + 1;

        const float tx = gx - static_cast<float>(x0);
        const float ty = gy - static_cast<float>(y0);

        const float sx = tx * tx * tx * (tx * (tx * 6.0f - 15.0f) + 10.0f);
        const float sy = ty * ty * ty * (ty * (ty * 6.0f - 15.0f) + 10.0f);

        auto corner = [&](int ix, int iy) -> float {
            uint32_t h = static_cast<uint32_t>(ix) * 374761393u
                       + static_cast<uint32_t>(iy) * 668265263u
                       + static_cast<uint32_t>(octaveSeed) * 2246822519u;
            h = (h ^ (h >> 13)) * 1274126177u;
            h ^= (h >> 16);
            const float u = static_cast<float>(h & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
            return u * 2.0f - 1.0f;
        };

        const float n00 = corner(x0, y0);
        const float n10 = corner(x1, y0);
        const float n01 = corner(x0, y1);
        const float n11 = corner(x1, y1);

        const float nx0 = glm::mix(n00, n10, sx);
        const float nx1 = glm::mix(n01, n11, sx);
        const float octaveVal = glm::mix(nx0, nx1, sy);

        sum += amp * octaveVal;
        norm += amp;
        amp *= 0.5f;
        freq *= 2.0f;
    }

    const float n = (norm > 0.0f) ? (sum / norm) : 0.0f;
    const float cloud = glm::smoothstep(0.35f, 0.85f, glm::clamp(n * 0.5f + 0.5f, 0.0f, 1.0f));
    return cloud * a0;
}
struct FastSurfView {
    const Uint8* pixels = nullptr;
    int pitch = 0;
    int w = 0;
    int h = 0;
    int rs = 0, gs = 8, bs = 16;
    bool valid = false;

    explicit FastSurfView(SDL_Surface* surf) {
        if (!surf || !surf->pixels || surf->w <= 0 || surf->h <= 0) return;
        const SDL_PixelFormatDetails* details = SDL_GetPixelFormatDetails(surf->format);
        if (!details || details->bytes_per_pixel != 4) return;
        pixels = static_cast<const Uint8*>(surf->pixels);
        pitch = surf->pitch;
        w = surf->w;
        h = surf->h;
        rs = details->Rshift;
        gs = details->Gshift;
        bs = details->Bshift;
        valid = true;
    }

    inline void ReadRGB(int x, int y, float& outR, float& outG, float& outB) const {
        const int cx = (x < 0) ? 0 : (x >= w ? w - 1 : x);
        const int cy = (y < 0) ? 0 : (y >= h ? h - 1 : y);
        const Uint32 px = reinterpret_cast<const Uint32*>(pixels + static_cast<size_t>(cy) * pitch)[cx];
        constexpr float inv255 = 1.0f / 255.0f;
        outR = ((px >> rs) & 0xFFu) * inv255;
        outG = ((px >> gs) & 0xFFu) * inv255;
        outB = ((px >> bs) & 0xFFu) * inv255;
    }
};

template <class Shader, class Run>
inline void WithShader(const Shader& s, Run&& run, PhysicalCamera& camera) {
    const float a0 = s.args[0], a1 = s.args[1], a2 = s.args[2];
    const FastSurfView view(camera.outputSurface);
    const float camW = view.valid ? static_cast<float>(view.w) : 1.0f;
    const float camH = view.valid ? static_cast<float>(view.h) : 1.0f;

    switch (static_cast<int>(s.type)) {
        case SHADER_TINT:
            run([=](float& r, float& g, float& b, float& /*a*/, int x, int y, PhysicalCamera& /*cam*/) {
                r += a0; g += a1; b += a2;
            });
            break;
        case SHADER_GRAY:
            run([=](float& r, float& g, float& b, float& /*a*/, int x, int y, PhysicalCamera& /*cam*/) {
                const float l = Luma(r, g, b); r = Mix(r, l, a0); g = Mix(g, l, a0); b = Mix(b, l, a0);
            });
            break;
        case SHADER_BRIGHTNESS:
            run([=](float& r, float& g, float& b, float& /*a*/, int x, int y, PhysicalCamera& /*cam*/) {
                r += a0; g += a0; b += a0;
            });
            break;
        case SHADER_CONTRAST:
            run([=](float& r, float& g, float& b, float& /*a*/, int x, int y, PhysicalCamera& /*cam*/) {
                r = (r - 0.5f) * a0 + 0.5f; g = (g - 0.5f) * a0 + 0.5f; b = (b - 0.5f) * a0 + 0.5f;
            });
            break;
        case SHADER_INVERT:
            run([=](float& r, float& g, float& b, float& /*a*/, int x, int y, PhysicalCamera& /*cam*/) {
                r = Mix(r, 1.0f - r, a0); g = Mix(g, 1.0f - g, a0); b = Mix(b, 1.0f - b, a0);
            });
            break;
        case SHADER_MULTIPLY:
            run([=](float& r, float& g, float& b, float& /*a*/, int x, int y, PhysicalCamera& /*cam*/) {
                r *= a0; g *= a1; b *= a2;
            });
            break;
        case SHADER_SEPIA:
            run([=](float& r, float& g, float& b, float& /*a*/, int x, int y, PhysicalCamera& /*cam*/) {
                const float sr = 0.393f * r + 0.769f * g + 0.189f * b;
                const float sg = 0.349f * r + 0.686f * g + 0.168f * b;
                const float sb = 0.272f * r + 0.534f * g + 0.131f * b;
                r = Mix(r, sr, a0); g = Mix(g, sg, a0); b = Mix(b, sb, a0);
            });
            break;
        case SHADER_SATURATION:
            run([=](float& r, float& g, float& b, float& /*a*/, int x, int y, PhysicalCamera& /*cam*/) {
                const float l = Luma(r, g, b); r = Mix(l, r, a0); g = Mix(l, g, a0); b = Mix(l, b, a0);
            });
            break;
        case SHADER_GAMMA:
            run([=](float& r, float& g, float& b, float& /*a*/, int x, int y, PhysicalCamera& /*cam*/) {
                r = std::pow(Sat(r), std::max(a0, 0.01f));
                g = std::pow(Sat(g), std::max(a0, 0.01f));
                b = std::pow(Sat(b), std::max(a0, 0.01f));
            });
            break;
        case SHADER_SWAP:
            run([=](float& r, float& g, float& b, float& /*a*/, int x, int y, PhysicalCamera& /*cam*/) {
                const float t = r; r = g; g = b; b = t;
            });
            break;
        case SHADER_CHANNEL:
            run([=](float& r, float& g, float& b, float& /*a*/, int x, int y, PhysicalCamera& /*cam*/) {
                r = a0 > 0.5f ? r : 0.0f; g = a1 > 0.5f ? g : 0.0f; b = a2 > 0.5f ? b : 0.0f;
            });
            break;
        case SHADER_ISOLATE_RED:
            run([=](float& r, float& g, float& b, float& /*a*/, int x, int y, PhysicalCamera& /*cam*/) {
                if (r - std::max(g, b) < a0) { const float l = Luma(r, g, b); r = l; g = l; b = l; }
            });
            break;
        case SHADER_POSTERIZE:
            run([=](float& r, float& g, float& b, float& /*a*/, int x, int y, PhysicalCamera& /*cam*/) {
                const float n = std::max(a0, 2.0f) - 1.0f;
                r = std::floor(Sat(r) * n + 0.5f) / n;
                g = std::floor(Sat(g) * n + 0.5f) / n;
                b = std::floor(Sat(b) * n + 0.5f) / n;
            });
            break;
        case SHADER_THRESHOLD:
            run([=](float& r, float& g, float& b, float& /*a*/, int x, int y, PhysicalCamera& /*cam*/) {
                const float v = Luma(r, g, b) >= a0 ? 1.0f : 0.0f; r = v; g = v; b = v;
            });
            break;
        case SHADER_DUOTONE:
            run([=](float& r, float& g, float& b, float& /*a*/, int x, int y, PhysicalCamera& /*cam*/) {
                const float l = Sat(Luma(r, g, b)); r = Mix(0.05f, a0, l); g = Mix(0.03f, a1, l); b = Mix(0.20f, a2, l);
            });
            break;
        case SHADER_THERMAL:
            run([=](float& r, float& g, float& b, float& /*a*/, int x, int y, PhysicalCamera& /*cam*/) {
                const float l = Sat(Luma(r, g, b));
                if (l < 0.5f) { const float t = l * 2.0f; r = t; g = 0.0f; b = 1.0f - t; }
                else          { const float t = (l - 0.5f) * 2.0f; r = 1.0f; g = t; b = 0.0f; }
            });
            break;
        case SHADER_NIGHT_VISION:
            run([=](float& r, float& g, float& b, float& /*a*/, int x, int y, PhysicalCamera& /*cam*/) {
                const float l = Sat(Luma(r, g, b) * a0); r = l * 0.1f; g = l; b = l * 0.1f;
            });
            break;
        case SHADER_SOLARIZE:
            run([=](float& r, float& g, float& b, float& /*a*/, int x, int y, PhysicalCamera& /*cam*/) {
                r = r > a0 ? 1.0f - r : r; g = g > a0 ? 1.0f - g : g; b = b > a0 ? 1.0f - b : b;
            });
            break;
        case SHADER_GAMEBOY:
            run([=](float& r, float& g, float& b, float& /*a*/, int x, int y, PhysicalCamera& /*cam*/) {
                const float t = std::floor(Sat(Luma(r, g, b)) * 3.0f + 0.5f) / 3.0f;
                r = Mix(0.06f, 0.61f, t); g = Mix(0.22f, 0.74f, t); b = Mix(0.06f, 0.06f, t);
            });
            break;
        case SHADER_VIGNETTE:
            run([=](float& r, float& g, float& b, float& /*a*/, int x, int y, PhysicalCamera& /*cam*/) {
                const float dx = (x - camW * 0.5f) / std::max(camW * 0.5f, 1.0f);
                const float dy = (y - camH * 0.5f) / std::max(camH * 0.5f, 1.0f);
                const float k = 1.0f - a0 * Sat((dx * dx + dy * dy) * 0.5f);
                r *= k; g *= k; b *= k;
            });
            break;
        case SHADER_SPOTLIGHT:
            run([=](float& r, float& g, float& b, float& /*a*/, int x, int y, PhysicalCamera& /*cam*/) {
                const float dx = x - a0, dy = y - a1;
                const float k = Mix(0.15f, 1.0f, Sat(2.0f - std::sqrt(dx * dx + dy * dy) / std::max(a2, 1.0f)));
                r *= k; g *= k; b *= k;
            });
            break;
        case SHADER_GRADIENT:
            run([=](float& r, float& g, float& b, float& /*a*/, int x, int y, PhysicalCamera& /*cam*/) {
                const float t = Sat(y / std::max(camH, 1.0f));
                r += a0 * (t - 0.5f); b -= a0 * (t - 0.5f);
            });
            break;
        case SHADER_SCANLINES:
            run([=](float& r, float& g, float& b, float& /*a*/, int x, int y, PhysicalCamera& /*cam*/) {
                if (y % std::max(static_cast<int>(a1), 2) == 0) { r *= 1.0f - a0; g *= 1.0f - a0; b *= 1.0f - a0; }
            });
            break;
        case SHADER_GRID:
            run([=](float& r, float& g, float& b, float& /*a*/, int x, int y, PhysicalCamera& /*cam*/) {
                const int n = std::max(static_cast<int>(a1), 2);
                if (x % n == 0 || y % n == 0) { r *= 1.0f - a0; g *= 1.0f - a0; b *= 1.0f - a0; }
            });
            break;
        case SHADER_CHECKER:
            run([=](float& r, float& g, float& b, float& /*a*/, int x, int y, PhysicalCamera& /*cam*/) {
                const int n = std::max(static_cast<int>(a1), 1);
                if ((x / n + y / n) & 1) { r *= 1.0f - a0; g *= 1.0f - a0; b *= 1.0f - a0; }
            });
            break;
        case SHADER_DITHER:
            run([=](float& r, float& g, float& b, float& /*a*/, int x, int y, PhysicalCamera& /*cam*/) {
                static constexpr int bayer[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
                const float d = ((bayer[(y & 3) * 4 + (x & 3)] + 0.5f) / 16.0f - 0.5f) * a0;
                r += d; g += d; b += d;
            });
            break;
        case SHADER_GRAIN:
            run([=](float& r, float& g, float& b, float& /*a*/, int x, int y, PhysicalCamera& /*cam*/) {
                float d = k(x, y, a0, a1, a2);
                r += d;
                g += d;
                b += d;
            });
            break;
        case SHADER_LETTERBOX:
            run([=](float& r, float& g, float& b, float& /*a*/, int x, int y, PhysicalCamera& /*cam*/) {
                if (y < a0 || y >= camH - a0) { r = 0.0f; g = 0.0f; b = 0.0f; }
            });
            break;
        case SHADER_SPLIT_GRAY:
            run([=](float& r, float& g, float& b, float& /*a*/, int x, int y, PhysicalCamera& /*cam*/) {
                if (x < a0) { const float l = Luma(r, g, b); r = l; g = l; b = l; }
            });
            break;
        case SHADER_CROSSHAIR:
            run([=](float& r, float& g, float& b, float& /*a*/, int x, int y, PhysicalCamera& /*cam*/) {
                const int dx = std::abs(x - static_cast<int>(a0)), dy = std::abs(y - static_cast<int>(a1)), n = static_cast<int>(a2);
                if ((dx <= 1 && dy <= n) || (dy <= 1 && dx <= n)) { r = 1.0f - r; g = 1.0f - g; b = 1.0f - b; }
            });
            break;
        case SHADER_STRIPES:
            run([=](float& r, float& g, float& b, float& /*a*/, int x, int y, PhysicalCamera& /*cam*/) {
                const int n = std::max(static_cast<int>(a1), 1);
                if (((x + y) / n) & 1) { r *= 1.0f - a0; g *= 1.0f - a0; b *= 1.0f - a0; }
            });
            break;
        case SHADER_FRINGE:
            run([=](float& r, float& g, float& b, float& /*a*/, int x, int y, PhysicalCamera& /*cam*/) {
                const float t = Sat(x / std::max(camW, 1.0f)) - 0.5f; r -= a0 * t; b += a0 * t;
            });
            break;
        }
}
inline Color4 ClampColor(Color4 c) {
    c.r = std::min(std::max(c.r, 0.0f), 1.0f);
    c.g = std::min(std::max(c.g, 0.0f), 1.0f);
    c.b = std::min(std::max(c.b, 0.0f), 1.0f);
    c.a = std::min(std::max(c.a, 0.0f), 1.0f);
    return c;
}

template <class Shaders>
inline Color4 ShadePixel(const Shaders& shaders, Color4 c, int x, int y, PhysicalCamera &camera) {
    for (const auto& s : shaders)
        WithShader(s, [&](auto fn) { fn(c.r, c.g, c.b, c.a, x, y, camera); },camera);
    return ClampColor(c);
}

template <class Shaders>
inline Uint32 ShadePacked(const Shaders& shaders, Uint32 px,
                          const SDL_PixelFormatDetails* f, int x, int y) {
    const Color4 c = ShadePixel(shaders, {
        ((px >> f->Rshift) & 0xFFu) / 255.0f,
        ((px >> f->Gshift) & 0xFFu) / 255.0f,
        ((px >> f->Bshift) & 0xFFu) / 255.0f,
        f->Amask ? ((px >> f->Ashift) & 0xFFu) / 255.0f : 1.0f
    }, x, y);
    return (static_cast<Uint32>(static_cast<int>(c.r * 255.0f)) << f->Rshift) |
           (static_cast<Uint32>(static_cast<int>(c.g * 255.0f)) << f->Gshift) |
           (static_cast<Uint32>(static_cast<int>(c.b * 255.0f)) << f->Bshift) |
           ((static_cast<Uint32>(static_cast<int>(c.a * 255.0f)) << f->Ashift) & f->Amask);
}

constexpr int SKY_CHUNK = 64;

struct SkyChunk {
    alignas(64) float r[SKY_CHUNK];
    alignas(64) float g[SKY_CHUNK];
    alignas(64) float b[SKY_CHUNK];
    alignas(64) float a[SKY_CHUNK];
    int x, y, count;   };

void CameraFill(PhysicalCamera& state, WorldEnvironment& env) {
    SDL_Surface* surf = state.outputSurface;
    if (!surf || !state.depthBuffer) return;

    const SDL_PixelFormatDetails* details = SDL_GetPixelFormatDetails(surf->format);
    SDL_Palette* palette = SDL_GetSurfacePalette(surf);

    const Uint32 clear = SDL_MapRGBA(details, palette,
        (Uint8)(env.ambient.x * 255),
        (Uint8)(env.ambient.y * 255),
        (Uint8)(env.ambient.z * 255),
        255);

    const int w = surf->w;
    const int h = surf->h;

        if (state.sky_shaders.empty() || !surf->pixels || details->bytes_per_pixel != 4) {
        SDL_FillSurfaceRect(surf, NULL, clear);
        std::fill_n(state.depthBuffer, static_cast<size_t>(w) * h, INFINITY);
        return;
    }

        const int rs = details->Rshift, gs = details->Gshift, bs = details->Bshift, as = details->Ashift;
    const Uint32 amask = details->Amask;

    const float cr = ((clear >> rs) & 0xFFu) / 255.0f;
    const float cg = ((clear >> gs) & 0xFFu) / 255.0f;
    const float cb = ((clear >> bs) & 0xFFu) / 255.0f;
    const float ca = amask ? ((clear >> as) & 0xFFu) / 255.0f : 1.0f;

    Uint8* const pixels = static_cast<Uint8*>(surf->pixels);
    const int pitch = surf->pitch;

    #pragma omp parallel for schedule(static) if (w * h > 16384)
    for (int y = 0; y < h; ++y) {
        Uint32* row = reinterpret_cast<Uint32*>(pixels + static_cast<size_t>(y) * pitch);
        std::fill_n(state.depthBuffer + static_cast<size_t>(y) * w, w, INFINITY);

        SkyChunk c;
        c.y = y;
        for (int x0 = 0; x0 < w; x0 += SKY_CHUNK) {
            const int n = std::min(SKY_CHUNK, w - x0);
            c.x = x0;
            c.count = n;

            for (int i = 0; i < n; ++i) {
                c.r[i] = cr; c.g[i] = cg; c.b[i] = cb; c.a[i] = ca;
            }

                                    for (const auto& s : state.sky_shaders) {
                WithShader(s, ([&](auto fn) {
                    #pragma omp simd
                    for (int i = 0; i < n; ++i)
                        fn(c.r[i], c.g[i], c.b[i], c.a[i], x0 + i, y, state);
                }), state);
            }

            #pragma omp simd
            for (int i = 0; i < n; ++i) {
                const float r = std::min(std::max(c.r[i], 0.0f), 1.0f);
                const float g = std::min(std::max(c.g[i], 0.0f), 1.0f);
                const float b = std::min(std::max(c.b[i], 0.0f), 1.0f);
                const float a = std::min(std::max(c.a[i], 0.0f), 1.0f);
                row[x0 + i] =
                    (static_cast<Uint32>(static_cast<int>(r * 255.0f)) << rs) |
                    (static_cast<Uint32>(static_cast<int>(g * 255.0f)) << gs) |
                    (static_cast<Uint32>(static_cast<int>(b * 255.0f)) << bs) |
                    ((static_cast<Uint32>(static_cast<int>(a * 255.0f)) << as) & amask);
            }
        }
    }
}

PhysicalVertex InterpolateVertex(const PhysicalVertex& v1, const PhysicalVertex& v2, float t) {
    PhysicalVertex result;
    result.position = glm::mix(v1.position, v2.position, t);
    result.prevPosition = result.position;
    result.UV = glm::mix(v1.UV, v2.UV, t);
    result.velocity = glm::mix(v1.velocity, v2.velocity, t);
    result.mass = glm::mix(v1.mass, v2.mass, t);
    result.invMass = (result.mass > 0.0001f) ? (1.0f / result.mass) : 0.0f;
    result.surface = v1.surface; 
    result.friction = glm::mix(v1.friction, v2.friction, t);
    result.restitution = glm::mix(v1.restitution, v2.restitution, t);
    return result;
}glm::vec3 map(glm::vec3 s) {
    return s;
}
inline float WorldHash(const glm::vec3& p) {
    float h = glm::dot(p, glm::vec3(12.9898f, 78.233f, 37.719f));
    return glm::fract(sinf(h) * 43758.5453123f);
}

static void RasterizeViewTriangle(
    PhysicalCamera& state,
    WorldEnvironment& environment,
    const PhysicalVertex& vA,
    const PhysicalVertex& vB,
    const PhysicalVertex& vC,
    const glm::vec3& pA,
    const glm::vec3& pB,
    const glm::vec3& pC,
    int DR
) {
    SDL_Surface* output = state.outputSurface;
    if (!output || !output->pixels)
        return;

    const int screenW = output->w;
    const int screenH = output->h;
    const float fovFactor =
        1.0f / tanf(glm::radians(state.fov * 0.5f));
    const float aspectRatio =
        static_cast<float>(screenW) / static_cast<float>(screenH);

    auto project = [&](const glm::vec3& v) -> glm::vec2 {
        float xProj = (v.x * fovFactor / aspectRatio) / v.z;
        float yProj = (v.y * fovFactor) / v.z;
        return glm::vec2(
            (xProj + 1.0f) * 0.5f * screenW,
            (1.0f - yProj) * 0.5f * screenH
        );
    };

    auto shade = [&](const glm::vec3& color, float alpha, int sx, int sy, PhysicalCamera &camera) -> glm::vec3 {
        const Color4 c = ShadePixel(
            state.ground_shaders,
            {color.r, color.g, color.b, alpha},
            sx, sy, camera
        );
        return glm::vec3(c.r, c.g, c.b);
    };

    auto packARGB = [](const glm::vec3& c) -> Uint32 {
        return (0xFFu << 24) |
               (static_cast<Uint32>(c.r * 255.0f) << 16) |
               (static_cast<Uint32>(c.g * 255.0f) << 8) |
               static_cast<Uint32>(c.b * 255.0f);
    };

    glm::vec2 p0 = project(pA);
    glm::vec2 p1 = project(pB);
    glm::vec2 p2 = project(pC);

    float area =
        (p1.x - p0.x) * (p2.y - p0.y) -
        (p1.y - p0.y) * (p2.x - p0.x);
    if (std::abs(area) < 0.0001f)
        return;
    float invArea = 1.0f / area;

    int minX = std::max(0, static_cast<int>(std::floor(std::min({p0.x, p1.x, p2.x}))));
    int maxX = std::min(screenW - 1, static_cast<int>(std::ceil(std::max({p0.x, p1.x, p2.x}))));
    int minY = std::max(0, static_cast<int>(std::floor(std::min({p0.y, p1.y, p2.y}))));
    int maxY = std::min(screenH - 1, static_cast<int>(std::ceil(std::max({p0.y, p1.y, p2.y}))));
    if (minX > maxX || minY > maxY)
        return;

    glm::vec3 faceNormal = glm::cross(pB - pA, pC - pA);
    float normalLength2 = glm::dot(faceNormal, faceNormal);
    if (normalLength2 > 0.0000001f)
        faceNormal *= glm::inversesqrt(normalLength2);
    else
        faceNormal = glm::vec3(0.0f, 0.0f, 1.0f);
    if (glm::dot(faceNormal, glm::normalize(-pA)) < 0.0f)
        faceNormal = -faceNormal;

    float invZ0 = 1.0f / pA.z;
    float invZ1 = 1.0f / pB.z;
    float invZ2 = 1.0f / pC.z;
    glm::vec2 uv0_Z = vA.UV * invZ0;
    glm::vec2 uv1_Z = vB.UV * invZ1;
    glm::vec2 uv2_Z = vC.UV * invZ2;
    glm::vec3 pos0_Z = pA * invZ0;
    glm::vec3 pos1_Z = pB * invZ1;
    glm::vec3 pos2_Z = pC * invZ2;

    const glm::vec3 lightPosView = environment.sun;
    const glm::vec3 lightColor = environment.suncolor;
    const glm::vec3 ambientIntensity = environment.ambient;

    glm::mat4 viewMatrix(1.0f);
    viewMatrix = glm::rotate(viewMatrix, glm::radians(-state.rotation.x), glm::vec3(1, 0, 0));
    viewMatrix = glm::rotate(viewMatrix, glm::radians(-state.rotation.y), glm::vec3(0, 1, 0));
    viewMatrix = glm::rotate(viewMatrix, glm::radians(-state.rotation.z), glm::vec3(0, 0, 1));
    viewMatrix = glm::translate(viewMatrix, -state.position);
    glm::mat4 inverseViewMatrix = glm::inverse(viewMatrix);
    glm::mat3 viewRotation(viewMatrix);

    auto viewToWorld = [&](const glm::vec3& pos) -> glm::vec3 {
        return glm::vec3(inverseViewMatrix * glm::vec4(pos, 1.0f));
    };

    const float wind = sinf(SDL_GetTicks() * 0.0025f) / 30.0f;
    const glm::vec3 grassOffset(wind, 0.1f, 0.0f);
    const glm::vec3 grassOffsetView = viewRotation * grassOffset;

    const float A01 = p0.y - p1.y;
    const float B01 = p1.x - p0.x;
    const float A12 = p1.y - p2.y;
    const float B12 = p2.x - p1.x;
    const float A20 = p2.y - p0.y;
    const float B20 = p0.x - p2.x;

    glm::vec2 pMin(minX + 0.5f, minY + 0.5f);
    float w0_row = (pMin.x - p1.x) * A12 + (pMin.y - p1.y) * B12;
    float w1_row = (pMin.x - p2.x) * A20 + (pMin.y - p2.y) * B20;
    float w2_row = (pMin.x - p0.x) * A01 + (pMin.y - p0.y) * B01;

    Uint32* dstPixels = static_cast<Uint32*>(output->pixels);
    const int pitchPixels = output->pitch / sizeof(Uint32);

    SDL_Surface* tex = vA.surface;
    Uint32* texPixels = tex ? static_cast<Uint32*>(tex->pixels) : nullptr;
    const int texW = tex ? tex->w : 0;
    const int texH = tex ? tex->h : 0;
    const int texPitch = tex ? tex->pitch / sizeof(Uint32) : 0;
    const bool isGrass = (tex == grass);

    for (int y = minY; y <= maxY; ++y) {
        float w0 = w0_row;
        float w1 = w1_row;
        float w2 = w2_row;
        const int rowOffset = y * pitchPixels;
        const int depthRowOffset = y * screenW;

        for (int x = minX; x <= maxX; ++x) {
            bool isInside =
                (w0 >= 0.0f && w1 >= 0.0f && w2 >= 0.0f) ||
                (w0 <= 0.0f && w1 <= 0.0f && w2 <= 0.0f);

            if (isInside) {
                float alpha = w0 * invArea;
                float beta = w1 * invArea;
                float gamma = w2 * invArea;
                float interpolatedInvZ =
                    alpha * invZ0 + beta * invZ1 + gamma * invZ2;
                if (std::abs(interpolatedInvZ) < 0.0000001f)
                    goto next_pixel;

                float reciprocalZ = 1.0f / interpolatedInvZ;
                float currentZ = std::abs(reciprocalZ);
                const int bufferIdx = depthRowOffset + x;

                if (currentZ < state.depthBuffer[bufferIdx]) {
                    glm::vec3 baseColor(1.0f);
                    float texAlpha = 1.0f;

                    if (texPixels && texW > 0 && texH > 0 && !isGrass) {
                        glm::vec2 uv =
                            (alpha * uv0_Z + beta * uv1_Z + gamma * uv2_Z) * reciprocalZ;
                        int texX = std::clamp(static_cast<int>(uv.x * texW), 0, texW - 1);
                        int texY = std::clamp(static_cast<int>(uv.y * texH), 0, texH - 1);
                        Uint32 pixelColor = texPixels[texY * texPitch + texX];
                        texAlpha = ((pixelColor >> 24) & 0xFF) / 255.0f;
                        if (texAlpha < 0.1f)
                            goto next_pixel;
                        baseColor = glm::vec3(
                            ((pixelColor >> 16) & 0xFF) / 255.0f,
                            ((pixelColor >> 8) & 0xFF) / 255.0f,
                            (pixelColor & 0xFF) / 255.0f
                        );
                    }

                    glm::vec3 fragPos =
                        (alpha * pos0_Z + beta * pos1_Z + gamma * pos2_Z) * reciprocalZ;

                    glm::vec3 grassRootWorld(0.0f);
                    if (isGrass) {
                        grassRootWorld = viewToWorld(fragPos);
                        float hash = WorldHash(grassRootWorld);
                        baseColor = glm::vec3(
                            0.5f,
                            hash * 0.3f + 0.7f,
                            hash * 0.2f + 0.3f
                        );
                    }

                    glm::vec3 lightDir = glm::normalize(lightPosView - fragPos);
                    float diff = std::max(glm::dot(faceNormal, lightDir), 0.0f);
                    glm::vec3 finalColor = map(
                        (ambientIntensity +
                        (1.0f - ambientIntensity) * diff) *
                        baseColor * lightColor
                    );
                    finalColor = glm::clamp(finalColor, 0.0f, 1.0f);

                                        finalColor = shade(finalColor, texAlpha, x, y, state);

                    const bool isOpaque = (texAlpha > 0.9f);
                    if (isOpaque) {
                        state.depthBuffer[bufferIdx] = currentZ;
                        dstPixels[rowOffset + x] = packARGB(finalColor);
                    } else {
                                                Uint32 dstPixel = dstPixels[rowOffset + x];
                        glm::vec3 dstColor(
                            ((dstPixel >> 16) & 0xFF) / 255.0f,
                            ((dstPixel >> 8) & 0xFF) / 255.0f,
                            (dstPixel & 0xFF) / 255.0f
                        );
                        glm::vec3 blended = glm::clamp(
                            dstColor * (1.0f - texAlpha) + finalColor * texAlpha,
                            0.0f,
                            1.0f
                        );
                        dstPixels[rowOffset + x] = packARGB(blended);
                    }

                    if (isGrass && isOpaque) {
                        float distanceLOD = glm::clamp(currentZ / 40.0f, 0.0f, 1.0f);
                        if (distanceLOD < 1.0f) {
                            glm::vec3 quantizedRoot =
                                glm::round(grassRootWorld * 300.0f) / 300.0f;
                            float grassHash = WorldHash(quantizedRoot);
                            float grassThreshold = glm::mix(0.95f, 1.2f, distanceLOD);

                            if (grassHash > grassThreshold) {
                                glm::vec3 rootView = fragPos;
                                glm::vec3 tipView = rootView + grassOffsetView;

                                if (tipView.z > 0.001f) {
                                    glm::vec2 rootScreen(x + 0.5f, y + 0.5f);
                                    glm::vec2 tipScreen = project(tipView);
                                    glm::vec2 bladeDelta = tipScreen - rootScreen;
                                    float bladeLength = glm::length(bladeDelta);

                                    if (bladeLength >= 1.0f) {
                                        int maxSteps = static_cast<int>(
                                            32.0f * (1.0f - distanceLOD * 0.75f)
                                        );
                                        int steps = std::clamp(
                                            static_cast<int>(std::ceil(bladeLength)),
                                            1,
                                            std::max(1, maxSteps)
                                        );
                                        glm::vec3 bladeLightDir =
                                            glm::normalize(lightPosView - rootView);
                                        float bladeDiff = std::max(
                                            glm::dot(faceNormal, bladeLightDir),
                                            0.0f
                                        );
                                                                                glm::vec3 bladeColor = glm::clamp(
                                            map(
                                                (ambientIntensity +
                                                (1.0f - ambientIntensity) * bladeDiff) *
                                                baseColor * lightColor
                                            ),
                                            0.0f,
                                            1.0f
                                        );

                                        float invRootZ = 1.0f / rootView.z;
                                        float invTipZ = 1.0f / tipView.z;
                                        glm::vec2 screenStep =
                                            bladeDelta / static_cast<float>(steps);
                                        float invZStep =
                                            (invTipZ - invRootZ) / static_cast<float>(steps);
                                        glm::vec2 screenPos = rootScreen;
                                        float invBladeZ = invRootZ;

                                        for (int i = 1; i <= steps; ++i) {
                                            screenPos += screenStep;
                                            invBladeZ += invZStep;
                                            if (invBladeZ <= 0.0000001f)
                                                continue;
                                            int gx = static_cast<int>(screenPos.x);
                                            int gy = static_cast<int>(screenPos.y);
                                            if (gx < 0 || gx >= screenW ||
                                                gy < 0 || gy >= screenH)
                                                continue;
                                            int gBufferIdx = gy * screenW + gx;
                                            float bladeDepth = 1.0f / invBladeZ;
                                            if (bladeDepth < state.depthBuffer[gBufferIdx]) {
                                                state.depthBuffer[gBufferIdx] = bladeDepth;
                                                dstPixels[gy * pitchPixels + gx] =
                                                    packARGB(shade(bladeColor, 1.0f, gx, gy, state));
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

        next_pixel:
            w0 += A12;
            w1 += A20;
            w2 += A01;
        }
        w0_row += B12;
        w1_row += B20;
        w2_row += B01;
    }
}
void RenderTriangle(
    PhysicalCamera& state, 
    WorldEnvironment &env,
    const PhysicalVertex& A, 
    const PhysicalVertex& B, 
    const PhysicalVertex& C,
    int D
) {
    glm::mat4 viewMatrix = glm::mat4(1.0f);
    viewMatrix = glm::rotate(viewMatrix, glm::radians(-state.rotation.x), glm::vec3(1.0f, 0.0f, 0.0f));
    viewMatrix = glm::rotate(viewMatrix, glm::radians(-state.rotation.y), glm::vec3(0.0f, 1.0f, 0.0f));
    viewMatrix = glm::rotate(viewMatrix, glm::radians(-state.rotation.z), glm::vec3(0.0f, 0.0f, 1.0f));
    viewMatrix = glm::translate(viewMatrix, -state.position);    glm::vec3 v0 = glm::vec3(viewMatrix * glm::vec4(A.position, 1.0f));
    glm::vec3 v1 = glm::vec3(viewMatrix * glm::vec4(B.position, 1.0f));
    glm::vec3 v2 = glm::vec3(viewMatrix * glm::vec4(C.position, 1.0f));    const float nearZ = 0.1f;    struct ClipVert { PhysicalVertex vert; glm::vec3 pos; };
    ClipVert cv[3] = { {A, v0}, {B, v1}, {C, v2} };    std::vector<ClipVert> inside;
    std::vector<ClipVert> outside;
   for (int i = 0; i < 3; ++i) {
        if (cv[i].pos.z >= nearZ) inside.push_back(cv[i]);
        else outside.push_back(cv[i]);
    }    if (inside.empty()) return;     if (inside.size() == 3) {
        RasterizeViewTriangle(state, env, A, B, C, v0, v1, v2, D);
    } else if (inside.size() == 1) {
        float t0 = (nearZ - inside[0].pos.z) / (outside[0].pos.z - inside[0].pos.z);
        float t1 = (nearZ - inside[0].pos.z) / (outside[1].pos.z - inside[0].pos.z);        ClipVert new0 = { InterpolateVertex(inside[0].vert, outside[0].vert, t0), glm::mix(inside[0].pos, outside[0].pos, t0) };
        ClipVert new1 = { InterpolateVertex(inside[0].vert, outside[1].vert, t1), glm::mix(inside[0].pos, outside[1].pos, t1) };        RasterizeViewTriangle(state, env, inside[0].vert, new0.vert, new1.vert, inside[0].pos, new0.pos, new1.pos, D);
    } else if (inside.size() == 2) {
        float t0 = (nearZ - inside[0].pos.z) / (outside[0].pos.z - inside[0].pos.z);
        float t1 = (nearZ - inside[1].pos.z) / (outside[0].pos.z - inside[1].pos.z);        ClipVert new0 = { InterpolateVertex(inside[0].vert, outside[0].vert, t0), glm::mix(inside[0].pos, outside[0].pos, t0) };
        ClipVert new1 = { InterpolateVertex(inside[1].vert, outside[0].vert, t1), glm::mix(inside[1].pos, outside[0].pos, t1) };        RasterizeViewTriangle(state, env, inside[0].vert, inside[1].vert, new0.vert, inside[0].pos, inside[1].pos, new0.pos, D);
        RasterizeViewTriangle(state, env, inside[1].vert, new1.vert, new0.vert, inside[1].pos, new1.pos, new0.pos, D);
    }
}
PhysicalMesh CreateSphere(
    const glm::vec3& center,
    float radius,
    float mpv,
    float stiffness,
    float damping,
    float friction,
    float restitution,
    SDL_Surface* surface = nullptr
) {
    PhysicalMesh mesh;
    if (radius <= 0.0f || mpv < 0.0f) {
        mesh.RecalculateBounds();
        mesh.FLAGS = 0;
        return mesh;
    }
    const int numSectors = 16;
    const int numRings = 8;
    const float PI = glm::pi<float>();
    const float TAU = 2.0f * PI;
    auto createVertex = [&](const glm::vec3& pos,
                            const glm::vec2& uv) -> int {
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
        const int index = (int)mesh.vertices.size();
        mesh.vertices.push_back(v);
        return index;
    };
   std::unordered_set<uint64_t> uniqueEdgePairs;
    auto addConstraint = [&](int a, int b, float s, float d) {
        if (a == b || a < 0 || b < 0 ||
            a >= (int)mesh.vertices.size() ||
            b >= (int)mesh.vertices.size()) {
            return;
        }
        const int lo = std::min(a, b);
        const int hi = std::max(a, b);
        const uint64_t key =
            ((uint64_t)(uint32_t)lo << 32) |
            (uint64_t)(uint32_t)hi;
        if (!uniqueEdgePairs.insert(key).second) {
            return;
        }
        const float restLength = glm::length(
            mesh.vertices[a].position -
            mesh.vertices[b].position
        );
        mesh.constraints.push_back({
            a, b, restLength, s, d, 0.0f
        });
    };
   const int coreCenterIdx =
        createVertex(center, glm::vec2(0.5f, 0.5f));
    const int northPoleIdx = createVertex(
        center + glm::vec3(0.0f, radius, 0.0f),
        glm::vec2(0.5f, 0.0f)
    );
    const int southPoleIdx = createVertex(
        center - glm::vec3(0.0f, radius, 0.0f),
        glm::vec2(0.5f, 1.0f)
    );
    std::vector<std::vector<int>> rings(
        numRings - 1,
        std::vector<int>(numSectors)
    );
    for (int r = 1; r < numRings; ++r) {
        const float v = (float)r / (float)numRings;
        const float phi = v * PI;
        const float sinPhi = std::sin(phi);
        const float cosPhi = std::cos(phi);
        for (int s = 0; s < numSectors; ++s) {
            const float u = (float)s / (float)numSectors;
            const float theta = u * TAU;
            const glm::vec3 direction(
                sinPhi * std::cos(theta),
                cosPhi,
                sinPhi * std::sin(theta)
            );
            rings[r - 1][s] = createVertex(
                center + direction * radius,
                glm::vec2(u, v)
            );
        }
    }
for (int s = 0; s < numSectors; ++s) {
        const int next = (s + 1) % numSectors;
        mesh.triangles.push_back({
            northPoleIdx,
            rings[0][next],
            rings[0][s]
        });
    }
   for (int r = 0; r < numRings - 2; ++r) {
        for (int s = 0; s < numSectors; ++s) {
            const int next = (s + 1) % numSectors;
            const int upperA = rings[r][s];
            const int upperB = rings[r][next];
            const int lowerA = rings[r + 1][s];
            const int lowerB = rings[r + 1][next];
            mesh.triangles.push_back({
                upperA, upperB, lowerB
            });
            mesh.triangles.push_back({
                upperA, lowerB, lowerA
            });
        }
    }
   const int lastRing = numRings - 2;
    for (int s = 0; s < numSectors; ++s) {
        const int next = (s + 1) % numSectors;
        mesh.triangles.push_back({
            southPoleIdx,
            rings[lastRing][s],
            rings[lastRing][next]
        });
    }
   for (const auto& tri : mesh.triangles) {
        addConstraint(tri.v0, tri.v1, stiffness, damping);
        addConstraint(tri.v1, tri.v2, stiffness, damping);
        addConstraint(tri.v2, tri.v0, stiffness, damping);
    }
    const float internalStiffness = std::min(stiffness * 2.5f, 1.0f);
   for (int r = 0; r < numRings - 2; ++r) {
        for (int s = 0; s < numSectors; ++s) {
            const int next = (s + 1) % numSectors;
            addConstraint(
                rings[r][s],
                rings[r + 1][next],
                internalStiffness,
                damping
            );
            addConstraint(
                rings[r][next],
                rings[r + 1][s],
                internalStiffness,
                damping
            );
        }
    }
   for (int r = 0; r < numRings - 1; ++r) {
        for (int s = 0; s < numSectors; ++s) {
            const int next = (s + 1) % numSectors;
            const int opposite = (s + numSectors / 2) % numSectors;
            addConstraint(
                rings[r][s],
                rings[r][next],
                internalStiffness,
                damping
            );
            if (s < opposite) {
                addConstraint(
                    rings[r][s],
                    rings[r][opposite],
                    internalStiffness,
                    damping
                );
            }
        }
    }
   for (int r = 0; r < numRings - 2; ++r) {
        for (int s = 0; s < numSectors; ++s) {
            addConstraint(
                rings[r][s],
                rings[r + 1][s],
                internalStiffness,
                damping
            );
        }
    }
   for (int s = 0; s < numSectors; ++s) {
        addConstraint(
            northPoleIdx,
            rings[0][s],
            internalStiffness,
            damping
        );
        addConstraint(
            southPoleIdx,
            rings[lastRing][s],
            internalStiffness,
            damping
        );
    }
   const int surfaceVertexCount = (int)mesh.vertices.size();
    for (int i = 0; i < surfaceVertexCount; ++i) {
        if (i == coreCenterIdx) {
            continue;
        }
        addConstraint(
            coreCenterIdx,
            i,
            internalStiffness,
            damping
        );
    }
   addConstraint(
        northPoleIdx,
        southPoleIdx,
        internalStiffness,
        damping
    );
    mesh.RecalculateBounds();
    mesh.FLAGS = 0;
    return mesh;
}
PhysicalMesh CreateWheel(
    const glm::vec3& center,
    float radius,
    float width,
    float mpv,
    float stiffness,
    float damping,
    float friction,
    float restitution,
    SDL_Surface* surface = nullptr
) {
    PhysicalMesh mesh;
    if (radius <= 0.0001f || width <= 0.0001f)
        return mesh;
    constexpr int N = 24;
    const float halfWidth = width * 0.5f;
    const float PI = 3.14159265358979323846f;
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
        int index = static_cast<int>(mesh.vertices.size());
        mesh.vertices.push_back(v);
        return index;
    };
   int frontCenter = createVertex(center + glm::vec3(0.0f, halfWidth, 0.0f), glm::vec2(0.5f, 0.5f));
    int midCenter   = createVertex(center, glm::vec2(0.5f, 0.5f));
    int backCenter  = createVertex(center + glm::vec3(0.0f, -halfWidth, 0.0f), glm::vec2(0.5f, 0.5f));
   int frontRing[N];
    int midRing[N];
    int backRing[N];
    for (int i = 0; i < N; ++i) {
        float angle = 2.0f * PI * static_cast<float>(i) / N;
        float cosA = cosf(angle);
        float sinA = sinf(angle);
        float u = static_cast<float>(i) / N;
        float x = radius * cosA;
        float z = radius * sinA;
        frontRing[i] = createVertex(center + glm::vec3(x, halfWidth, z), glm::vec2(u, 1.0f));
        midRing[i]   = createVertex(center + glm::vec3(x, 0.0f, z),     glm::vec2(u, 0.5f));
        backRing[i]  = createVertex(center + glm::vec3(x, -halfWidth, z), glm::vec2(u, 0.0f));
    }
   for (int i = 0; i < N; ++i) {
        int next = (i + 1) % N;
mesh.triangles.push_back({ frontCenter, frontRing[next], frontRing[i] });
mesh.triangles.push_back({ backCenter, backRing[i], backRing[next] });
    }
   for (int i = 0; i < N; ++i) {
        int next = (i + 1) % N;
mesh.triangles.push_back({ frontRing[i], frontRing[next], midRing[next] });
        mesh.triangles.push_back({ frontRing[i], midRing[next], midRing[i] });
mesh.triangles.push_back({ midRing[i], midRing[next], backRing[next] });
        mesh.triangles.push_back({ midRing[i], backRing[next], backRing[i] });
    }
   std::unordered_set<uint64_t> uniqueEdgePairs;
    auto addConstraint = [&](int a, int b, float s, float d) {
        if (a == b || a < 0 || b < 0) return;
        int lo = std::min(a, b);
        int hi = std::max(a, b);
        uint64_t key = (static_cast<uint64_t>(static_cast<uint32_t>(lo)) << 32) | static_cast<uint32_t>(hi);
        if (!uniqueEdgePairs.insert(key).second) return;
        float restLen = glm::length(mesh.vertices[a].position - mesh.vertices[b].position);
        mesh.constraints.push_back({ a, b, restLen, s, d, 0.0f });
    };
   for (const auto& tri : mesh.triangles) {
        addConstraint(tri.v0, tri.v1, stiffness, damping);
        addConstraint(tri.v1, tri.v2, stiffness, damping);
        addConstraint(tri.v2, tri.v0, stiffness, damping);
    }
   for (int i = 0; i < N; ++i) {
        int next = (i + 1) % N;
        int opposite = (i + N / 2) % N;
addConstraint(frontRing[i], midRing[i], stiffness, damping);
        addConstraint(midRing[i], backRing[i], stiffness, damping);
        addConstraint(frontRing[i], backRing[i], stiffness, damping);
addConstraint(frontRing[i], midRing[next], stiffness, damping);
        addConstraint(midRing[i], frontRing[next], stiffness, damping);
        addConstraint(midRing[i], backRing[next], stiffness, damping);
        addConstraint(backRing[i], midRing[next], stiffness, damping);
addConstraint(frontCenter, frontRing[i], stiffness, damping);
        addConstraint(midCenter, midRing[i], stiffness, damping);
        addConstraint(backCenter, backRing[i], stiffness, damping);
addConstraint(frontRing[i], frontRing[opposite], stiffness, damping);
        addConstraint(midRing[i], midRing[opposite], stiffness, damping);
        addConstraint(backRing[i], backRing[opposite], stiffness, damping);
addConstraint(frontRing[i], backRing[opposite], stiffness, damping);
        addConstraint(frontRing[i], midRing[opposite], stiffness, damping);
        addConstraint(midRing[i], backRing[opposite], stiffness, damping);
    }
   addConstraint(frontCenter, midCenter, stiffness, damping);
    addConstraint(midCenter, backCenter, stiffness, damping);
    addConstraint(frontCenter, backCenter, stiffness, damping);
   int totalVerts = static_cast<int>(mesh.vertices.size());
    for (int i = 0; i < totalVerts; ++i) {
        if (i != midCenter) {
            addConstraint(midCenter, i, stiffness, damping);
        }
    }
    mesh.RecalculateBounds();
    mesh.FLAGS = 0;
    return mesh;
}
PhysicalMesh CreatePistol(
    const glm::vec3& origin,
    float scale,
    float mpv,
    float stiffness,
    float damping,
    float friction,
    float restitution,
    SDL_Surface* surface = nullptr
) {
    PhysicalMesh mesh;    
    auto addBox = [&](const glm::vec3& center, const glm::vec3& size) {
        const int base = (int)mesh.vertices.size();        const glm::vec3 h = size * 0.5f;        const glm::vec3 p[8] = {
            center + glm::vec3(-h.x, -h.y, -h.z),
            center + glm::vec3( h.x, -h.y, -h.z),
            center + glm::vec3( h.x,  h.y, -h.z),
            center + glm::vec3(-h.x,  h.y, -h.z),            center + glm::vec3(-h.x, -h.y,  h.z),
            center + glm::vec3( h.x, -h.y,  h.z),
            center + glm::vec3( h.x,  h.y,  h.z),
            center + glm::vec3(-h.x,  h.y,  h.z)
        };        for (int i = 0; i < 8; ++i) {
            PhysicalVertex v;
            v.position = origin + p[i];
            v.prevPosition = v.position;
            v.velocity = glm::vec3(0.0f);            v.mass = mpv;
            v.invMass = (mpv > 0.0001f) ? 1.0f / mpv : 0.0f;            v.friction = friction;
            v.restitution = restitution;
            v.surface = surface;            
            v.UV = glm::vec2(
                (p[i].x / size.x) + 0.5f,
                (p[i].y / size.y) + 0.5f
            );            mesh.vertices.push_back(v);
        }        
        mesh.triangles.push_back({ base + 0, base + 1, base + 2 });
        mesh.triangles.push_back({ base + 0, base + 2, base + 3 });        
        mesh.triangles.push_back({ base + 5, base + 4, base + 7 });
        mesh.triangles.push_back({ base + 5, base + 7, base + 6 });        
        mesh.triangles.push_back({ base + 4, base + 0, base + 3 });
        mesh.triangles.push_back({ base + 4, base + 3, base + 7 });        
        mesh.triangles.push_back({ base + 1, base + 5, base + 6 });
        mesh.triangles.push_back({ base + 1, base + 6, base + 2 });        
        mesh.triangles.push_back({ base + 4, base + 5, base + 1 });
        mesh.triangles.push_back({ base + 4, base + 1, base + 0 });        
        mesh.triangles.push_back({ base + 3, base + 2, base + 6 });
        mesh.triangles.push_back({ base + 3, base + 6, base + 7 });
    };    
    addBox(
        glm::vec3(0.0f, 0.45f, 0.0f) * scale,
        glm::vec3(2.8f, 0.45f, 0.55f) * scale
    );    
    addBox(
        glm::vec3(1.65f, 0.45f, 0.0f) * scale,
        glm::vec3(1.2f, 0.22f, 0.30f) * scale
    );    
    addBox(
        glm::vec3(-0.95f, 0.38f, 0.0f) * scale,
        glm::vec3(0.65f, 0.60f, 0.58f) * scale
    );    
    addBox(
        glm::vec3(-0.45f, -0.45f, 0.0f) * scale,
        glm::vec3(0.55f, 1.65f, 0.52f) * scale
    );    
    addBox(
        glm::vec3(-0.45f, -1.20f, 0.0f) * scale,
        glm::vec3(0.65f, 0.30f, 0.56f) * scale
    );    
    addBox(
        glm::vec3(0.25f, -0.05f, 0.0f) * scale,
        glm::vec3(0.65f, 0.18f, 0.45f) * scale
    );    
    addBox(
        glm::vec3(0.05f, 0.08f, 0.0f) * scale,
        glm::vec3(0.16f, 0.42f, 0.16f) * scale
    );    
       std::unordered_set<uint64_t> uniqueEdgePairs;    auto addConstraint = [&](int a, int b, float s, float d) {
        if (a == b)
            return;        int lo = std::min(a, b);
        int hi = std::max(a, b);        uint64_t key =
            ((uint64_t)(uint32_t)lo << 32) |
            (uint32_t)hi;        if (!uniqueEdgePairs.insert(key).second)
            return;        float restLen = glm::length(
            mesh.vertices[a].position -
            mesh.vertices[b].position
        );        mesh.constraints.push_back({
            a,
            b,
            restLen,
            s,
            d,
            0.0f
        });
    };    
    for (const TriangleFace& tri : mesh.triangles) {
        addConstraint(tri.v0, tri.v1, stiffness, damping);
        addConstraint(tri.v1, tri.v2, stiffness, damping);
        addConstraint(tri.v2, tri.v0, stiffness, damping);
    }    
       for (size_t i = 0; i < mesh.vertices.size(); ++i) {
        for (size_t j = i + 1; j < mesh.vertices.size(); ++j) {
            glm::vec3 delta =
                mesh.vertices[i].position -
                mesh.vertices[j].position;            float dist = glm::length(delta);            
            if (dist > 0.75f * scale)
                continue;            addConstraint(
                (int)i,
                (int)j,
                stiffness,
                damping
            );
        }
    }    mesh.RecalculateBounds();    return mesh;
}
PhysicalMesh GenerateFromNoise(
    const glm::vec3& center,
    const glm::vec3& size,
    SDL_Surface* heightMap,
    float mpv,
    float stiffness,
    float damping,
    float friction,
    float restitution,
    SDL_Surface* surface = nullptr
) {
    PhysicalMesh mesh;
    int width = (heightMap != nullptr) ? heightMap->w : 16;
    int height = (heightMap != nullptr) ? heightMap->h : 16;

        const float bottomShift = size.y * 0.1f;

    glm::vec3 minCorner = center - size * 0.5f;
    glm::vec3 maxCorner = center + size * 0.5f;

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

    auto sampleHeight = [&](int x, int z) -> float {
        if (!heightMap) return 0.0f;
        x = std::clamp(x, 0, heightMap->w - 1);
        z = std::clamp(z, 0, heightMap->h - 1);
        Uint8 r = 0, g = 0, b = 0, a = 255;
        SDL_ReadSurfacePixel(heightMap, x, z, &r, &g, &b, &a);
        float luminance = (0.299f * r + 0.587f * g + 0.114f * b) / 255.0f;
        return luminance;
    };

    std::vector<std::vector<int>> topGridIndices(height, std::vector<int>(width, -1));
    std::vector<std::vector<int>> bottomGridIndices(height, std::vector<int>(width, -1));

    for (int z = 0; z < height; ++z) {
        float vCoord = (height > 1) ? (float)z / (height - 1) : 0.0f;
        float worldZ = minCorner.z + vCoord * size.z;
        for (int x = 0; x < width; ++x) {
            float uCoord = (width > 1) ? (float)x / (width - 1) : 0.0f;
            float worldX = minCorner.x + uCoord * size.x;

            float hSample = sampleHeight(x, z);
            float topY = minCorner.y + hSample * size.y;
            float bottomY = topY - bottomShift;

            topGridIndices[z][x] = createVertex(
                glm::vec3(worldX, topY, worldZ),
                glm::vec2(uCoord, vCoord)
            );
            bottomGridIndices[z][x] = createVertex(
                glm::vec3(worldX, bottomY, worldZ),
                glm::vec2(uCoord, vCoord)
            );
        }
    }

    for (int z = 0; z < height - 1; ++z) {
        for (int x = 0; x < width - 1; ++x) {
            int c00 = topGridIndices[z][x];
            int c10 = topGridIndices[z][x + 1];
            int c01 = topGridIndices[z + 1][x];
            int c11 = topGridIndices[z + 1][x + 1];
            mesh.triangles.push_back({c00, c01, c11});
            mesh.triangles.push_back({c00, c11, c10});
        }
    }

    for (int z = 0; z < height - 1; ++z) {
        for (int x = 0; x < width - 1; ++x) {
            int b00 = bottomGridIndices[z][x];
            int b10 = bottomGridIndices[z][x + 1];
            int b01 = bottomGridIndices[z + 1][x];
            int b11 = bottomGridIndices[z + 1][x + 1];
            mesh.triangles.push_back({b00, b11, b10});
            mesh.triangles.push_back({b00, b01, b11});
        }
    }

    auto addQuadSkirt = [&](int p0, int p1, int p2, int p3) {
        mesh.triangles.push_back({p0, p1, p2});
        mesh.triangles.push_back({p0, p2, p3});
    };
    for (int x = 0; x < width - 1; ++x) {
        addQuadSkirt(topGridIndices[0][x], topGridIndices[0][x + 1], bottomGridIndices[0][x + 1], bottomGridIndices[0][x]);
        addQuadSkirt(topGridIndices[height - 1][x + 1], topGridIndices[height - 1][x], bottomGridIndices[height - 1][x], bottomGridIndices[height - 1][x + 1]);
    }
    for (int z = 0; z < height - 1; ++z) {
        addQuadSkirt(topGridIndices[z + 1][0], topGridIndices[z][0], bottomGridIndices[z][0], bottomGridIndices[z + 1][0]);
        addQuadSkirt(topGridIndices[z][width - 1], topGridIndices[z + 1][width - 1], bottomGridIndices[z + 1][width - 1], bottomGridIndices[z][width - 1]);
    }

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
        mesh.constraints.push_back({
            a, b, restLen, s, d, 0.0f
        });
    };

    for (const auto& tri : mesh.triangles) {
        addConstraint(tri.v0, tri.v1, stiffness, damping);
        addConstraint(tri.v1, tri.v2, stiffness, damping);
        addConstraint(tri.v2, tri.v0, stiffness, damping);
    }

    for (int z = 0; z < height; ++z) {
        for (int x = 0; x < width; ++x) {
            int topIdx = topGridIndices[z][x];
            int botIdx = bottomGridIndices[z][x];
            addConstraint(topIdx, botIdx, stiffness, damping);
            if (z < height - 1) {
                addConstraint(topIdx, bottomGridIndices[z + 1][x], stiffness * 0.7f, damping);
            }
            if (x < width - 1) {
                addConstraint(topIdx, bottomGridIndices[z][x + 1], stiffness * 0.7f, damping);
            }
        }
    }

    mesh.RecalculateBounds();
    mesh.FLAGS = 0;
    return mesh;
}
PhysicalMesh CreateSubdividedRamp(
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
    glm::vec3 minCorner = center;
    glm::vec3 maxCorner = center + size;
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
   int c000 = createVertex({minCorner.x, minCorner.y, minCorner.z}, {0, 0});
    int c100 = createVertex({maxCorner.x, minCorner.y, minCorner.z}, {1, 0});
    int c001 = createVertex({minCorner.x, minCorner.y, maxCorner.z}, {0, 1});
    int c101 = createVertex({maxCorner.x, minCorner.y, maxCorner.z}, {1, 1});
   int c010 = createVertex({minCorner.x, minCorner.y, minCorner.z}, {0, 0});
    int c110 = createVertex({maxCorner.x, minCorner.y, minCorner.z}, {1, 0});
    int c011 = createVertex({minCorner.x, maxCorner.y, maxCorner.z}, {0, 1});
    int c111 = createVertex({maxCorner.x, maxCorner.y, maxCorner.z}, {1, 1});
    std::unordered_map<uint64_t, int> edgeMap;
    auto getEdgeVertex = [&](int a, int b) -> int {
        int lo = std::min(a, b);
        int hi = std::max(a, b);
        uint64_t key = ((uint64_t)(uint32_t)lo << 32) | (uint32_t)hi;
        auto it = edgeMap.find(key);
        if (it != edgeMap.end())
            return it->second;
        const auto& va = mesh.vertices[a];
        const auto& vb = mesh.vertices[b];
        int idx = createVertex(
            (va.position + vb.position) * 0.5f,
            (va.UV + vb.UV) * 0.5f
        );
        edgeMap[key] = idx;
        return idx;
    };
    auto addSubdividedQuad = [&](int c0, int c1, int c2, int c3) -> int {
        int e01 = getEdgeVertex(c0, c1);
        int e12 = getEdgeVertex(c1, c2);
        int e23 = getEdgeVertex(c2, c3);
        int e30 = getEdgeVertex(c3, c0);
        const auto& v0 = mesh.vertices[c0];
        const auto& v1 = mesh.vertices[c1];
        const auto& v2 = mesh.vertices[c2];
        const auto& v3 = mesh.vertices[c3];
        int faceCenter = createVertex(
            (v0.position + v1.position + v2.position + v3.position) * 0.25f,
            (v0.UV + v1.UV + v2.UV + v3.UV) * 0.25f
        );
        mesh.triangles.push_back({c0, e01, faceCenter});
        mesh.triangles.push_back({e01, c1, faceCenter});
        mesh.triangles.push_back({c1, e12, faceCenter});
        mesh.triangles.push_back({e12, c2, faceCenter});
        mesh.triangles.push_back({c2, e23, faceCenter});
        mesh.triangles.push_back({e23, c3, faceCenter});
        mesh.triangles.push_back({c3, e30, faceCenter});
        mesh.triangles.push_back({e30, c0, faceCenter});
        return faceCenter;
    };
   int bottomCenter = addSubdividedQuad(c000, c100, c101, c001);
   int topCenter = addSubdividedQuad(c010, c011, c111, c110);
   int frontCenter = addSubdividedQuad(c000, c010, c110, c100);
   int backCenter = addSubdividedQuad(c001, c101, c111, c011);
   int leftCenter = addSubdividedQuad(c000, c001, c011, c010);
   int rightCenter = addSubdividedQuad(c100, c110, c111, c101);
   int internalCenter = createVertex(
        center + glm::vec3(0.0f, size.y * 0.25f, size.z * 0.5f),
        glm::vec2(0.5f)
    );
   std::unordered_set<uint64_t> uniqueEdgePairs;
    auto addConstraint = [&](int a, int b, float s, float d) {
        if (a == b || a < 0 || b < 0)
            return;
        int lo = std::min(a, b);
        int hi = std::max(a, b);
        uint64_t key =
            ((uint64_t)(uint32_t)lo << 32) |
            (uint32_t)hi;
        if (!uniqueEdgePairs.insert(key).second)
            return;
        float restLen = glm::length(
            mesh.vertices[a].position -
            mesh.vertices[b].position
        );
        mesh.constraints.push_back({
            a, b, restLen, s, d, 0.0f
        });
    };
    for (const auto& tri : mesh.triangles) {
        addConstraint(tri.v0, tri.v1, stiffness, damping);
        addConstraint(tri.v1, tri.v2, stiffness, damping);
        addConstraint(tri.v2, tri.v0, stiffness, damping);
    }
    for (int i = 0; i < (int)mesh.vertices.size(); ++i) {
        if (i != internalCenter)
            addConstraint(internalCenter, i, stiffness, damping);
    }
    addConstraint(frontCenter, backCenter, stiffness, damping);
    addConstraint(leftCenter, rightCenter, stiffness, damping);
    addConstraint(bottomCenter, topCenter, stiffness, damping);
    mesh.RecalculateBounds();
    mesh.FLAGS = 0;
    return mesh;
}
#include "Wavefront.cpp"
PhysicalMesh CreateSubdividedVoxel(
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
    glm::vec3 minCorner = center;
    glm::vec3 maxCorner = center + size * 1.0f;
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
   int internalCenterIdx = createVertex(center, glm::vec2(0.5f, 0.5f));
   int c000 = createVertex(glm::vec3(minCorner.x, minCorner.y, minCorner.z), glm::vec2(0.0f, 0.0f));
    int c100 = createVertex(glm::vec3(maxCorner.x, minCorner.y, minCorner.z), glm::vec2(1.0f, 0.0f));
    int c010 = createVertex(glm::vec3(minCorner.x, maxCorner.y, minCorner.z), glm::vec2(0.0f, 1.0f));
    int c110 = createVertex(glm::vec3(maxCorner.x, maxCorner.y, minCorner.z), glm::vec2(1.0f, 1.0f));
    int c001 = createVertex(glm::vec3(minCorner.x, minCorner.y, maxCorner.z), glm::vec2(0.0f, 0.0f));
    int c101 = createVertex(glm::vec3(maxCorner.x, minCorner.y, maxCorner.z), glm::vec2(1.0f, 0.0f));
    int c011 = createVertex(glm::vec3(minCorner.x, maxCorner.y, maxCorner.z), glm::vec2(0.0f, 1.0f));
    int c111 = createVertex(glm::vec3(maxCorner.x, maxCorner.y, maxCorner.z), glm::vec2(1.0f, 1.0f));
   std::unordered_map<uint64_t, int> edgeMap;
    auto getEdgeVertex = [&](int a, int b) -> int {
        int lo = std::min(a, b);
        int hi = std::max(a, b);
        uint64_t key = ((uint64_t)(uint32_t)lo << 32) | (uint32_t)hi;
        auto it = edgeMap.find(key);
        if (it != edgeMap.end()) return it->second;
        const auto& va = mesh.vertices[a];
        const auto& vb = mesh.vertices[b];
        int edgeIdx = createVertex((va.position + vb.position) * 0.5f, (va.UV + vb.UV) * 0.5f);
        edgeMap[key] = edgeIdx;
        return edgeIdx;
    };
   auto addSubdividedQuad = [&](int c0, int c1, int c2, int c3) -> int {
        int e01 = getEdgeVertex(c0, c1);
        int e12 = getEdgeVertex(c1, c2);
        int e23 = getEdgeVertex(c2, c3);
        int e30 = getEdgeVertex(c3, c0);
        const auto& v0 = mesh.vertices[c0];
        const auto& v1 = mesh.vertices[c1];
        const auto& v2 = mesh.vertices[c2];
        const auto& v3 = mesh.vertices[c3];
        int faceCenterIdx = createVertex((v0.position + v1.position + v2.position + v3.position) * 0.25f,
                                         (v0.UV + v1.UV + v2.UV + v3.UV) * 0.25f);
        mesh.triangles.push_back({ c0,  e01, faceCenterIdx });
        mesh.triangles.push_back({ e01, c1,  faceCenterIdx });
        mesh.triangles.push_back({ c1,  e12, faceCenterIdx });
        mesh.triangles.push_back({ e12, c2,  faceCenterIdx });
        mesh.triangles.push_back({ c2,  e23, faceCenterIdx });
        mesh.triangles.push_back({ e23, c3,  faceCenterIdx });
        mesh.triangles.push_back({ c3,  e30, faceCenterIdx });
        mesh.triangles.push_back({ e30, c0,  faceCenterIdx });
        return faceCenterIdx;
    };
   int frontCenter  = addSubdividedQuad(c001, c101, c111, c011);
    int backCenter   = addSubdividedQuad(c100, c000, c010, c110);
    int leftCenter   = addSubdividedQuad(c000, c001, c011, c010);
    int rightCenter  = addSubdividedQuad(c101, c100, c110, c111);
    int bottomCenter = addSubdividedQuad(c000, c100, c101, c001); 
    int topCenter    = addSubdividedQuad(c010, c011, c111, c110);
   std::unordered_set<uint64_t> uniqueEdgePairs;
    auto addConstraint = [&](int a, int b, float s, float d) {
        if (a == b || a < 0 || b < 0) return;
        int lo = std::min(a, b);
        int hi = std::max(a, b);
        uint64_t key = ((uint64_t)(uint32_t)lo << 32) | (uint32_t)hi;
        if (!uniqueEdgePairs.insert(key).second) return;
        float restLen = glm::length(mesh.vertices[a].position - mesh.vertices[b].position);
        mesh.constraints.push_back({ a, b, restLen, s, d, 0.0f });
    };
    for (const auto& tri : mesh.triangles) {
        addConstraint(tri.v0, tri.v1, stiffness, damping);
        addConstraint(tri.v1, tri.v2, stiffness, damping);
        addConstraint(tri.v2, tri.v0, stiffness, damping);
    }
    int totalVerts = (int)mesh.vertices.size();
    for (int i = 0; i < totalVerts; ++i) {
        if (i != internalCenterIdx) {
            addConstraint(internalCenterIdx, i, stiffness, damping);
        }
    }
    addConstraint(c000, c111, stiffness, damping);
    addConstraint(c100, c011, stiffness, damping);
    addConstraint(c010, c101, stiffness, damping);
    addConstraint(c110, c001, stiffness, damping);
    addConstraint(frontCenter, backCenter, stiffness, damping);
    addConstraint(leftCenter, rightCenter, stiffness, damping);
    addConstraint(bottomCenter, topCenter, stiffness, damping);
    mesh.RecalculateBounds();
    mesh.FLAGS = 0;
    return mesh;
} 
PhysicalMesh CreateCompositeStructure(
    const glm::vec3& position,
    float mpv,
    float stiffness,
    float damping,
    float friction,
    float restitution,
    SDL_Surface* surface = nullptr
) {
    PhysicalMesh mesh;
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
        int index = static_cast<int>(mesh.vertices.size());
        mesh.vertices.push_back(v);
        return index;
    };
    std::unordered_set<uint64_t> uniqueEdgePairs;
    auto addConstraint = [&](int a, int b, float s, float d) {
        if (a == b || a < 0 || b < 0) return;
        int lo = std::min(a, b);
        int hi = std::max(a, b);
        uint64_t key = (static_cast<uint64_t>(static_cast<uint32_t>(lo)) << 32) | static_cast<uint32_t>(hi);
        if (!uniqueEdgePairs.insert(key).second) return;
        float restLen = glm::length(mesh.vertices[a].position - mesh.vertices[b].position);
        mesh.constraints.push_back({ a, b, restLen, s, d, 0.0f });
    };
    const float PI = 3.14159265358979323846f;
   glm::mat4 rotMatrix = glm::rotate(glm::mat4(1.0f), glm::radians(90.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    auto getRotatedPos = [&](const glm::vec3& localOffset) {
        glm::vec4 rotated = rotMatrix * glm::vec4(localOffset, 1.0f);
        return position + glm::vec3(rotated);
    };
   int midStartIndex = static_cast<int>(mesh.vertices.size());
   int midInternal = createVertex(getRotatedPos(glm::vec3(0.0f, 0.0f, 0.0f)), glm::vec2(0.125f, 0.5f));
    int mc000 = createVertex(getRotatedPos(glm::vec3(-0.4f, -0.1f, -0.1f)), glm::vec2(0.0f, 0.0f));
    int mc100 = createVertex(getRotatedPos(glm::vec3( 0.4f, -0.1f, -0.1f)), glm::vec2(0.25f, 0.0f));
    int mc010 = createVertex(getRotatedPos(glm::vec3(-0.4f,  0.1f, -0.1f)), glm::vec2(0.0f, 1.0f));
    int mc110 = createVertex(getRotatedPos(glm::vec3( 0.4f,  0.1f, -0.1f)), glm::vec2(0.25f, 1.0f));
    int mc001 = createVertex(getRotatedPos(glm::vec3(-0.4f, -0.1f,  0.1f)), glm::vec2(0.0f, 0.0f));
    int mc101 = createVertex(getRotatedPos(glm::vec3( 0.4f, -0.1f,  0.1f)), glm::vec2(0.25f, 0.0f));
    int mc011 = createVertex(getRotatedPos(glm::vec3(-0.4f,  0.1f,  0.1f)), glm::vec2(0.0f, 1.0f));
    int mc111 = createVertex(getRotatedPos(glm::vec3( 0.4f,  0.1f,  0.1f)), glm::vec2(0.25f, 1.0f));
    std::unordered_map<uint64_t, int> edgeMap;
    auto getEdgeVertex = [&](int a, int b, float uMin, float uMax) -> int {
        int lo = std::min(a, b);
        int hi = std::max(a, b);
        uint64_t key = ((uint64_t)(uint32_t)lo << 32) | (uint32_t)hi;
        auto it = edgeMap.find(key);
        if (it != edgeMap.end()) return it->second;
        const auto& va = mesh.vertices[a];
        const auto& vb = mesh.vertices[b];
        glm::vec2 scaledUV = glm::vec2(uMin + (uMax - uMin) * 0.5f, (va.UV.y + vb.UV.y) * 0.5f);
        int edgeIdx = createVertex((va.position + vb.position) * 0.5f, scaledUV);
        edgeMap[key] = edgeIdx;
        return edgeIdx;
    };
    auto addQuadFace = [&](int c0, int c1, int c2, int c3, float uMin, float uMax) {
        int e01 = getEdgeVertex(c0, c1, uMin, uMax);
        int e12 = getEdgeVertex(c1, c2, uMin, uMax);
        int e23 = getEdgeVertex(c2, c3, uMin, uMax);
        int e30 = getEdgeVertex(c3, c0, uMin, uMax);
        const auto& v0 = mesh.vertices[c0];
        const auto& v1 = mesh.vertices[c1];
        const auto& v2 = mesh.vertices[c2];
        const auto& v3 = mesh.vertices[c3];
        int fc = createVertex((v0.position + v1.position + v2.position + v3.position) * 0.25f,
                              glm::vec2((uMin + uMax) * 0.5f, 0.5f));
        mesh.triangles.push_back({ c0,  e01, fc });
        mesh.triangles.push_back({ e01, c1,  fc });
        mesh.triangles.push_back({ c1,  e12, fc });
        mesh.triangles.push_back({ e12, c2,  fc });
        mesh.triangles.push_back({ c2,  e23, fc });
        mesh.triangles.push_back({ e23, c3,  fc });
        mesh.triangles.push_back({ c3,  e30, fc });
        mesh.triangles.push_back({ e30, c0,  fc });
    };
    addQuadFace(mc001, mc101, mc111, mc011, 0.0f, 0.25f);
    addQuadFace(mc100, mc000, mc010, mc110, 0.0f, 0.25f);
    addQuadFace(mc000, mc001, mc011, mc010, 0.0f, 0.25f);
    addQuadFace(mc101, mc100, mc110, mc111, 0.0f, 0.25f);
    addQuadFace(mc000, mc100, mc101, mc001, 0.0f, 0.25f);
    addQuadFace(mc010, mc011, mc111, mc110, 0.0f, 0.25f);
    int midEndIndex = static_cast<int>(mesh.vertices.size());
   int wheelStartIndex = static_cast<int>(mesh.vertices.size());
    constexpr int N = 24;
    float wheelRadius = 0.1f;
    float wheelWidth = 0.5f;
    float halfWidth = wheelWidth * 0.5f;
   glm::vec3 wheelCenterLocal = glm::vec3(-0.2f, 0.2f, 0.0f);
    int wLeftCenter  = createVertex(getRotatedPos(wheelCenterLocal + glm::vec3(-halfWidth, 0.0f, 0.0f)), glm::vec2(0.625f, 0.5f));
    int wMidCenter   = createVertex(getRotatedPos(wheelCenterLocal), glm::vec2(0.625f, 0.5f));
    int wRightCenter = createVertex(getRotatedPos(wheelCenterLocal + glm::vec3(halfWidth, 0.0f, 0.0f)),  glm::vec2(0.625f, 0.5f));
    int wLeftRing[N], wMidRing[N], wRightRing[N];
    for (int i = 0; i < N; ++i) {
        float angle = 2.0f * PI * static_cast<float>(i) / N;
        float y = wheelRadius * sinf(angle);
        float z = wheelRadius * cosf(angle);
        float uFrac = static_cast<float>(i) / N;
        float uVal = 0.5f + uFrac * 0.25f;
        wLeftRing[i]  = createVertex(getRotatedPos(wheelCenterLocal + glm::vec3(-halfWidth, y, z)), glm::vec2(uVal, 0.0f));
        wMidRing[i]   = createVertex(getRotatedPos(wheelCenterLocal + glm::vec3(0.0f, y, z)),       glm::vec2(uVal, 0.5f));
        wRightRing[i] = createVertex(getRotatedPos(wheelCenterLocal + glm::vec3(halfWidth, y, z)),  glm::vec2(uVal, 1.0f));
    }
    for (int i = 0; i < N; ++i) {
        int next = (i + 1) % N;
        mesh.triangles.push_back({ wLeftCenter, wLeftRing[next], wLeftRing[i] });
        mesh.triangles.push_back({ wRightCenter, wRightRing[i], wRightRing[next] });
        mesh.triangles.push_back({ wLeftRing[i], wLeftRing[next], wMidRing[next] });
        mesh.triangles.push_back({ wLeftRing[i], wMidRing[next], wMidRing[i] });
        mesh.triangles.push_back({ wMidRing[i], wMidRing[next], wRightRing[next] });
        mesh.triangles.push_back({ wMidRing[i], wRightRing[next], wRightRing[i] });
    }
    int wheelEndIndex = static_cast<int>(mesh.vertices.size());
   int botStartIndex = static_cast<int>(mesh.vertices.size());
    glm::vec3 botMinLocal = glm::vec3(0.1f, -0.3f, -0.1f);
    glm::vec3 botMaxLocal = glm::vec3(0.5f, -0.1f,  0.1f);
    glm::vec3 botCenterLocal = (botMinLocal + botMaxLocal) * 0.5f;
    int botInternal = createVertex(getRotatedPos(botCenterLocal), glm::vec2(0.375f, 0.5f));
    int bc000 = createVertex(getRotatedPos(glm::vec3(botMinLocal.x, botMinLocal.y, botMinLocal.z)), glm::vec2(0.25f, 0.0f));
    int bc100 = createVertex(getRotatedPos(glm::vec3(botMaxLocal.x, botMinLocal.y, botMinLocal.z)), glm::vec2(0.5f, 0.0f));
    int bc010 = createVertex(getRotatedPos(glm::vec3(botMinLocal.x, botMaxLocal.y, botMinLocal.z)), glm::vec2(0.25f, 1.0f));
    int bc110 = createVertex(getRotatedPos(glm::vec3(botMaxLocal.x, botMaxLocal.y, botMinLocal.z)), glm::vec2(0.5f, 1.0f));
    int bc001 = createVertex(getRotatedPos(glm::vec3(botMinLocal.x, botMinLocal.y, botMaxLocal.z)), glm::vec2(0.25f, 0.0f));
    int bc101 = createVertex(getRotatedPos(glm::vec3(botMaxLocal.x, botMinLocal.y, botMaxLocal.z)), glm::vec2(0.5f, 0.0f));
    int bc011 = createVertex(getRotatedPos(glm::vec3(botMinLocal.x, botMaxLocal.y, botMaxLocal.z)), glm::vec2(0.25f, 1.0f));
    int bc111 = createVertex(getRotatedPos(glm::vec3(botMaxLocal.x, botMaxLocal.y, botMaxLocal.z)), glm::vec2(0.5f, 1.0f));
    addQuadFace(bc001, bc101, bc111, bc011, 0.25f, 0.5f);
    addQuadFace(bc100, bc000, bc010, bc110, 0.25f, 0.5f);
    addQuadFace(bc000, bc001, bc011, bc010, 0.25f, 0.5f);
    addQuadFace(bc101, bc100, bc110, bc111, 0.25f, 0.5f);
    addQuadFace(bc000, bc100, bc101, bc001, 0.25f, 0.5f);
    addQuadFace(bc010, bc011, bc111, bc110, 0.25f, 0.5f);
    int botEndIndex = static_cast<int>(mesh.vertices.size());
   for (const auto& tri : mesh.triangles) {
        addConstraint(tri.v0, tri.v1, stiffness, damping);
        addConstraint(tri.v1, tri.v2, stiffness, damping);
        addConstraint(tri.v2, tri.v0, stiffness, damping);
    }
   for (int i = midStartIndex; i < midEndIndex; ++i) {
        if (i != midInternal) addConstraint(midInternal, i, stiffness, damping);
    }
    for (int i = botStartIndex; i < botEndIndex; ++i) {
        if (i != botInternal) addConstraint(botInternal, i, stiffness, damping);
    }
   for (int i = 0; i < N; ++i) {
        int next = (i + 1) % N;
        int opposite = (i + N / 2) % N;
        addConstraint(wLeftRing[i], wMidRing[i], stiffness, damping);
        addConstraint(wMidRing[i], wRightRing[i], stiffness, damping);
        addConstraint(wLeftCenter, wLeftRing[i], stiffness, damping);
        addConstraint(wMidCenter, wMidRing[i], stiffness, damping);
        addConstraint(wRightCenter, wRightRing[i], stiffness, damping);
        addConstraint(wLeftRing[i], wLeftRing[opposite], stiffness, damping);
        addConstraint(wRightRing[i], wRightRing[opposite], stiffness, damping);
    }
   float stitchThreshold = 0.3f;
    for (int i = 0; i < static_cast<int>(mesh.vertices.size()); ++i) {
        for (int j = i + 1; j < static_cast<int>(mesh.vertices.size()); ++j) {
            bool iInMid = (i >= midStartIndex && i < midEndIndex);
            bool jInWheel = (j >= wheelStartIndex && j < wheelEndIndex);
            bool iInWheel = (i >= wheelStartIndex && i < wheelEndIndex);
            bool jInBot = (j >= botStartIndex && j < botEndIndex);
            if ((iInMid && jInWheel) || (iInWheel && jInBot) || (iInMid && jInBot)) {
                float dist = glm::length(mesh.vertices[i].position - mesh.vertices[j].position);
                if (dist <= stitchThreshold) {
                    addConstraint(i, j, stiffness, damping);
                }
            }
        }
    }
    mesh.RecalculateBounds();
    mesh.FLAGS = 0;
    return mesh;
}
#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>
#include <algorithm>
#include <cstdint>
#include <unordered_set>
#include <utility>
#include <vector>

PhysicalMesh CreateBasicEngine(
    const glm::vec3& origin,
    float scale,
    float mpv,
    float stiffness,
    float damping,
    float friction,
    float restitution,
    SDL_Surface* surface = nullptr
) {
    struct PartSpan {
        int startVertex = 0;
        int endVertex   = 0;
        glm::vec3 center{0.0f};
        glm::vec3 size{0.0f};
    };

    PhysicalMesh engine;
    std::vector<PartSpan> parts;
    parts.reserve(4);

    auto makePairKey = [](int a, int b) -> uint64_t {
        if (a > b) std::swap(a, b);
        return (static_cast<uint64_t>(static_cast<uint32_t>(a)) << 32) |
                static_cast<uint32_t>(b);
    };

    std::unordered_set<uint64_t> pairSet;
    pairSet.reserve(4096);

    auto addConstraintIfNew = [&](int a, int b, float cStiffness, float cDamping) {
        int vertCount = static_cast<int>(engine.vertices.size());
        if (a == b || a < 0 || b < 0 || a >= vertCount || b >= vertCount) return;

        uint64_t key = makePairKey(a, b);
        if (!pairSet.insert(key).second) return;

        float restLength = glm::length(
            engine.vertices[a].position - engine.vertices[b].position
        );
        if (restLength <= 1e-6f) return;

        engine.constraints.push_back({
            a,
            b,
            restLength,
            cStiffness,
            cDamping,
            0.0f
        });
    };

    auto voxel = [&](const glm::vec3& localCenter, const glm::vec3& localSize) {
        glm::vec3 center = origin + localCenter * scale;
        glm::vec3 size   = localSize * scale;

        int vertexOffset = static_cast<int>(engine.vertices.size());
        PhysicalMesh part = CreateSubdividedVoxel(
            center,
            size,
            mpv,
            stiffness,
            damping,
            friction,
            restitution,
            surface
        );

        engine.vertices.insert(
            engine.vertices.end(),
            part.vertices.begin(),
            part.vertices.end()
        );

        engine.triangles.reserve(engine.triangles.size() + part.triangles.size());
        for (const TriangleFace& tri : part.triangles) {
            engine.triangles.push_back({
                tri.v0 + vertexOffset,
                tri.v1 + vertexOffset,
                tri.v2 + vertexOffset
            });
        }

        engine.constraints.reserve(engine.constraints.size() + part.constraints.size());
        for (const DistanceConstraint& c : part.constraints) {
            int a = c.indexA + vertexOffset;
            int b = c.indexB + vertexOffset;
            pairSet.insert(makePairKey(a, b));
            engine.constraints.push_back({
                a,
                b,
                c.restLength,
                c.stiffness,
                c.damping,
                0.0f
            });
        }

        parts.push_back({
            vertexOffset,
            static_cast<int>(engine.vertices.size()),
            center,
            size
        });
    };

    voxel(glm::vec3(-1.45f,  0.0f,   0.0f), glm::vec3(3.1f,  1.65f, 2.35f)); 
    voxel(glm::vec3(-1.35f, -0.95f,  0.0f), glm::vec3(2.8f,  0.75f, 2.0f));  
    voxel(glm::vec3(-1.45f,  1.05f,  0.0f), glm::vec3(2.9f,  0.95f, 2.55f));
    voxel(glm::vec3( 1.35f,  0.05f,  0.0f), glm::vec3(1.1f,  1.55f, 1.9f));  

    const float weldReach = 1.15f * scale;
    const float maxDist2  = weldReach * weldReach;
    const int linksPerVertex = 4;
    const float weldStiff = stiffness * 2.5f;
    const float weldDamp  = damping * 2.0f;

    std::vector<std::pair<float, int>> neighbors;
    neighbors.reserve(48);

    for (size_t i = 0; i < parts.size(); ++i) {
        for (size_t j = i + 1; j < parts.size(); ++j) {
            for (int a = parts[i].startVertex; a < parts[i].endVertex; ++a) {
                neighbors.clear();
                const glm::vec3& posA = engine.vertices[a].position;

                for (int b = parts[j].startVertex; b < parts[j].endVertex; ++b) {
                    if (a == b) continue;
                    glm::vec3 d = posA - engine.vertices[b].position;
                    float d2 = glm::dot(d, d);
                    if (d2 <= maxDist2) {
                        neighbors.emplace_back(d2, b);
                    }
                }

                if (neighbors.empty()) continue;

                int keep = std::min(linksPerVertex, static_cast<int>(neighbors.size()));
                std::partial_sort(
                    neighbors.begin(),
                    neighbors.begin() + keep,
                    neighbors.end(),
                    [](const auto& x, const auto& y) { return x.first < y.first; }
                );

                for (int k = 0; k < keep; ++k) {
                    addConstraintIfNew(a, neighbors[k].second, weldStiff, weldDamp);
                }
            }
        }
    }

    for (size_t i = 0; i < parts.size(); ++i) {
        for (size_t j = i + 1; j < parts.size(); ++j) {
            float bestDist2 = std::numeric_limits<float>::max();
            int bestA = -1;
            int bestB = -1;

            for (int a = parts[i].startVertex; a < parts[i].endVertex; ++a) {
                for (int b = parts[j].startVertex; b < parts[j].endVertex; ++b) {
                    glm::vec3 d = engine.vertices[a].position - engine.vertices[b].position;
                    float d2 = glm::dot(d, d);
                    if (d2 < bestDist2) {
                        bestDist2 = d2;
                        bestA = a;
                        bestB = b;
                    }
                }
            }

            if (bestA >= 0 && bestB >= 0) {
                addConstraintIfNew(bestA, bestB, stiffness * 3.0f, damping * 2.5f);
            }
        }
    }

    engine.RecalculateBounds();
    engine.FLAGS = ENGINE;
    return engine;
}
int otherkid = 0;
int Begin() {
    otherkid = 1;
    return 0;
}bool DoButton(
    SDL_Window *window,
    SDL_Surface* surface, 
    TTF_Font* font, 
    const char* text, 
    int x, int y, int width, int height, 
    Uint32 normalColor, Uint32 hoverColor, 
    SDL_Color textColor
) {
    if (!surface) return false;    static float mouseX = 0.0f, mouseY = 0.0f;
    static Uint32 mouseState;
    static int premouseState = 0;
    if (otherkid) {
        premouseState = mouseState; 
        mouseState = SDL_GetMouseState(&mouseX, &mouseY);
    }
    otherkid = 0;
    int winW = 0, winH = 0;
    if (window) {
        SDL_GetWindowSize(window, &winW, &winH);
    }
   float scaleX = (winW > 0) ? (float)surface->w / (float)winW : 1.0f;
    float scaleY = (winH > 0) ? (float)surface->h / (float)winH : 1.0f;    int renderMouseX = static_cast<int>(mouseX * scaleX);
    int renderMouseY = static_cast<int>(mouseY * scaleY);    bool isHovered = (renderMouseX >= x && renderMouseX <= x + width &&
                      renderMouseY >= y && renderMouseY <= y + height);
   SDL_Rect rect = { x, y, width, height };
    SDL_FillSurfaceRect(surface, &rect, isHovered ? hoverColor : normalColor);    if (font && text) {
        SDL_Surface* textSurface = TTF_RenderText_Blended(font, text, 0, textColor);
        if (textSurface) {
            SDL_Rect textRect;
            textRect.x = x + (width - textSurface->w) / 2;
            textRect.y = y + (height - textSurface->h) / 2;
            textRect.w = textSurface->w;
            textRect.h = textSurface->h;            SDL_BlitSurface(textSurface, NULL, surface, &textRect);
            SDL_DestroySurface(textSurface);
        }
    }
    return isHovered && (mouseState & SDL_BUTTON_LMASK && !(premouseState & SDL_BUTTON_LMASK));
}
static Uint32 preMouseState = 0;
void End() {
    Uint32 mouseState = SDL_GetMouseState(NULL, NULL);
       preMouseState = mouseState;  
}
bool DoTextInput(
    SDL_Window* window,
    SDL_Surface* surface,
    TTF_Font* font,
    std::string& textBuffer,  
    bool& isFocused,          
    int x, int y, int width, int height,
    Uint32 normalColor, Uint32 focusColor, Uint32 activeBorderColor,
    SDL_Color textColor
) {
    if (!surface) return false;    float mouseX = 0.0f, mouseY = 0.0f;
   Uint32 mouseState = SDL_GetMouseState(&mouseX, &mouseY);    int winW = 0, winH = 0;
    if (window) {
        SDL_GetWindowSize(window, &winW, &winH);
    }
      float scaleX = (winW > 0) ? (float)surface->w / (float)winW : 1.0f;
    float scaleY = (winH > 0) ? (float)surface->h / (float)winH : 1.0f;    int renderMouseX = static_cast<int>(mouseX * scaleX);
    int renderMouseY = static_cast<int>(mouseY * scaleY);    
    bool isHovered = (renderMouseX >= x && renderMouseX <= x + width &&
                      renderMouseY >= y && renderMouseY <= y + height);    
    bool mouseClicked = (mouseState & SDL_BUTTON_LMASK) && !(preMouseState & SDL_BUTTON_LMASK);
    if (mouseClicked) {
        if (isHovered && !isFocused) {
            isFocused = true;
            SDL_StartTextInput(window); 
        } else if (!isHovered && isFocused) {
            isFocused = false;
        }
    }    SDL_Rect rect = { x, y, width, height };
    SDL_FillSurfaceRect(surface, &rect, isFocused ? focusColor : normalColor);    if (isFocused) {
        SDL_Rect borderRect = { x - 1, y - 1, width + 2, height + 2 };
        SDL_FillSurfaceRect(surface, &borderRect, activeBorderColor);
        SDL_FillSurfaceRect(surface, &rect, focusColor);
    }    std::string displayText = textBuffer;
    if (isFocused) {
        displayText += "|";
    }    if (font && !displayText.empty()) {
        SDL_Surface* textSurface = TTF_RenderText_Blended(font, displayText.c_str(), 0, textColor);
        if (textSurface) {
            SDL_Rect textRect;
            textRect.x = x + 8;
            textRect.y = y + (height - textSurface->h) / 2;
            textRect.w = textSurface->w;
            textRect.h = textSurface->h;            SDL_SetSurfaceClipRect(surface, &rect);
            SDL_BlitSurface(textSurface, NULL, surface, &textRect);
            SDL_SetSurfaceClipRect(surface, NULL);             SDL_DestroySurface(textSurface);
        }
    }    return isFocused;
}struct Ray {
    glm::vec3 origin;
    glm::vec3 dir;
};Ray GetCameraRay(const PhysicalCamera& cam, float mouseX, float mouseY, int screenW, int screenH) {
    float x = (2.0f * mouseX) / screenW - 1.0f;
    float y = 1.0f - (2.0f * mouseY) / screenH;    float tanFov = tanf(glm::radians(cam.fov * 0.5f));
    float aspect = static_cast<float>(screenW) / static_cast<float>(screenH);
    glm::vec3 rayView = glm::normalize(glm::vec3(x * aspect * tanFov, y * tanFov, 1.0f));    glm::mat4 rot = glm::mat4(1.0f);
    rot = glm::rotate(rot, glm::radians(cam.rotation.y), glm::vec3(0.0f, 1.0f, 0.0f));
    rot = glm::rotate(rot, glm::radians(cam.rotation.x), glm::vec3(1.0f, 0.0f, 0.0f));
    rot = glm::rotate(rot, glm::radians(cam.rotation.z), glm::vec3(0.0f, 0.0f, 1.0f));    Ray ray;
    ray.origin = cam.position;
    ray.dir = glm::normalize(glm::vec3(rot * glm::vec4(rayView, 0.0f)));
    return ray;
}bool RaycastMesh(const Ray& ray, PhysicalMesh& mesh, float& outT) {
    outT = FLT_MAX;
    bool hit = false;    if (!mesh.boundingBox.IntersectsSegment(ray.origin, ray.origin + ray.dir * 1000.0f)) {
        return false;
    }    for (const auto& tri : mesh.triangles) {
        glm::vec3 p0 = mesh.vertices[tri.v0].position;
        glm::vec3 p1 = mesh.vertices[tri.v1].position;
        glm::vec3 p2 = mesh.vertices[tri.v2].position;        glm::vec3 e1 = p1 - p0;
        glm::vec3 e2 = p2 - p0;
        glm::vec3 pvec = glm::cross(ray.dir, e2);
        float det = glm::dot(e1, pvec);        if (std::abs(det) < 1e-6f) continue;        float invDet = 1.0f / det;
        glm::vec3 tvec = ray.origin - p0;
        float u = glm::dot(tvec, pvec) * invDet;
        if (u < 0.0f || u > 1.0f) continue;        glm::vec3 qvec = glm::cross(tvec, e1);
        float v = glm::dot(ray.dir, qvec) * invDet;
        if (v < 0.0f || u + v > 1.0f) continue;        float t = glm::dot(e2, qvec) * invDet;
        if (t > 0.001f && t < outT) {
            outT = t;
            hit = true;
        }
    }
    return hit;
}glm::vec3 eulerToPosition(const glm::vec3& eulerDegrees, float distance, const glm::vec3& origin) {
    glm::vec3 eulerRadians = glm::radians(eulerDegrees);
    glm::mat4 rotation = glm::eulerAngleYXZ(eulerRadians.y, eulerRadians.x, eulerRadians.z);
    glm::vec4 forward = rotation * glm::vec4(0, 0, 1, 0);
    return origin + glm::vec3(forward) * distance;
}glm::vec3 GetMeshCenter(const PhysicalMesh& mesh) {
    if (mesh.vertices.empty()) return glm::vec3(0.0f);
    glm::vec3 sum(0.0f);
    for (const auto& v : mesh.vertices) {
        sum += v.position;
    }
    return sum / static_cast<float>(mesh.vertices.size());
}void TranslateMesh(PhysicalMesh& mesh, const glm::vec3& translation) {
    for (auto& v : mesh.vertices) {
            v.position += translation;
        if (v.invMass != 0.0f) {
            v.velocity += translation;
        }
    }
    mesh.RecalculateBounds();
}void ScaleMesh(PhysicalMesh& mesh, const glm::vec3& scaleFactors) {
    glm::vec3 center = GetMeshCenter(mesh);
    glm::mat4 scaleMat = glm::translate(glm::mat4(1.0f), center);
    scaleMat = glm::scale(scaleMat, scaleFactors);
    scaleMat = glm::translate(scaleMat, -center);    for (auto& v : mesh.vertices) {
        v.position = glm::vec3(scaleMat * glm::vec4(v.position, 1.0f));
        v.prevPosition = glm::vec3(scaleMat * glm::vec4(v.prevPosition, 1.0f));
   }
    for (auto& c : mesh.constraints) {
        c.restLength = glm::length(mesh.vertices[c.indexA].position - mesh.vertices[c.indexB].position);
    }
    mesh.RecalculateBounds();
}void RotateMesh(PhysicalMesh& mesh, const glm::vec3& rotationDegrees) {
    glm::vec3 center = GetMeshCenter(mesh);
    glm::mat4 rot = glm::mat4(1.0f);
    rot = glm::rotate(rot, glm::radians(rotationDegrees.x), glm::vec3(1.0f, 0.0f, 0.0f));
    rot = glm::rotate(rot, glm::radians(rotationDegrees.y), glm::vec3(0.0f, 1.0f, 0.0f));
    rot = glm::rotate(rot, glm::radians(rotationDegrees.z), glm::vec3(0.0f, 0.0f, 1.0f));    for (auto& v : mesh.vertices) {
        glm::vec3 rel = v.position - center;
        v.position = center + glm::vec3(rot * glm::vec4(rel, 1.0f));
        v.velocity = glm::vec3(rot * glm::vec4(rel, 1.0f));
   }
    mesh.RecalculateBounds();
}enum GizmoMode { GIZMO_NONE, GIZMO_TRANSLATE, GIZMO_SCALE, GIZMO_ROTATE };
static glm::mat4 getViewMatrix(const PhysicalCamera& cam, glm::vec3 worldPos) {
    glm::mat4 viewMatrix = glm::mat4(1.0f);
    viewMatrix = glm::rotate(viewMatrix, glm::radians(-cam.rotation.x), glm::vec3(1.0f, 0.0f, 0.0f));
    viewMatrix = glm::rotate(viewMatrix, glm::radians(-cam.rotation.y), glm::vec3(0.0f, 1.0f, 0.0f));
    viewMatrix = glm::rotate(viewMatrix, glm::radians(-cam.rotation.z), glm::vec3(0.0f, 0.0f, 1.0f));
    viewMatrix = glm::translate(viewMatrix, -cam.position);    
    return viewMatrix;
}
glm::vec2 ProjectViewToScreen(const PhysicalCamera& cam, glm::vec4 v) {
   if (v.z <= 0.01f) return glm::vec2(-1.0f);    float fovFactor = 1.0f / tanf(glm::radians(cam.fov * 0.5f));
    float aspectRatio = static_cast<float>(cam.outputSurface->w) / static_cast<float>(cam.outputSurface->h);    float xProj = (v.x * fovFactor / aspectRatio) / v.z;
    float yProj = (v.y * fovFactor) / v.z;
    return glm::vec2(
        (xProj + 1.0f) * 0.5f * 960,
        (1.0f - yProj) * 0.5f * 640
    );
}
static GizmoMode currentGizmoMode = GIZMO_TRANSLATE;glm::vec2 ProjectWorldToScreen(const PhysicalCamera& cam, const glm::vec3& worldPos) {
    glm::mat4 viewMatrix = getViewMatrix(cam, worldPos);
    glm::vec4 v = viewMatrix * glm::vec4(worldPos, 1.0f);
    return ProjectViewToScreen(cam, v);
}void DrawLine2D(SDL_Surface* surface, glm::vec2 p0, glm::vec2 p1, Uint32 color) {
    int steps = static_cast<int>(glm::distance(p0, p1));
    for (int i = 0; i <= steps; i++) {
        float t = steps == 0 ? 0.0f : (float)i / steps;
        int x = static_cast<int>(glm::lerp(p0.x, p1.x, t));
        int y = static_cast<int>(glm::lerp(p0.y, p1.y, t));
        if (x >= 0 && x < surface->w && y >= 0 && y < surface->h) {
            WritePixel(surface, x, y, color);
        }
    }
}void DrawBox2D(SDL_Surface* surface, glm::vec2 center, int size, Uint32 color) {
    for (int dy = -size; dy <= size; ++dy) {
        for (int dx = -size; dx <= size; ++dx) {
            int x = static_cast<int>(center.x) + dx;
            int y = static_cast<int>(center.y) + dy;
            if (x >= 0 && x < surface->w && y >= 0 && y < surface->h) {
                WritePixel(surface, x, y, color);
            }
        }
    }
}void DrawRing2D(SDL_Surface* surface, glm::vec2 center, float radius, Uint32 color) {
    int segments = 32;
    for (int i = 0; i < segments; ++i) {
        float theta1 = (float)i / segments * 2.0f * 3.14159f;
        float theta2 = (float)(i + 1) / segments * 2.0f * 3.14159f;
        glm::vec2 p1 = center + glm::vec2(cos(theta1), sin(theta1)) * radius;
        glm::vec2 p2 = center + glm::vec2(cos(theta2), sin(theta2)) * radius;
        DrawLine2D(surface, p1, p2, color);
    }
}void RenderGizmo(PhysicalCamera& cam, const glm::vec3& center, GizmoMode mode, SDL_Surface* surface) {
    glm::vec2 origin2D = ProjectWorldToScreen(cam, center);
    if (origin2D.x < 0.0f) return;    float length = 1.0f;
    glm::vec2 x2D = ProjectWorldToScreen(cam, center + glm::vec3(length, 0, 0));
    glm::vec2 y2D = ProjectWorldToScreen(cam, center + glm::vec3(0, length, 0));
    glm::vec2 z2D = ProjectWorldToScreen(cam, center + glm::vec3(0, 0, length));    if (x2D.x >= 0) DrawLine2D(surface, origin2D, x2D, 0xFFFF0000); 
    if (y2D.x >= 0) DrawLine2D(surface, origin2D, y2D, 0xFF00FF00); 
    if (z2D.x >= 0) DrawLine2D(surface, origin2D, z2D, 0xFF0000FF);     if (mode == GIZMO_TRANSLATE) {
        if (x2D.x >= 0) DrawBox2D(surface, x2D, 4, 0xFFFF0000);
        if (y2D.x >= 0) DrawBox2D(surface, y2D, 4, 0xFF00FF00);
        if (z2D.x >= 0) DrawBox2D(surface, z2D, 4, 0xFF0000FF);
    } else if (mode == GIZMO_SCALE) {
        if (x2D.x >= 0) DrawBox2D(surface, x2D, 5, 0xFFFFFF00);
        if (y2D.x >= 0) DrawBox2D(surface, y2D, 5, 0xFFFFFF00);
        if (z2D.x >= 0) DrawBox2D(surface, z2D, 5, 0xFFFFFF00);
    } else if (mode == GIZMO_ROTATE) {
        DrawRing2D(surface, origin2D, 35.0f, 0xFFFFFFFF);
    }
}
float LerpAngle(float current, float target, float t) {
    float delta = std::fmod(target - current + 180.0f, 360.0f);
    if (delta < 0.0f)
        delta += 360.0f;
    delta -= 180.0f;
    return current + delta * glm::clamp(t, 0.0f, 1.0f);
}
glm::vec3 LerpAngles(
    const glm::vec3& current,
    const glm::vec3& target,
    float t
) {
    return glm::vec3(
        LerpAngle(current.x, target.x, t),
        LerpAngle(current.y, target.y, t),
        LerpAngle(current.z, target.z, t)
    );
}
SDL_Surface *pew;
struct Input {
    glm::vec2 motion = glm::vec2(0, 0);
    glm::vec3 rotation_move=glm::vec3(0, 0, 0);
    int jump=0;
    int equip=0;    int click=0;
    int lequip = 0;
    int lclick=0;
    int mclick = 0;
    enum InputUnit {NONE, HARDWARE, FORWARD, CPU} unit;
    InputUnit kmp = NONE;
    void run() {
        if (unit == NONE) {
        }
        if (unit == FORWARD) {
            motion.y = 1;
        }
        if (unit == CPU) {
        }
        if (unit == HARDWARE) {
            motion.x = 0;
                    motion.y = 0;
                    jump = 0;
                    equip  =0;
                    click = 0;
            mclick = 0;
            const bool  *kbd =
            SDL_GetKeyboardState(NULL);
            static int C;
            int s = SDL_GetMouseState(NULL, NULL);;
            if ((!(C & SDL_BUTTON_LMASK)) & s) {
                click = 1;
            }
            lclick = s & SDL_BUTTON_LMASK;
            mclick = s & SDL_BUTTON_MMASK;
            C = s;
            motion.x = 0;
            motion.y = 0;
            jump = 0;
            if (kbd[SDL_SCANCODE_A]) {
                motion.x -= 1;
            }
            if (kbd[SDL_SCANCODE_D]) {
                motion.x += 1;
            }
            if (kbd[SDL_SCANCODE_W]) {
                motion.y += 1;
            }
            if (kbd[SDL_SCANCODE_S]) {
                motion.y -= 1;
            }
            if (kbd[SDL_SCANCODE_SPACE]) {
                jump = 1;
            }
            if (kbd[SDL_SCANCODE_F]) {
                equip = 1;
            }
            int prl = equip;
            if (equip && lequip) equip = 0;
            lequip = prl;
        }
        if (kmp != unit) {
            
            motion.x = 0;
            motion.y = 0;
            jump = 0;
            equip  =0;
            click = 0;
            rotation_move.x = 0;
            rotation_move.y = 0;
            rotation_move.z = 0;
            lclick = 0;
            mclick = 0;
        }
        kmp = unit;
    }
};
struct FireRequests {
    glm::vec3 position;
    glm::vec3 velocity;
};struct PlayerBody {
    SDL_Surface *sprite = nullptr;
    AABB position; 
    glm::vec3 velocity{0.0f};
    glm::vec3 rotation{0.0f};        
    glm::vec3 angularVelocity{0.0f}; 
    float groundedTimer = 0.0f;
    float walkCycleTime = 0.0f;      
    float speed = 1.0f;
    float currentGroundFriction = 0.5f; 
    glm::vec3 groundVelocity{0.0f};
    Input suppliedInputs;
    float mplrad = 0.2f;
    float deadly_radius = 260.0f;
    float jumpForce = 4.5f;
    float buffness = 10.0f;
    glm::vec3 GetCenter() const {
        return (position.minP + position.maxP) * 0.5f;
    }
    glm::vec3 d = glm::vec3(0.0f, 0.0f, 0.0f);
    std::vector<PhysicalMesh> owned_mesh;
    int ID = 0;
    void Translate(const glm::vec3& delta) {
        position.minP += delta;
        position.maxP += delta;
    }
    void Scale(const glm::vec3& scaleFactors) {
        glm::vec3 center = GetCenter();
        glm::vec3 halfExtent = (position.maxP - position.minP) * 0.5f * scaleFactors;
        position.minP = center - halfExtent;
        position.maxP = center + halfExtent;
    }
    void Rotate(const glm::vec3& deltaRot) {
        rotation += deltaRot;
    }
    static glm::mat4 GetTransformMatrix(const glm::vec3& pivot, const glm::vec3& rotDegrees) {
        glm::mat4 transform = glm::translate(glm::mat4(1.0f), pivot);
        transform = glm::rotate(transform, glm::radians(rotDegrees.z), glm::vec3(0, 0, 1));
        transform = glm::rotate(transform, glm::radians(rotDegrees.y), glm::vec3(0, 1, 0));
        transform = glm::rotate(transform, glm::radians(rotDegrees.x), glm::vec3(1, 0, 0));
        return glm::translate(transform, -pivot);
    }
    void RotateMeshAroundPivot(PhysicalMesh& mesh, const glm::vec3& pivot, const glm::vec3& rotDegrees) {
        glm::mat4 transform = GetTransformMatrix(pivot, rotDegrees);
        for (auto& v : mesh.vertices) {
            v.position = glm::vec3(transform * glm::vec4(v.position, 1.0f));
        }
    }
    bool GetAABBTrianglePenetration(const AABB& box, const glm::vec3& v0, const glm::vec3& v1, const glm::vec3& v2, glm::vec3& outPushVector) {
        glm::vec3 boxCenter = (box.minP + box.maxP) * 0.5f;
        glm::vec3 e = (box.maxP - box.minP) * 0.5f;
        glm::vec3 f0 = v0 - boxCenter;
        glm::vec3 f1 = v1 - boxCenter;
        glm::vec3 f2 = v2 - boxCenter;
        glm::vec3 a0 = f1 - f0;
        glm::vec3 a1 = f2 - f1;
        glm::vec3 a2 = f0 - f2;
        float minOverlap = 1e9f;
        glm::vec3 mtvAxis(0.0f);
        auto testAxis = [&](const glm::vec3& axis) -> bool {
            float lenSq = glm::dot(axis, axis);
            if (lenSq < 1e-8f) return true;
            glm::vec3 n = axis / std::sqrt(lenSq);
            float r = e.x * std::abs(n.x) + e.y * std::abs(n.y) + e.z * std::abs(n.z);
            float p0 = glm::dot(n, f0);
            float p1 = glm::dot(n, f1);
            float p2 = glm::dot(n, f2);
            float triMin = std::min({p0, p1, p2});
            float triMax = std::max({p0, p1, p2});
            float overlap = std::min(r - triMin, triMax + r);
            if (overlap <= 0.0f) return false;
            if (overlap < minOverlap) {
                minOverlap = overlap;
                mtvAxis = (triMin + triMax < 0.0f) ? n : -n;
            }
            return true;
        };
        if (!testAxis(glm::vec3(1, 0, 0))) return false;
        if (!testAxis(glm::vec3(0, 1, 0))) return false;
        if (!testAxis(glm::vec3(0, 0, 1))) return false;
        glm::vec3 triNormal = glm::cross(a0, a1);
        if (!testAxis(triNormal)) return false;
        glm::vec3 u[3] = { glm::vec3(1,0,0), glm::vec3(0,1,0), glm::vec3(0,0,1) };
        glm::vec3 edges[3] = { a0, a1, a2 };
        for (int i = 0; i < 3; ++i) {
            for (int j = 0; j < 3; ++j) {
                if (!testAxis(glm::cross(u[i], edges[j]))) return false;
            }
        }
        outPushVector = mtvAxis * minOverlap;
        return true;
    }
    std::vector<PhysicalMesh> GenerateMesh(bool isGrounded) {
        glm::vec3 extent = position.maxP - position.minP;
        glm::vec3 center = (position.minP + position.maxP) * 0.5f;
        float unitY = extent.y / 5.0f;
        float unitX = extent.x / 4.0f;
        float unitZ = extent.z;
        float headRadius = std::min(unitX, unitZ) * 0.5f;
        float headHeight = unitY;
        glm::vec3 headCenter(center.x, position.maxP.y - (headHeight * 0.5f), center.z);
        PhysicalMesh headMesh = CreateWheel(
            headCenter, headRadius, headHeight, 
            1.0f, 1.0f, 0.1f, 0.5f, 0.8f, sprite
        );
        for (auto& v : headMesh.vertices) {
            float originalCircumferenceUV = v.UV.x;
            float originalHeightUV = v.UV.y;
            v.UV.x = originalCircumferenceUV;
            v.UV.y = originalHeightUV * 0.25f;
        }
        glm::vec3 torsoSize(unitX * 2.0f, unitY * 2.0f, unitZ);
        glm::vec3 torsoOrigin(
            center.x - (torsoSize.x * 0.5f),
            headCenter.y - (headHeight * 0.5f) - torsoSize.y,
            center.z - (torsoSize.z * 0.5f)
        );
        PhysicalMesh torsoMesh = CreateSubdividedVoxel(
            torsoOrigin, torsoSize, 
            1.0f, 1.0f, 0.1f, 0.5f, 0.8f, sprite
        );
        for (auto& v : torsoMesh.vertices) {
            v.UV.y = 0.26f + (v.UV.y * 0.23f);
            v.UV.x = 0.25f + v.UV.x * 0.5f;
        }
        glm::vec3 limbSize(unitX, unitY * 2.0f, unitZ);
        glm::vec3 leftArmOrigin = torsoOrigin - glm::vec3(limbSize.x, 0.0f, 0.0f);
        PhysicalMesh leftArmMesh = CreateSubdividedVoxel(
            leftArmOrigin, limbSize, 1.0f, 1.0f, 0.1f, 0.5f, 0.8f, sprite
        );
        glm::vec3 rightArmOrigin = torsoOrigin + glm::vec3(torsoSize.x, 0.0f, 0.0f);
        PhysicalMesh rightArmMesh = CreateSubdividedVoxel(
            rightArmOrigin, limbSize, 1.0f, 1.0f, 0.1f, 0.5f, 0.8f, sprite
        );
        glm::vec3 leftLegOrigin(torsoOrigin.x, position.minP.y, torsoOrigin.z);
        PhysicalMesh leftLegMesh = CreateSubdividedVoxel(
            leftLegOrigin, limbSize, 1.0f, 1.0f, 0.1f, 0.5f, 0.8f, sprite
        );
        glm::vec3 rightLegOrigin(torsoOrigin.x + unitX, position.minP.y, torsoOrigin.z);
        PhysicalMesh rightLegMesh = CreateSubdividedVoxel(
            rightLegOrigin, limbSize, 1.0f, 1.0f, 0.1f, 0.5f, 0.8f, sprite
        );
        auto applyArmUV = [](PhysicalMesh& arm, float O) {
            for (auto& v : arm.vertices) {
                v.UV.y = 0.26f + (v.UV.y * 0.23f);
                v.UV.x = O + (v.UV.x * 0.25f);
            }
        };
        auto applyLegUV = [](PhysicalMesh& leg, float O) {
            for (auto& v : leg.vertices) {
                v.UV.y = 0.51f + (v.UV.y * 0.48f);
                v.UV.x = O + (v.UV.x * 0.5f);
            }
        };
        applyArmUV(leftArmMesh, 0.0f);
        applyArmUV(rightArmMesh, 0.75f);
        applyLegUV(leftLegMesh, 0.0f);
        applyLegUV(rightLegMesh, 0.5f);
        glm::vec3 leftArmPivot  = leftArmOrigin + glm::vec3(limbSize.x * 0.5f, limbSize.y, limbSize.z * 0.5f);
        glm::vec3 rightArmPivot = rightArmOrigin + glm::vec3(limbSize.x * 0.5f, limbSize.y, limbSize.z * 0.5f);
        glm::vec3 leftLegPivot  = leftLegOrigin + glm::vec3(limbSize.x * 0.5f, limbSize.y, limbSize.z * 0.5f);
        glm::vec3 rightLegPivot = rightLegOrigin + glm::vec3(limbSize.x * 0.5f, limbSize.y, limbSize.z * 0.5f);
        float leftArmPitch = 0.0f;
        float rightArmPitch = 0.0f;
        float leftLegPitch = 0.0f;
        float rightLegPitch = 0.0f;
        if (!isGrounded) {
            leftArmPitch = -160.0f;
            rightArmPitch = -160.0f;
        } else {
            float swingAmplitude = 35.0f;
            float swing = std::sin(walkCycleTime / 2.0f) * swingAmplitude;
            leftArmPitch = -swing;
            rightArmPitch = swing;
            leftLegPitch = swing;
            rightLegPitch = -swing;
        }
        PlayerBody mutableThis = *this;
        mutableThis.RotateMeshAroundPivot(leftArmMesh, leftArmPivot, glm::vec3(leftArmPitch, 0.0f, 0.0f));
        mutableThis.RotateMeshAroundPivot(rightArmMesh, rightArmPivot, glm::vec3(rightArmPitch, 0.0f, 0.0f));
        mutableThis.RotateMeshAroundPivot(leftLegMesh, leftLegPivot, glm::vec3(leftLegPitch, 0.0f, 0.0f));
        mutableThis.RotateMeshAroundPivot(rightLegMesh, rightLegPivot, glm::vec3(rightLegPitch, 0.0f, 0.0f));
        glm::mat4 camRot = glm::mat4(1.0f);
        camRot = glm::rotate(camRot, glm::radians(rotation.y), glm::vec3(0, 1, 0));
        camRot = glm::rotate(camRot, glm::radians(rotation.x), glm::vec3(1, 0, 0));
        glm::vec3 holdOffset = glm::vec3(0.3f, 0.1f, 0.3f); 
        glm::vec3 targetPos = position.minP / 2.0f + position.maxP / 2.0f + glm::vec3(camRot * glm::vec4(holdOffset, 1.0f));
        for (PhysicalMesh& mesh : owned_mesh) {
            mesh.vertices = mesh.InitialVertices;
            RotateMesh(mesh, rotation); 
            TranslateMesh(mesh, targetPos);            
        }
        mutableThis.RotateMeshAroundPivot(headMesh, headCenter, glm::vec3(0, -30, 180));
        std::vector<PhysicalMesh*> allParts = {
            &headMesh, &torsoMesh, &leftArmMesh, &rightArmMesh, &leftLegMesh, &rightLegMesh
        };
        for (PhysicalMesh* part : allParts) {
            mutableThis.RotateMeshAroundPivot(*part, center, rotation);
        }
        PhysicalMesh combinedMesh;
        combinedMesh.ID = ID;
        std::vector<int> partBaseIndices;
        for (PhysicalMesh* part : allParts) {
            int baseIndex = static_cast<int>(combinedMesh.vertices.size());
            partBaseIndices.push_back(baseIndex);
            for (auto& vert : part->vertices) {
                vert.velocity = velocity;
                combinedMesh.vertices.push_back(vert);
            }
            for (auto& tri : part->triangles) {
                combinedMesh.triangles.push_back({
                    tri.v0 + baseIndex,
                    tri.v1 + baseIndex,
                    tri.v2 + baseIndex
                });
            }
            for (auto& constraint : part->constraints) {
                combinedMesh.constraints.push_back({
                    constraint.indexA + baseIndex,
                    constraint.indexB + baseIndex,
                    constraint.restLength,
                    constraint.stiffness,
                    constraint.damping,
                    constraint.lambda
                });
            }
        }
        auto addSingleBrace = [&](int partAIndex, int partBIndex, float stiffness = 1.0f, float damping = 1.0f) {
            int baseA = partBaseIndices[partAIndex];
            int countA = static_cast<int>(allParts[partAIndex]->vertices.size());
            int baseB = partBaseIndices[partBIndex];
            int countB = static_cast<int>(allParts[partBIndex]->vertices.size());
            float minDistSq = std::numeric_limits<float>::max();
            int bestA = -1;
            int bestB = -1;
            for (int i = 0; i < countA; ++i) {
                for (int j = 0; j < countB; ++j) {
                    float distSq = glm::distance(combinedMesh.vertices[baseA + i].position, 
                                                 combinedMesh.vertices[baseB + j].position) * glm::distance(combinedMesh.vertices[baseA + i].position, 
                                                 combinedMesh.vertices[baseB + j].position);
                    if (distSq < minDistSq) {
                        minDistSq = distSq;
                        bestA = baseA + i;
                        bestB = baseB + j;
                    }
                }
            }
            if (bestA != -1 && bestB != -1) {
                float dist = std::sqrt(minDistSq);
                combinedMesh.constraints.push_back({ bestA, bestB, dist, stiffness, damping, 0.0f });
            }
        };
        addSingleBrace(0, 1); 
        addSingleBrace(2, 1); 
        addSingleBrace(3, 1); 
        addSingleBrace(4, 1); 
        addSingleBrace(5, 1); 
        combinedMesh.RecalculateBounds();
        std::vector<PhysicalMesh> vmesh = {combinedMesh};
        for (PhysicalMesh& ownedMeshs : owned_mesh) {
            vmesh.push_back(ownedMeshs);
        }
        for (auto& k : vmesh) for (auto& n : k.vertices) n.velocity += eulerToPosition(rotation, 1.0f, glm::vec3(0.0f, 0.0f, 0.0f));
        return vmesh;
    }
    int firecount = 0;
    void ResolvePlayerCollision(PlayerBody& other, bool& isGrounded)
    {
        if (&other == this)
            return;

        glm::vec3 overlap = glm::min(position.maxP, other.position.maxP)
                          - glm::max(position.minP, other.position.minP);

        if (overlap.x <= 0.0f ||
            overlap.y <= 0.0f ||
            overlap.z <= 0.0f)
            return;

        int axis = 0;
        if (overlap.y < overlap.x)
            axis = 1;
        if (overlap.z < overlap[axis])
            axis = 2;

        glm::vec3 centerA = GetCenter();
        glm::vec3 centerB = other.GetCenter();

        glm::vec3 normal(0.0f);
        normal[axis] = centerA[axis] < centerB[axis] ? -1.0f : 1.0f;

        const float invMassA = 1/buffness;
        const float invMassB = 1/buffness;
        const float invMassSum = invMassA + invMassB;
        if (invMassSum <= 0.0001f)
            return;

        float penetration = overlap[axis];
        const float correctionPercent = 0.8f;
        const float correctionSlop = 0.001f;

        float correction = std::max(
            penetration - correctionSlop,
            0.0f
        ) * correctionPercent / invMassSum;

        Translate(normal * (correction * invMassA));
        other.Translate(-normal * (correction * invMassB));

        glm::vec3 relativeVelocity = velocity - other.velocity;
        float normalVelocity = glm::dot(relativeVelocity, normal);
        if (normalVelocity < 0.0f)
        {
            const float restitution = 0.0f;
            float impulseMagnitude =
                -(1.0f + restitution) * normalVelocity / invMassSum;

            glm::vec3 impulse = normal * impulseMagnitude;
            velocity += impulse * invMassA;
            other.velocity -= impulse * invMassB;
        }

        if (normal.y > 0.45f)
        {
            isGrounded = true;
            currentGroundFriction = 0.5f;
            groundVelocity = other.velocity;
        }

        float remainingVelocity = glm::dot(
            velocity - other.velocity,
            normal
        );
        if (remainingVelocity < 0.0f &&
            std::abs(remainingVelocity) < 0.05f)
        {
            glm::vec3 stopImpulse = normal * (remainingVelocity / invMassSum);
            velocity -= stopImpulse * invMassA;
            other.velocity += stopImpulse * invMassB;
        }
    }

    std::optional<std::vector<PhysicalMesh>> Update(
        float dt,
        std::vector<PhysicalMesh>& meshs,
        std::vector<PlayerBody> &bodies,
        std::vector<FireRequests>& fire,
        float speedThreshold = 15.0f
    ) {
        if (buffness == 0) buffness = 0.0001;
        if (dt <= 0.0f)
            return std::nullopt;
        if (firecount > 30)
            return GenerateMesh(0);
        firecount = 0;
        if (position.maxP.y < -99)
            return GenerateMesh(0);
        bool wasGrounded = (groundedTimer > 0.0f);
        velocity += gravity / 9.81f * dt * 15.0f;
        rotation += angularVelocity * dt;
        glm::vec3 playerCenter = GetCenter();
        glm::mat4 camRot(1.0f);
        camRot = glm::rotate(
            camRot,
            glm::radians(suppliedInputs.rotation_move.y),
            glm::vec3(0, 1, 0)
        );
        camRot = glm::rotate(
            camRot,
            glm::radians(suppliedInputs.rotation_move.x),
            glm::vec3(1, 0, 0)
        );
        glm::vec3 rayDir = glm::normalize(
            glm::vec3(camRot * glm::vec4(0, 0, 1, 0))
        );
        float kmin = FLT_MAX;
        int equipTargetIndex = -1;
        float equipTargetDistance = FLT_MAX;
        for (int i = 0; i < (int)meshs.size(); ++i) {
            PhysicalMesh& mesh = meshs[i];
            if (mesh.vertices.empty())
                continue;
            glm::vec3 meshCenter =
                (mesh.boundingBox.minP + mesh.boundingBox.maxP) * 0.5f;
            glm::vec3 toMesh = meshCenter - playerCenter;
            float t = glm::dot(toMesh, rayDir);
            glm::vec3 closestPoint =
                playerCenter + t * rayDir;
            float rayDistance =
                glm::distance(meshCenter, closestPoint);
            if ((mesh.FLAGS & BOMB) &&
                mesh.time < dt &&
                mesh.time > -dt) {
                glm::vec3 diff =
                    playerCenter - mesh.vertices[0].position;
                float distSq = glm::dot(diff, diff);
                float dist = std::sqrt(distSq);
                if (dist > 0.0001f) {
                    glm::vec3 impulse =
                        mesh.power *
                        diff / (distSq * dist) / 5.0f / buffness * 10.0f;
                    velocity += impulse;
                    if (glm::length(impulse) > 1.0f) {
                        std::vector<PhysicalMesh> meshC =
                            GenerateMesh(0);
                        for (PhysicalVertex& v : meshC[0].vertices) {
                            v.velocity += playerCenter - v.position;
                        }
                        return meshC;
                    }
                }
            }
            if (
                t > 0.0f &&
                t < 5.0f &&
                rayDistance < 1.5f &&
                suppliedInputs.lclick &&
                owned_mesh.empty()
            ) {
                float weight = 0.0f;
                for (const auto& v : mesh.vertices) {
                    weight +=
                        v.mass /
                        float(mesh.vertices.size()) *
                        pow(1.0f + glm::length(v.velocity), 4);
                }
                if (weight < buffness) {
                    kmin = std::min(kmin, t);
                }
            }
            if (
                t > -0.5f &&
                t < 2.0f &&
                rayDistance < 1.0f &&
                suppliedInputs.equip &&
                (mesh.FLAGS & EQUIPABLE)
            ) {
                if (t < equipTargetDistance) {
                    equipTargetDistance = t;
                    equipTargetIndex = i;
                }
            }
        }
        if (
            equipTargetIndex >= 0 &&
            equipTargetIndex < (int)meshs.size()
        ) {
            PhysicalMesh newItem =
                std::move(meshs[equipTargetIndex]);
            meshs.erase(meshs.begin() + equipTargetIndex);
            glm::mat4 handRotation(1.0f);
            handRotation = glm::rotate(
                handRotation,
                glm::radians(rotation.y),
                glm::vec3(0, 1, 0)
            );
            handRotation = glm::rotate(
                handRotation,
                glm::radians(rotation.x),
                glm::vec3(1, 0, 0)
            );
            glm::vec3 holdOffset(0.3f, 0.1f, 0.3f);
            glm::vec3 handPosition =
                GetCenter() +
                glm::vec3(
                    handRotation *
                    glm::vec4(holdOffset, 4.0f)
                );
            for (PhysicalMesh& oldItem : owned_mesh) {
                if (!oldItem.InitialVertices.empty()) {
                    oldItem.vertices = oldItem.InitialVertices;
                }
                oldItem.br = 1;
                RotateMesh(oldItem, rotation);
                TranslateMesh(oldItem, handPosition);
                for (PhysicalVertex& v : oldItem.vertices) {
                    v.velocity = velocity;
                    v.prevPosition = handPosition;
                }
                oldItem.RecalculateBounds();
                meshs.push_back(std::move(oldItem));
            }
            owned_mesh.clear();
            newItem.br = 0;
            if (!newItem.InitialVertices.empty()) {
                newItem.vertices = newItem.InitialVertices;
            }
            for (PhysicalVertex& v : newItem.vertices) {
                v.prevPosition = v.position;
                v.velocity = glm::vec3(0.0f);
                v.surface = nullptr;
            }
            newItem.RecalculateBounds();
            owned_mesh.push_back(std::move(newItem));
        }
        for (int i = 0; i < (int)meshs.size(); ++i) {
            PhysicalMesh& mesh = meshs[i];
            if (mesh.vertices.empty())
                continue;
            glm::vec3 meshCenter =
                (mesh.boundingBox.minP + mesh.boundingBox.maxP) * 0.5f;
            glm::vec3 toMesh = meshCenter - playerCenter;
            float t = glm::dot(toMesh, rayDir);
            if (std::abs(t - kmin) < 0.0001f) {
                glm::vec3 center(0.0f);
                for (const auto& v : mesh.vertices) {
                    center += v.position /
                        float(mesh.vertices.size());
                }
                glm::vec3 targetPos =
                    playerCenter +
                    glm::vec3(
                        camRot *
                        glm::vec4(0, 0, 2, 0)
                    );
                
                    if (suppliedInputs.mclick) {
                        for (auto& v : mesh.vertices)  {
                        v.prevPosition = v.position;
                        v.velocity = glm::normalize(center-playerCenter) * buffness / 2.0f* v.invMass + glm::vec3(0, 1 * buffness, 0) * v.invMass/2.0f;
                        }
                        continue;
                    }
                    for (auto& v : mesh.vertices) {
                    v.prevPosition = v.position;
                    v.velocity = (targetPos - center) * 3.0f;
                }
            }
        }
        for (PhysicalMesh& mesh : owned_mesh) {
            if (suppliedInputs.click && (mesh.FLAGS & GUN)) {
                glm::mat4 rotationS(1.0f);
                rotationS = glm::rotate(
                    rotationS,
                    glm::radians(rotation.x),
                    glm::vec3(1, 0, 0)
                );
                rotationS = glm::rotate(
                    rotationS,
                    glm::radians(rotation.y),
                    glm::vec3(0, 1, 0)
                );
                rotationS = glm::rotate(
                    rotationS,
                    glm::radians(rotation.z),
                    glm::vec3(0, 0, 1)
                );
                meshs.push_back(CreateSubdividedVoxel(
                    GetCenter() +
                    glm::xyz(rotationS * glm::vec4(0, 0, 1, 0)) *
                    (position.maxP - position.minP).z * 3.5f,
                    glm::vec3(0.2f, 0.2f, 0.4f),
                    0.001f,
                    1,
                    0.1f,
                    0.1f,
                    0.8f,
                    pew
                ));
                PhysicalMesh& projectile = meshs.back();
                projectile.FLAGS = BOMB | HITBOMB;
                projectile.power = 0;
                projectile.gravityScale = 0.01f;
                projectile.time = 5;
                RotateMesh(projectile, rotation);
                glm::vec3 direction =
                    glm::xyz(rotationS * glm::vec4(0, 0, 1, 0));
                for (auto& v : projectile.vertices) {
                    v.velocity += direction * 628.0f * 16.f;
                }
                projectile.RecalculateBounds();
            }
            if (suppliedInputs.lclick && (mesh.FLAGS & FLAMETHROWER)) {
                glm::mat4 rotationS(1.0f);
                rotationS = glm::rotate(
                    rotationS,
                    glm::radians(rotation.x),
                    glm::vec3(1, 0, 0)
                );
                rotationS = glm::rotate(
                    rotationS,
                    glm::radians(rotation.y),
                    glm::vec3(0, 1, 0)
                );
                rotationS = glm::rotate(
                    rotationS,
                    glm::radians(rotation.z),
                    glm::vec3(0, 0, 1)
                );
                fire.push_back(FireRequests{
                    GetCenter() +
                    glm::xyz(
                        rotationS *
                        glm::vec4(0.5f, -0.05f, 1.0f, 0.0f)
                    ) * 2.0f *
                    (position.maxP - position.minP).z * 3.5f
                });
                glm::vec3 direction =
                    glm::xyz(
                        rotationS *
                        glm::vec4(0, 0.2f, 1, 0)
                    );
                fire.back().velocity += direction * 0.1f;
            }
        }
        if (suppliedInputs.unit == Input::CPU) {
        }
        if (groundedTimer > 0.01f) {
            float dampT = dt * (1.0f - currentGroundFriction) / 0.7f * 5.0f;
            velocity.x = glm::mix(
                velocity.x,
                groundVelocity.x,
                dampT
            );
            velocity.z = glm::mix(
                velocity.z,
                groundVelocity.z,
                dampT
            );
        } else {
            float factor = pow(0.99f, dt * 60.0f);
            velocity.x *= factor;
            velocity.z *= factor;
        }
        angularVelocity = glm::mix(
            angularVelocity,
            glm::vec3(0.0f),
            dt * 25.0f
        );
        const int subSteps = 16;
        float subDt = dt / float(subSteps);
        bool isGrounded = false;
        glm::vec3 groundNormal(0, 1, 0);
        glm::vec3 activeGroundVel(0.0f);
        const float stepHeight = 0.4f;struct ContactSample {
            bool valid = false;
            size_t meshIdx = 0;
            size_t triIdx = 0;
            glm::vec3 push{0.0f};
            float length = 0.0f;
            float mass = 10.0f;
            float friction = 0.5f;
            glm::vec3 contact{0.0f};
            glm::vec3 vel{0.0f};
        };

        auto applyMeshImpulse = [&](ContactSample& sample, const glm::vec3& impulse) {
            if (sample.meshIdx >= meshs.size()) {
                return;
            }
            auto& mesh = meshs[sample.meshIdx];
            if (sample.triIdx >= mesh.triangles.size()) {
                return;
            }

            const auto& tri = mesh.triangles[sample.triIdx];
            int indices[3] = {tri.v0, tri.v1, tri.v2};
            for (int idx : indices) {
                if (idx >= 0 && idx < static_cast<int>(mesh.vertices.size())) {
                    auto& pv = mesh.vertices[idx];
                    float vMass = (pv.mass > 0.0f) ? pv.mass : sample.mass;
                    pv.velocity += impulse / vMass;
                }
            }
            sample.vel += impulse / sample.mass;
        };

        auto applyMeshTranslation = [&](const ContactSample& sample, const glm::vec3& delta) {
            if (sample.meshIdx >= meshs.size()) {
                return;
            }
            auto& mesh = meshs[sample.meshIdx];
            if (sample.triIdx >= mesh.triangles.size()) {
                return;
            }

            const auto& tri = mesh.triangles[sample.triIdx];
            int indices[3] = {tri.v0, tri.v1, tri.v2};
            for (int idx : indices) {
                if (idx >= 0 && idx < static_cast<int>(mesh.vertices.size())) {
                    if (mesh.vertices[idx].mass != 0)
                    mesh.vertices[idx].position += delta;
                }
            }
        };

        for (int step = 0; step < subSteps; ++step) {
            Translate(velocity * subDt);
            const int maxIterations = 8;

            for (int iter = 0; iter < maxIterations; ++iter) {
                ContactSample bestFloor;
                ContactSample maxWorld;

                for (size_t m = 0; m < meshs.size(); ++m) {
                    auto& mesh = meshs[m];
                    if (!mesh.br) {
                        continue;
                    }

                    for (size_t t = 0; t < mesh.triangles.size(); ++t) {
                        const auto& tri = mesh.triangles[t];
                        if (
                            tri.v0 < 0 || tri.v1 < 0 || tri.v2 < 0 ||
                            tri.v0 >= static_cast<int>(mesh.vertices.size()) ||
                            tri.v1 >= static_cast<int>(mesh.vertices.size()) ||
                            tri.v2 >= static_cast<int>(mesh.vertices.size())
                        ) {
                            continue;
                        }

                        const PhysicalVertex& pv0 = mesh.vertices[tri.v0];
                        const PhysicalVertex& pv1 = mesh.vertices[tri.v1];
                        const PhysicalVertex& pv2 = mesh.vertices[tri.v2];

                        glm::vec3 push(0.0f);
                        if (!GetAABBTrianglePenetration(position, pv0.position, pv1.position, pv2.position, push)) {
                            continue;
                        }

                        if (mesh.FLAGS & HITBOMB) {
                            mesh.FLAGS = BOMB;
                            mesh.time = 0.016f;
                        }

                        float len = glm::length(push);
                        if (len <= 1e-4f) {
                            continue;
                        }

                        float triMass = (pv0.mass + pv1.mass + pv2.mass) / 3.0f;
                        if (triMass == 0.0f) {
                            triMass = 10.0f;
                        }

                        glm::vec3 normal = push / len;
                        ContactSample sample{
                            true,
                            m,
                            t,
                            push,
                            len,
                            triMass,
                            (pv0.friction + pv1.friction + pv2.friction) / 3.0f,
                            (pv0.position + pv1.position + pv2.position) / 3.0f,
                            (pv0.velocity + pv1.velocity + pv2.velocity) / 3.0f
                        };

                        if (normal.y > 0.45f && (!bestFloor.valid || len > bestFloor.length)) {
                            bestFloor = sample;
                        }

                        if (!maxWorld.valid || len > maxWorld.length) {
                            maxWorld = sample;
                        }
                    }
                }

                if (!maxWorld.valid || maxWorld.length <= 1e-4f) {
                    break;
                }

                ContactSample active = bestFloor.valid ? bestFloor : maxWorld;
                glm::vec3 normal = active.push / active.length;
                float totalMass = buffness + active.mass;
                
                float playerShare = active.mass / totalMass;
                float meshShare = buffness / totalMass;
                Translate(active.push * playerShare);
                applyMeshTranslation(active, -active.push * meshShare);

                if (active.length > mplrad) {
                    return GenerateMesh(isGrounded);
                }
                if (normal.y > 0.45f) {
                    isGrounded = true;
                    currentGroundFriction = active.friction;
                    groundNormal = normal;
                    activeGroundVel = active.vel;
                }

                glm::vec3 relVel = velocity - active.vel;
                float closingSpeed = -glm::dot(relVel, normal);
                if (glm::length(velocity) + glm::length(active.vel) * active.mass > deadly_radius) {
                    return GenerateMesh(isGrounded);
                }

                if (closingSpeed > 0.0f) {
                    const float restitution = 0.1f; 
                    float reducedMass = (buffness * active.mass) / totalMass;
                    float j = (1.0f + restitution) * closingSpeed * reducedMass;
                    glm::vec3 impulse = normal * j;

                    velocity += impulse / buffness;
                    applyMeshImpulse(active, -impulse);

                    if (normal.y > 0.45f) {
                        activeGroundVel = active.vel;
                    }
                }
            }

            for (PlayerBody& other : bodies) {
                ResolvePlayerCollision(other, isGrounded);
            }
        }
        if (!isGrounded && wasGrounded && (velocity.y - groundVelocity.y) <= 0.0f) {
            AABB snapBox = position;
            const float snapDistance = 0.15f;
            snapBox.minP.y -= snapDistance;
            for (auto& mesh : meshs) {
                if (!mesh.br)
                    continue;
                for (const auto& tri : mesh.triangles) {
                    if (
                        tri.v0 < 0 || tri.v1 < 0 || tri.v2 < 0 ||
                        tri.v0 >= (int)mesh.vertices.size() ||
                        tri.v1 >= (int)mesh.vertices.size() ||
                        tri.v2 >= (int)mesh.vertices.size()
                    ) {
                        continue;
                    }
                    const PhysicalVertex& pv0 = mesh.vertices[tri.v0];
                    const PhysicalVertex& pv1 = mesh.vertices[tri.v1];
                    const PhysicalVertex& pv2 = mesh.vertices[tri.v2];
                    glm::vec3 snapPush(0.0f);
                    if (GetAABBTrianglePenetration(
                        snapBox,
                        pv0.position,
                        pv1.position,
                        pv2.position,
                        snapPush
                    )) {
                        glm::vec3 n = glm::normalize(snapPush);
                        if (n.y > 0.45f) {
                            glm::vec3 triVel =
                                (pv0.velocity + pv1.velocity + pv2.velocity) / 3.0f;
                            Translate(glm::vec3(
                                0.0f,
                                -snapDistance + snapPush.y,
                                0.0f
                            ));
                            isGrounded = true;
                            currentGroundFriction =
                                (pv0.friction + pv1.friction + pv2.friction) / 3.0f;
                            groundNormal = n;
                            activeGroundVel = triVel;
                            velocity.y = triVel.y;
                            break;
                        }
                    }
                }
                if (isGrounded)
                    break;
            }
        }
        if (fabs(rotation.x - 90.0f) > 4.0f && fabs(rotation.x - 90.0f) < 86.0f && groundedTimer < 0.1f) {
            rotation.x = LerpAngle(rotation.x, 90.0f, dt * 20.0f);
        }
        if (fabs(rotation.x - 270.0f) > 4.0f && fabs(rotation.x - 270.0f) < 86.0f && groundedTimer < 0.1f) {
            rotation.x = LerpAngle(rotation.x, 270.0f, dt * 20.0f);
        }
        rotation.z = LerpAngle(rotation.z, 0.0f, dt * 5.0f);
        angularVelocity.z += rotation.z * dt;
        if (isGrounded) {
            groundVelocity = activeGroundVel;
            groundedTimer += dt;
            float yawRad = glm::radians(rotation.y);
            glm::vec3 forward(
                std::sin(yawRad),
                0.0f,
                std::cos(yawRad)
            );
            glm::vec3 right(
                std::cos(yawRad),
                0.0f,
                -std::sin(yawRad)
            );
            forward = glm::normalize(
                forward - groundNormal *
                glm::dot(forward, groundNormal)
            );
            right = glm::normalize(
                right - groundNormal *
                glm::dot(right, groundNormal)
            );
            float moveSpeed = 5.0f * speed;
            glm::vec3 desiredMoveDir =
                forward * suppliedInputs.motion.y +
                right * suppliedInputs.motion.x;
            if (glm::length(desiredMoveDir) > 0.001f) {
                desiredMoveDir = glm::normalize(desiredMoveDir);
                glm::vec3 targetVel = desiredMoveDir * moveSpeed + groundVelocity;
                velocity.x = glm::mix(
                    velocity.x,
                    targetVel.x,
                    dt * 10.0f
                );
                velocity.z = glm::mix(
                    velocity.z,
                    targetVel.z,
                    dt * 10.0f
                );
                walkCycleTime += dt * 12.0f;
            } else {
                walkCycleTime = glm::mix(
                    walkCycleTime,
                    0.0f,
                    dt * 10.0f
                );
            }
            if (
                suppliedInputs.jump > 0 &&
                std::abs(rotation.x) < 31.0f &&
                std::abs(rotation.z) < 31.0f
            ) {
                velocity.y = groundVelocity.y + jumpForce * 1.05f;
                isGrounded = false;
            }
            if (
                groundedTimer >= 0.1f
            ) {
                rotation.x = LerpAngle(rotation.x, 0.0f, dt * 2.0f);
                rotation.z = LerpAngle(rotation.z, 0.0f, dt * 2.0f);
                rotation.x = fmod(rotation.x, 90.0f);
                rotation.z = fmod(rotation.z, 90.0f);
            }
        } else {
            groundedTimer = 0.0f;
            groundVelocity = glm::vec3(0.0f);
        }
        return std::nullopt;
    }
    void Draw(PhysicalCamera &state, WorldEnvironment &env, SDL_Surface *dest) {
        bool isGrounded = (groundedTimer > 0.0f);
        std::vector<PhysicalMesh> fullBodyMeshs = GenerateMesh(isGrounded);
        int i = -1;
        for (const auto& fullBodyMesh : fullBodyMeshs) {
            i++;
            if (i == 0 && suppliedInputs.unit == Input::HARDWARE) continue; 
            for (const auto& tri : fullBodyMesh.triangles) {
                RenderTriangle(
                    state, env,
                    fullBodyMesh.vertices[tri.v0],
                    fullBodyMesh.vertices[tri.v1],
                    fullBodyMesh.vertices[tri.v2],
                    0
                );
            }
        }
    }
};
enum SelectionType { SELECT_NONE, SELECT_MESH, SELECT_BODY };struct SelectedTarget {
    SelectionType type = SELECT_NONE;
    int index = -1;    void Clear() {
        type = SELECT_NONE;
        index = -1;
    }
};static SelectedTarget activeSelection;
static int activeAxis = -1; 
PhysicalMesh DuplicateMesh(const PhysicalMesh& original) {
    PhysicalMesh copy = original;
    return copy;
}PlayerBody DuplicateBody(const PlayerBody& original) {
    PlayerBody copy = original;
    return copy;
}
void PerformDuplication(std::vector<PhysicalMesh>& meshs, std::vector<PlayerBody>& body) {
    if (activeSelection.type == SELECT_MESH && activeSelection.index >= 0 && activeSelection.index < (int)meshs.size()) {
        PhysicalMesh newMesh = DuplicateMesh(meshs[activeSelection.index]);
        meshs.push_back(newMesh);
        activeSelection.index = static_cast<int>(meshs.size() - 1);
    } else if (activeSelection.type == SELECT_BODY && activeSelection.index >= 0 && activeSelection.index < (int)body.size()) {
        PlayerBody newBody = DuplicateBody(body[activeSelection.index]);
        body.push_back(newBody);
        activeSelection.index = static_cast<int>(body.size() - 1);
    }
}
void ResetMesh(std::vector<PhysicalMesh>& meshs, std::vector<PlayerBody>& body) {
    if (activeSelection.type == SELECT_MESH && activeSelection.index >= 0 && activeSelection.index < (int)meshs.size()) {
        auto& currentMesh = meshs[activeSelection.index];
        if (currentMesh.vertices.size() != currentMesh.InitialVertices.size()) return;
glm::vec3 currentCenter(0.0f);
        for (const auto& v : currentMesh.vertices) {
            currentCenter += v.position;
        }
        currentCenter /= static_cast<float>(currentMesh.vertices.size());
glm::vec3 initialCenter(0.0f);
        for (const auto& v : currentMesh.InitialVertices) {
            initialCenter += v.position;
        }
        initialCenter /= static_cast<float>(currentMesh.InitialVertices.size());
for (size_t i = 0; i < currentMesh.vertices.size(); ++i) {
            glm::vec3 localPos = currentMesh.InitialVertices[i].position - initialCenter;
            currentMesh.vertices[i].position = localPos + currentCenter;
        }
    } else if (activeSelection.type == SELECT_BODY && activeSelection.index >= 0 && activeSelection.index < (int)body.size()) {
        body[activeSelection.index].rotation = glm::vec3(0, 0, 0);
    }
}
int GetID(const std::vector<PhysicalMesh>& meshs, const std::vector<PlayerBody>& body) {
    if (activeSelection.type == SELECT_MESH && activeSelection.index >= 0 && activeSelection.index < (int)meshs.size()) {
        return meshs[activeSelection.index].ID;
    } else if (activeSelection.type == SELECT_BODY && activeSelection.index >= 0 && activeSelection.index < (int)body.size()) {
        return body[activeSelection.index].ID;
    }
    return -1;
}
#include <vector>
#include <algorithm>
#include <unordered_set>
#include <cfloat>
struct SelectedVertex {
    int meshIndex=-1;
    int vertexIndex=-1;
};
PhysicalMesh VirtualFuse(const PhysicalMesh& m1, const PhysicalMesh& m2) {
    PhysicalMesh merged = m1;
    int indexOffset = static_cast<int>(m1.vertices.size());
   for (const auto& v : m2.vertices) {
        merged.vertices.push_back(v);
    }
   for (auto tri : m2.triangles) {
        merged.triangles.push_back({
            tri.v0 + indexOffset,
            tri.v1 + indexOffset,
            tri.v2 + indexOffset
        });
    }
   for (auto c : m2.constraints) {
        c.indexA += indexOffset;
        c.indexB += indexOffset;
        merged.constraints.push_back(c);
    }
    merged.RecalculateBounds();
    merged.ID = m1.ID;
    merged.FLAGS = m1.FLAGS | m2.FLAGS;
    merged.InitialVertices = merged.vertices;
    return merged;
}
PhysicalMesh MergeMeshesWithOptimalConstraints(
    const PhysicalMesh& m1, 
    const PhysicalMesh& m2, 
    int meshIdx1, 
    int meshIdx2,
    const std::vector<SelectedVertex>& selectedVerts,
    float stiffness, 
    float damping
) {
    PhysicalMesh merged = m1;
    int indexOffset = static_cast<int>(m1.vertices.size());
   for (const auto& v : m2.vertices) {
        merged.vertices.push_back(v);
    }
   for (auto tri : m2.triangles) {
        merged.triangles.push_back({
            tri.v0 + indexOffset,
            tri.v1 + indexOffset,
            tri.v2 + indexOffset
        });
    }
   for (auto c : m2.constraints) {
        c.indexA += indexOffset;
        c.indexB += indexOffset;
        merged.constraints.push_back(c);
    }
    std::vector<int> group1; 
    std::vector<int> group2; 
    for (const auto& sv : selectedVerts) {
        if (sv.meshIndex == meshIdx1) {
            group1.push_back(sv.vertexIndex);
        } else if (sv.meshIndex == meshIdx2) {
            group2.push_back(sv.vertexIndex + indexOffset);
        }
    }
    std::unordered_set<uint64_t> uniqueEdges;
    auto addUniqueConstraint = [&](int a, int b, float s, float d) {
        if (a == b) return;
        int lo = std::min(a, b);
        int hi = std::max(a, b);
        uint64_t key = (static_cast<uint64_t>(lo) << 32) | static_cast<uint32_t>(hi);
        if (!uniqueEdges.insert(key).second) return;
        float restLen = glm::length(merged.vertices[a].position - merged.vertices[b].position);
        merged.constraints.push_back({ a, b, restLen, s, d, 0.0f });
    };
   for (int idx1 : group1) {
        int bestIdx2 = -1;
        float minDist = FLT_MAX;
        for (int idx2 : group2) {
            float dist = glm::distance(merged.vertices[idx1].position, merged.vertices[idx2].position);
            if (dist < minDist) {
                minDist = dist;
                bestIdx2 = idx2;
            }
        }
        if (bestIdx2 != -1) {
            addUniqueConstraint(idx1, bestIdx2, stiffness, damping);
        }
    }
    for (int idx2 : group2) {
        int bestIdx1 = -1;
        float minDist = FLT_MAX;
        for (int idx1 : group1) {
            float dist = glm::distance(merged.vertices[idx1].position, merged.vertices[idx2].position);
            if (dist < minDist) {
                minDist = dist;
                bestIdx1 = idx1;
            }
        }
        if (bestIdx1 != -1) {
            addUniqueConstraint(bestIdx1, idx2, stiffness, damping);
        }
    }
   for (size_t i = 0; i < group1.size(); ++i) {
        for (size_t j = i + 1; j < group1.size(); ++j) {
            addUniqueConstraint(group1[i], group1[j], stiffness, damping);
        }
    }
    for (size_t i = 0; i < group2.size(); ++i) {
        for (size_t j = i + 1; j < group2.size(); ++j) {
            addUniqueConstraint(group2[i], group2[j], stiffness, damping);
        }
    }
    merged.RecalculateBounds();
    merged.ID = m1.ID;
    merged.FLAGS = m1.FLAGS | m2.FLAGS;
    merged.InitialVertices = merged.vertices;
    return merged;
}
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
#include <limits>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtx/quaternion.hpp>
struct Fire {
    glm::vec3 position{0.0f};
    glm::vec3 velocity{0.0f};
    glm::vec3 OGpos{0.0f};
    float radius = 0.5f;
    float life = 1.0f;
    float restitution = 0.25f;
    bool active = true;
    int doubleme = 0;
    float T = SDL_randf();
    float H = SDL_randf() * 0.8f;
    Fire() = default;
    Fire(
        const glm::vec3& startPos,
        const glm::vec3& startVel = glm::vec3(0.0f, 0.8f, 0.0f),
        float startRadius = .5f,
        float startLife = 1.0f
    )
        : position(startPos),
          velocity(startVel),
          OGpos(startPos),
          radius(startRadius),
          life(startLife)
    {}
   static inline glm::vec3 ClosestPointOnTriangle(
        const glm::vec3& p,
        const glm::vec3& a,
        const glm::vec3& b,
        const glm::vec3& c,
        float& outU,
        float& outV,
        float& outW
    ) {
        const glm::vec3 ab = b - a;
        const glm::vec3 ac = c - a;
        const glm::vec3 ap = p - a;
        const float d1 = glm::dot(ab, ap);
        const float d2 = glm::dot(ac, ap);
        if (d1 <= 0.0f && d2 <= 0.0f) {
            outU = 1.0f;
            outV = 0.0f;
            outW = 0.0f;
            return a;
        }
        const glm::vec3 bp = p - b;
        const float d3 = glm::dot(ab, bp);
        const float d4 = glm::dot(ac, bp);
        if (d3 >= 0.0f && d4 <= d3) {
            outU = 0.0f;
            outV = 1.0f;
            outW = 0.0f;
            return b;
        }
        const float vc = d1 * d4 - d3 * d2;
        if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) {
            const float v = d1 / (d1 - d3);
            outU = 1.0f - v;
            outV = v;
            outW = 0.0f;
            return a + v * ab;
        }
        const glm::vec3 cp = p - c;
        const float d5 = glm::dot(ab, cp);
        const float d6 = glm::dot(ac, cp);
        if (d6 >= 0.0f && d5 <= d6) {
            outU = 0.0f;
            outV = 0.0f;
            outW = 1.0f;
            return c;
        }
        const float vb = d5 * d2 - d1 * d6;
        if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) {
            const float w = d2 / (d2 - d6);
            outU = 1.0f - w;
            outV = 0.0f;
            outW = w;
            return a + w * ac;
        }
        const float va = d3 * d6 - d5 * d4;
        if (va <= 0.0f &&
            (d4 - d3) >= 0.0f &&
            (d5 - d6) >= 0.0f)
        {
            const float w =
                (d4 - d3) / ((d4 - d3) + (d5 - d6));
            outU = 0.0f;
            outV = 1.0f - w;
            outW = w;
            return b + w * (c - b);
        }
        const float denom = 1.0f / (va + vb + vc);
        const float v = vb * denom;
        const float w = vc * denom;
        const float u = 1.0f - v - w;
        outU = u;
        outV = v;
        outW = w;
        return a + v * ab + w * ac;
    }
   static inline bool TriangleMayOverlap(
        const glm::vec3& p,
        const glm::vec3& a,
        const glm::vec3& b,
        const glm::vec3& c,
        float r
    ) {
        const glm::vec3 mn = glm::min(a, glm::min(b, c));
        const glm::vec3 mx = glm::max(a, glm::max(b, c));
        return !(
            p.x < mn.x - r || p.x > mx.x + r ||
            p.y < mn.y - r || p.y > mx.y + r ||
            p.z < mn.z - r || p.z > mx.z + r
        );
    }
void Update(
    float dt,
    std::vector<PhysicalMesh>& meshs,
    std::vector<PlayerBody>& body
) {
    if (!active || dt <= 0.0f)
        return;
    if (OGpos == glm::vec3(0.0f) &&
        position != glm::vec3(0.0f))
        OGpos = position;
    const bool isFlame = life >= 0.5f;
    velocity.y = std::min(
        isFlame ? 3.2f : 2.0f,
        velocity.y + (isFlame ? 5.2f : 2.6f) * dt
    );
    const float phase =
        life * 5.5f +
        OGpos.x * 1.3f +
        OGpos.z * 1.7f;
    velocity.x += std::sin(phase) * 0.9f * dt;
    velocity.z += std::cos(phase * 0.8f) * 0.9f * dt;
    velocity *= std::exp(-1.7f * dt);
    life -= dt;
    for (auto& p : body) {
        const glm::vec3 playerCenter = p.GetCenter();
        const glm::quat qx =
            glm::angleAxis(
                glm::radians(-p.rotation.x),
                glm::vec3(1, 0, 0)
            );
        const glm::quat qy =
            glm::angleAxis(
                glm::radians(-p.rotation.y),
                glm::vec3(0, 1, 0)
            );
        const glm::quat qz =
            glm::angleAxis(
                glm::radians(-p.rotation.z),
                glm::vec3(0, 0, 1)
            );
        const glm::quat invRot = qz * qy * qx;
        const glm::vec3 localPos =
            glm::rotate(
                invRot,
                position - playerCenter
            ) + playerCenter;
        const glm::vec3 expandedMin =
            p.position.minP - glm::vec3(radius);
        const glm::vec3 expandedMax =
            p.position.maxP + glm::vec3(radius);
        if (
            localPos.x >= expandedMin.x &&
            localPos.x <= expandedMax.x &&
            localPos.y >= expandedMin.y &&
            localPos.y <= expandedMax.y &&
            localPos.z >= expandedMin.z &&
            localPos.z <= expandedMax.z
        ) {
            ++p.firecount;
            H = 1.0f;
        }
    }
    const glm::vec3 previousPosition = position;
    const float contactDistance =
        std::max(radius * 0.1f, 0.001f);
    const float contactDistanceSq =
        contactDistance * contactDistance;
    const float broadRadius = radius + 0.15f;
    const float broadRadiusSq = broadRadius * broadRadius;
    const float maxSweepDistance =
        std::max(radius * 0.5f, 0.01f);
    const glm::vec3 particleMotion =
        velocity * dt;
    const bool needsSweep =
        glm::dot(particleMotion, particleMotion) >
        maxSweepDistance * maxSweepDistance;
    for (auto& mesh : meshs) {
        const size_t vertexCount = mesh.vertices.size();
        for (const auto& tri : mesh.triangles) {
            if (
                tri.v0 >= vertexCount ||
                tri.v1 >= vertexCount ||
                tri.v2 >= vertexCount
            )
                continue;
            PhysicalVertex& a = mesh.vertices[tri.v0];
            PhysicalVertex& b = mesh.vertices[tri.v1];
            PhysicalVertex& c = mesh.vertices[tri.v2];
            const glm::vec3& pa = a.position;
            const glm::vec3& pb = b.position;
            const glm::vec3& pc = c.position;
            if (!TriangleMayOverlap(
                position,
                pa, pb, pc,
                broadRadius
            )) {
                if (!needsSweep ||
                    !TriangleMayOverlap(
                        previousPosition,
                        pa, pb, pc,
                        broadRadius
                    ))
                    continue;
            }
            float u, v, w;
            glm::vec3 closest =
                ClosestPointOnTriangle(
                    position,
                    pa, pb, pc,
                    u, v, w
                );
            glm::vec3 delta = position - closest;
            float distSq = glm::dot(delta, delta);
            if (
                needsSweep &&
                distSq > contactDistanceSq
            ) {
                const glm::vec3 midpoint =
                    (previousPosition + position) * 0.5f;
                float mu, mv, mw;
                const glm::vec3 midpointClosest =
                    ClosestPointOnTriangle(
                        midpoint,
                        pa, pb, pc,
                        mu, mv, mw
                    );
                const glm::vec3 midpointDelta =
                    midpoint - midpointClosest;
                const float midpointDistSq =
                    glm::dot(
                        midpointDelta,
                        midpointDelta
                    );
                if (midpointDistSq < distSq) {
                    distSq = midpointDistSq;
                    delta = midpointDelta;
                    closest = midpointClosest;
                    u = mu;
                    v = mv;
                    w = mw;
                }
            }
            if (distSq > broadRadiusSq)
                continue;
            const float dist =
                std::sqrt(distSq);
            glm::vec3 normal;
            if (dist > 1e-5f) {
                normal = delta / dist;
            }
            else {
                const glm::vec3 faceNormal =
                    glm::cross(pb - pa, pc - pa);
                const float normalLengthSq =
                    glm::dot(faceNormal, faceNormal);
                if (normalLengthSq < 1e-10f)
                    continue;
                normal =
                    faceNormal *
                    glm::inversesqrt(normalLengthSq);
            }
            const glm::vec3 surfaceVelocity =
                a.velocity * u +
                b.velocity * v +
                c.velocity * w;
            glm::vec3 relativeVelocity =
                velocity - surfaceVelocity;
            const float hitFlammability =
                std::clamp(
                    u * a.flammability +
                    v * b.flammability +
                    w * c.flammability,
                    0.0f,
                    1.0f
                );
            if (distSq <= contactDistanceSq) {
                if (isFlame && hitFlammability > 0.05f) {
                    H = 1.0f;
                    const glm::vec2 hitUV =
                        u * a.UV +
                        v * b.UV +
                        w * c.UV;
                    const float uvIntensity =
                        std::clamp(
                            (hitUV.x + hitUV.y) * 0.5f,
                            0.0f,
                            2.0f
                        );
                    const float burnRate =
                        0.01f *
                        (1.0f) *
                        hitFlammability;
                    a.flammability = std::max(
                        0.0f,
                        a.flammability -
                        burnRate * u * dt
                    );
                    b.flammability = std::max(
                        0.0f,
                        b.flammability -
                        burnRate * v * dt
                    );
                    c.flammability = std::max(
                        0.0f,
                        c.flammability -
                        burnRate * w * dt
                    );
                    for (DistanceConstraint& d : mesh.constraints) {
                        const bool aInTri =
                            d.indexA == tri.v0 ||
                            d.indexA == tri.v1 ||
                            d.indexA == tri.v2;
                        const bool bInTri =
                            d.indexB == tri.v0 ||
                            d.indexB == tri.v1 ||
                            d.indexB == tri.v2;
                        if (aInTri && bInTri) {
                            const float hitMass =
                                std::max(
                                    0.0f,
                                    u * a.invMass +
                                    v * b.invMass +
                                    w * c.invMass
                                );
                            d.restLength = glm::mix(
                                d.restLength,
                                0.0f,
                                std::clamp(
                                    dt * 0.01f *
                                    hitFlammability *
                                    hitMass,
                                    0.0f,
                                    0.5f
                                )
                            );
                            d.damping += dt * hitFlammability * 0.001;
                            d.damping = glm::clamp(d.damping, 0.f, 1.f);
                            d.stiffness = glm::mix(d.stiffness, 0.0f, 
                                std::clamp(
                                    dt * 0.01f *
                                    hitFlammability *
                                    hitMass,
                                    0.0f,
                                    0.5f
                                ));
                            
                        }
                    }
                }
                position += normal * 1.0f *
                    (contactDistance - dist);
                OGpos = position;
                position += normal * 1.0f *
                    (contactDistance - dist);
                const float normalVelocity =
                    glm::dot(relativeVelocity, normal);
                if (normalVelocity < 0.0f)
                    relativeVelocity -= normal * normalVelocity;
                const float friction =
                    std::clamp(
                        dt * 1.5f *
                        (0.3f + hitFlammability),
                        0.0f,
                        0.12f
                    );
                relativeVelocity *= 1.0f - friction;
                velocity =
                    surfaceVelocity + relativeVelocity;
            }
        }
    }
    position += velocity * dt;
    if (position.y < -100.0f || life < 0.0f)
        active = false;
    if (life < T && doubleme == 0 && H > 0.5f)
        doubleme = 1;
}
   static void DrawBatch(
        PhysicalCamera& cam,
        const std::vector<Fire>& fires,
        WorldEnvironment& env
    ) {
        SDL_Surface* surface = cam.outputSurface;
        if (
            !surface ||
            !surface->pixels ||
            !cam.depthBuffer ||
            fires.empty()
        ) {
            return;
        }
        const int w = surface->w;
        const int h = surface->h;
        if (w <= 0 || h <= 0)
            return;
        const SDL_PixelFormatDetails* fmt =
            SDL_GetPixelFormatDetails(surface->format);
        SDL_Palette* palette =
            SDL_GetSurfacePalette(surface);
        if (!fmt)
            return;
        const bool direct32 =
            fmt->bytes_per_pixel == 4 &&
            (surface->pitch & 3) == 0 &&
            palette == nullptr;
        const int stride32 = surface->pitch / 4;
        Uint32* pixels32 = direct32
            ? static_cast<Uint32*>(surface->pixels)
            : nullptr;
        const Uint32 alphaMask =
            direct32 && fmt->Amask
            ? (0xFFu << fmt->Ashift)
            : 0u;
static const std::array<uint8_t, 256> falloffLut = [] {
            std::array<uint8_t, 256> lut{};
            for (int i = 0; i < 256; ++i) {
                const float c = static_cast<float>(i) / 255.0f;
                lut[i] = static_cast<uint8_t>(c * c * 255.0f);
            }
            return lut;
        }();
        constexpr float kMaxScreenRadius = 48.0f;
        constexpr float kNeighborRadiusScale = 2.4f;
        constexpr int kMaxNeighborsPerParticle = 16;
        struct ProjectedFire {
            const Fire* ptr;
            glm::vec2 screenPt;
            float depth;
            float lifeFactor;
            float baseRadius;
            float clusterBoost;
            bool isSmoke;
        };
        std::vector<ProjectedFire> projected;
        projected.reserve(fires.size());
        float maxReach = 0.0f;
for (const Fire& f : fires) {
            if (!f.active)
                continue;
            const glm::vec4 viewPos =
                getViewMatrix(cam, f.position) *
                glm::vec4(f.position, 1.0f);
            if (viewPos.z <= 0.05f)
                continue;
            const glm::vec2 screenPt =
                ProjectWorldToScreen(cam, f.position);
            const float lifeFactor =
                std::clamp(f.life, 0.0f, 1.0f);
            const bool isSmoke = f.life < 0.5f;
            const float rawRadius =
                (f.radius *
                (0.35f + 0.65f * lifeFactor) *
                320.0f) / viewPos.z;
            const float baseRadius =
                std::clamp(rawRadius, 2.5f, kMaxScreenRadius);
            if (
                screenPt.x < -baseRadius * 2.0f ||
                screenPt.x >= w + baseRadius * 2.0f ||
                screenPt.y < -baseRadius * 2.0f ||
                screenPt.y >= h + baseRadius * 2.0f
            ) {
                continue;
            }
            if (!isSmoke) {
                maxReach = std::max(
                    maxReach,
                    baseRadius * kNeighborRadiusScale
                );
            }
            projected.push_back({
                &f,
                screenPt,
                viewPos.z,
                lifeFactor,
                baseRadius,
                0.0f,
                isSmoke
            });
        }
const size_t n = projected.size();
        if (n > 1 && maxReach > 0.0f) {
            std::vector<size_t> order(n);
            for (size_t i = 0; i < n; ++i)
                order[i] = i;
            std::sort(
                order.begin(),
                order.end(),
                [&](size_t a, size_t b) {
                    return projected[a].screenPt.x <
                           projected[b].screenPt.x;
                }
            );
            size_t left = 0;
            for (size_t iPos = 0; iPos < n; ++iPos) {
                const size_t i = order[iPos];
                ProjectedFire& pfI = projected[i];
                if (pfI.isSmoke)
                    continue;
                const float xI = pfI.screenPt.x;
                const float yI = pfI.screenPt.y;
                const float reach =
                    pfI.baseRadius * kNeighborRadiusScale;
                const float reachSq = reach * reach;
                while (
                    left < n &&
                    projected[order[left]].screenPt.x <
                    xI - maxReach
                ) {
                    ++left;
                }
                float neighborWeight = 0.0f;
                int checked = 0;
                for (size_t jPos = left; jPos < n; ++jPos) {
                    const size_t j = order[jPos];
                    const ProjectedFire& pfJ = projected[j];
                    const float dx = pfJ.screenPt.x - xI;
                    if (dx > maxReach)
                        break;
                    if (i == j || pfJ.isSmoke)
                        continue;
                    const float dy = pfJ.screenPt.y - yI;
                    const float dSq = dx * dx + dy * dy;
                    if (dSq < reachSq) {
                        const float proximity =
                            1.0f - dSq / reachSq;
                        neighborWeight +=
                            proximity *
                            (0.5f + 0.5f * pfJ.lifeFactor);
                        if (++checked >= kMaxNeighborsPerParticle)
                            break;
                    }
                }
                pfI.clusterBoost = std::clamp(
                    neighborWeight / 3.5f,
                    0.0f,
                    1.0f
                );
            }
        }
for (const ProjectedFire& pf : projected) {
            const Fire& f = *pf.ptr;
            const int cx = static_cast<int>(pf.screenPt.x);
            const int cy = static_cast<int>(pf.screenPt.y);
            const float screenRadius = pf.isSmoke
                ? pf.baseRadius
                : std::max(
                    2.5f,
                    pf.baseRadius *
                    (0.68f + 0.42f * pf.clusterBoost)
                );
            const float heightScale = pf.isSmoke
                ? 1.0f
                : (1.15f + 0.35f * pf.clusterBoost);
            const float topTaper = pf.isSmoke
                ? 0.0f
                : (0.45f - 0.15f * pf.clusterBoost);
            const int intRadiusX = static_cast<int>(
                std::ceil(screenRadius * (1.0f + topTaper))
            );
            const int intRadiusY = static_cast<int>(
                std::ceil(screenRadius * heightScale)
            );
            const int minX = std::max(0, cx - intRadiusX);
            const int maxX = std::min(w - 1, cx + intRadiusX);
            const int minY = std::max(0, cy - intRadiusY);
            const int maxY = std::min(h - 1, cy + intRadiusY);
            if (minX > maxX || minY > maxY)
                continue;
            const uint32_t seed =
                static_cast<uint32_t>(f.position.x * 73856093.0f) ^
                static_cast<uint32_t>(f.position.y * 19349663.0f) ^
                static_cast<uint32_t>(f.position.z * 83492791.0f);
            const float jitterAngle = pf.isSmoke
                ? 0.0f
                : ((((seed & 1023u) / 1023.0f) - 0.5f) * 0.35f);
            const float wavePhase =
                static_cast<float>((seed >> 10) & 255u) * 0.0245f;
            if (!pf.isSmoke) {
                int sampleWhiteCount = 0;
                int totalSamples = 0;
                const int sampleOffsets[5][2] = {
                    {0, 0},
                    {intRadiusX / 2, 0},
                    {-intRadiusX / 2, 0},
                    {0, intRadiusY / 2},
                    {0, -intRadiusY / 2}
                };
                for (const auto& off : sampleOffsets) {
                    const int spx = cx + off[0];
                    const int spy = cy + off[1];
                    if (
                        spx < minX || spx > maxX ||
                        spy < minY || spy > maxY
                    ) {
                        continue;
                    }
                    uint8_t r, g, b, a;
                    if (direct32) {
                        const Uint32 pxl =
                            pixels32[spy * stride32 + spx];
                        r = static_cast<uint8_t>(
                            (pxl & fmt->Rmask) >> fmt->Rshift);
                        g = static_cast<uint8_t>(
                            (pxl & fmt->Gmask) >> fmt->Gshift);
                        b = static_cast<uint8_t>(
                            (pxl & fmt->Bmask) >> fmt->Bshift);
                    }
                    else {
                        const Uint32 pxl =
                            ReadPixel(surface, spx, spy);
                        SDL_GetRGBA(
                            pxl, fmt, palette,
                            &r, &g, &b, &a
                        );
                    }
                    if (r >= 250 && g >= 245 && b >= 235)
                        ++sampleWhiteCount;
                    ++totalSamples;
                }
                if (
                    totalSamples > 0 &&
                    static_cast<float>(sampleWhiteCount) /
                    totalSamples > 0.60f
                ) {
                    continue;
                }
            }
            const float invRy =
                1.0f / std::max(1.0f, screenRadius * heightScale);
            const float invIntRadiusY =
                1.0f / std::max(1, intRadiusY);
            const uint32_t smokeAlphaScale256 = pf.isSmoke
                ? static_cast<uint32_t>(
                    std::clamp(f.life / 0.5f, 0.0f, 1.0f) * 16.0f
                )
                : 0u;
            constexpr uint32_t kMaxSmokeAlpha256 = 18u;
            const uint32_t fireAlphaScale256 = pf.isSmoke
                ? 0u
                : static_cast<uint32_t>(
                    (0.72f + 0.28f * pf.clusterBoost) * 36.0f
                );
            const uint32_t maxFireAlpha256 =
                static_cast<uint32_t>(
                    (0.72f + 0.28f * pf.clusterBoost) * 46.0f
                );
            const float heatBase =
                0.60f + 0.40f * pf.lifeFactor;
            for (int py = minY; py <= maxY; ++py) {
                const int dy = py - cy;
                const float yNorm =
                    static_cast<float>(dy) * invIntRadiusY;
                const float topFactor = topTaper > 0.0f
                    ? std::clamp(-yNorm, 0.0f, 1.0f)
                    : 0.0f;
                const float rx = std::max(
                    1.0f,
                    screenRadius * (1.0f - topTaper * topFactor)
                );
                const float invRx = 1.0f / rx;
                const float sway = jitterAngle * topFactor * rx * 0.5f;
                const float ny = static_cast<float>(dy) * invRy;
                const float nySq = ny * ny;
                const float rowWave = ny * 1.3f + wavePhase;
                const int rowOffset = py * w;
                const int pixelRowOffset = py * stride32;
                for (int px = minX; px <= maxX; ++px) {
                    const int idx = rowOffset + px;
                    if (pf.depth >= cam.depthBuffer[idx])
                        continue;
                    const float nx =
                        (static_cast<float>(px - cx) + sway) * invRx;
                    float distSq = nx * nx + nySq;
                    if (distSq > 1.25f)
                        continue;
                    if (!pf.isSmoke) {
                        float u = nx * 1.5f + rowWave;
                        u -= static_cast<float>(static_cast<int>(u));
                        if (u < 0.0f)
                            u += 1.0f;
                        const float s = u < 0.5f
                            ? (4.0f * u - 1.0f)
                            : (3.0f - 4.0f * u);
                        distSq *= 1.0f + 0.14f * s;
                    }
                    if (distSq > 1.0f)
                        continue;
                    int lutIdx = static_cast<int>(
                        (1.0f - distSq) * 255.0f
                    );
                    lutIdx = std::clamp(lutIdx, 0, 255);
                    const uint32_t f256 = falloffLut[lutIdx];
                    if (pf.isSmoke) {
                        uint32_t a256 =
                            (f256 * smokeAlphaScale256) >> 8;
                        if (a256 > kMaxSmokeAlpha256)
                            a256 = kMaxSmokeAlpha256;
                        if (a256 == 0)
                            continue;
                        uint8_t dstR, dstG, dstB, dstA;
                        Uint32* dstPtr = direct32
                            ? &pixels32[pixelRowOffset + px]
                            : nullptr;
                        if (direct32) {
                            const Uint32 dstPixel = *dstPtr;
                            dstR = static_cast<uint8_t>(
                                (dstPixel & fmt->Rmask) >> fmt->Rshift);
                            dstG = static_cast<uint8_t>(
                                (dstPixel & fmt->Gmask) >> fmt->Gshift);
                            dstB = static_cast<uint8_t>(
                                (dstPixel & fmt->Bmask) >> fmt->Bshift);
                        }
                        else {
                            const Uint32 dstPixel =
                                ReadPixel(surface, px, py);
                            SDL_GetRGBA(
                                dstPixel, fmt, palette,
                                &dstR, &dstG, &dstB, &dstA
                            );
                        }
                        const uint32_t invA256 = 256u - a256;
                        const uint32_t smokeTone =
                            95u + ((35u * f256) >> 8);
                        const uint8_t finalR =
                            static_cast<uint8_t>(
                                (dstR * invA256 +
                                 smokeTone * a256) >> 8
                            );
                        const uint8_t finalG =
                            static_cast<uint8_t>(
                                (dstG * invA256 +
                                 smokeTone * a256) >> 8
                            );
                        const uint8_t finalB =
                            static_cast<uint8_t>(
                                (dstB * invA256 +
                                 smokeTone * a256) >> 8
                            );
                        if (direct32) {
                            *dstPtr =
                                ((static_cast<Uint32>(finalR) <<
                                  fmt->Rshift) & fmt->Rmask) |
                                ((static_cast<Uint32>(finalG) <<
                                  fmt->Gshift) & fmt->Gmask) |
                                ((static_cast<Uint32>(finalB) <<
                                  fmt->Bshift) & fmt->Bmask) |
                                alphaMask;
                        }
                        else {
                            WritePixel(
                                surface, px, py,
                                SDL_MapRGBA(
                                    fmt, palette,
                                    finalR, finalG, finalB, 255
                                )
                            );
                        }
                    }
                    else {
                        uint32_t a256 =
                            (f256 * fireAlphaScale256) >> 8;
                        if (a256 > maxFireAlpha256)
                            a256 = maxFireAlpha256;
                        if (a256 == 0)
                            continue;
                        uint8_t dstR, dstG, dstB, dstA;
                        Uint32* dstPtr = direct32
                            ? &pixels32[pixelRowOffset + px]
                            : nullptr;
                        if (direct32) {
                            const Uint32 dstPixel = *dstPtr;
                            dstR = static_cast<uint8_t>(
                                (dstPixel & fmt->Rmask) >> fmt->Rshift);
                            dstG = static_cast<uint8_t>(
                                (dstPixel & fmt->Gmask) >> fmt->Gshift);
                            dstB = static_cast<uint8_t>(
                                (dstPixel & fmt->Bmask) >> fmt->Bshift);
                        }
                        else {
                            const Uint32 dstPixel =
                                ReadPixel(surface, px, py);
                            SDL_GetRGBA(
                                dstPixel, fmt, palette,
                                &dstR, &dstG, &dstB, &dstA
                            );
                        }
                        if (dstR >= 250 && dstG >= 245 && dstB >= 235)
                            continue;
                        const float falloffNorm =
                            static_cast<float>(f256) / 255.0f;
                        const float heat = falloffNorm * heatBase;
                        const float heat2 = heat * heat;
                        const float heat4 = heat2 * heat2;
                        const uint32_t srcR =
                            230u + ((25u * f256) >> 8);
                        const uint32_t srcG =
                            30u + static_cast<uint32_t>(165.0f * heat2);
                        const uint32_t srcB =
                            4u + static_cast<uint32_t>(85.0f * heat4);
                        uint32_t rOut =
                            dstR + ((srcR * a256) >> 8);
                        uint32_t gOut =
                            dstG + ((srcG * a256) >> 8);
                        uint32_t bOut =
                            dstB + ((srcB * a256) >> 8);
                        rOut = std::min(rOut, 255u);
                        gOut = std::min(gOut, 255u);
                        bOut = std::min(bOut, 255u);
                        if (direct32) {
                            *dstPtr =
                                ((rOut << fmt->Rshift) & fmt->Rmask) |
                                ((gOut << fmt->Gshift) & fmt->Gmask) |
                                ((bOut << fmt->Bshift) & fmt->Bmask) |
                                alphaMask;
                        }
                        else {
                            WritePixel(
                                surface, px, py,
                                SDL_MapRGBA(
                                    fmt,
                                    palette,
                                    static_cast<uint8_t>(rOut),
                                    static_cast<uint8_t>(gOut),
                                    static_cast<uint8_t>(bOut),
                                    255
                                )
                            );
                        }
                    }
                }
            }
        }
    }
   void Draw(
        PhysicalCamera& cam,
        WorldEnvironment& env
    ) const {
        if (!active)
            return;
        DrawSingle(cam, *this, env);
    }
    static void DrawSingle(
        PhysicalCamera& cam,
        const Fire& fire,
        WorldEnvironment& env
    ) {
std::vector<Fire> single;
        single.reserve(1);
        single.push_back(fire);
        DrawBatch(cam, single, env);
    }
};
