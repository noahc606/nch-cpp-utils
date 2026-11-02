#pragma once
#include <glm/glm.hpp>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>
#include "nch/math-utils/vec3.h"
#include "nch/math-utils/vec4.h"
#include "nch/opengl-utils/atlas.h"
#include "nch/opengl-utils/camera3d.h"
#include "nch/opengl-utils/geo.h"
#include "nch/opengl-utils/shader.h"

namespace nch { class Mesh {
public:
    struct FrustumCache {
        nch::Vec3i64 meshChkPos = {0};
        nch::Vec3f meshSubPos = {0};
        nch::Vec3f meshScale = {1.0f, 1.0f, 1.0f};
        nch::Vec3i64 camRegPos = {0};
        nch::Vec3f camSubPos = {0};
        nch::Vec3f camRot = {0};
        nch::Vec3f camPerspOffset = {0};
        float camPerspDir = 1.0f;
        bool lastResult = false;
        bool valid = false;
    };

    struct MPoly {
        MPoly(const Poly& poly) {
            verts.reserve(poly.getNumVerts());
            for(int i = 0; i<poly.getNumVerts(); i++) {
                verts.push_back(poly.v(i));
            }
        }
        std::vector<Vertex> verts;

        bool operator==(const MPoly& other) const {
            if(verts.size() != other.verts.size()) return false;
            for(size_t i = 0; i<verts.size(); i++) {
                Vec3f dp = (verts[i].pos-other.verts[i].pos).abs();
                if(dp.x>=0.0001f || dp.y>=0.0001f || dp.z>=0.0001f) return false;
                Vec3f dn = (verts[i].normal-other.verts[i].normal).abs();
                if(dn.x>=0.0001f || dn.y>=0.0001f || dn.z>=0.0001f) return false;
            }
            return true;
        }
    };

    /**
     * @brief A run of draws sharing a shader, a camera and a set of atlases: beginRun once, drawInRun per mesh, endRun
     * once. draw() sets all of that up again for every mesh, which is most of what a mesh costs when there are
     * thousands of them. Only for meshes with no scale or rotation (the run's model matrix is identity) and no
     * skybox. Nothing else may change the bound program, atlases or VAO until endRun.
     */
    struct DrawRun {
        nch::Camera3D::DrawBase camBase;
        nch::Vec3i64 camRegPos = {0};
        std::vector<Atlas*> atlases;
    };

    Mesh();
    Mesh(const std::vector<Atlas*>& atlases);
    Mesh(Mesh&& other) noexcept;
    ~Mesh();

    void draw(nch::Shader* shader, nch::Camera3D* cam) const;
    //'atlasSource' only lends the run its atlases, so any mesh that will be in the run does.
    static DrawRun beginRun(nch::Shader* shader, nch::Camera3D* cam, const Mesh& atlasSource);
    void drawInRun(const DrawRun& run) const;
    //Leaves GL as a draw() would have.
    static void endRun(const DrawRun& run);
    int getInternalVerticesSize();
    int getInternalIndicesSize();
    bool isBuilt();
    bool isChunkInFrustum(Camera3D* cam);
    bool isChunkInFrustum(Camera3D* cam, const std::vector<Vec4f>& cullingPlanes);
    Vec3f getGeometricCenter();
    std::vector<Poly> getPolysAt(Vec3i key);
    Vec3i64 getChunkPos() const;
    //Sub-chunk offset of the mesh origin. draw() renders a model-local vertex 'p' at world position
    //(getChunkPos()*32 + getSubPos() + p), so anything reconstructing that world position outside of
    //draw() (e.g. a light-space matrix) needs both halves.
    Vec3f getSubPos() const;

    void applyUpdates();
    void addPoly(const Vec3i& key, const Poly& poly);
    void addPoly(const Poly& poly);
    void remove(const Vec3i& key);
    void remove(const std::vector<Vec3i>& keys);
    void reset();

    void setAtlases(const std::vector<Atlas*>& atlases);
    void setPos(Vec3i64 chkPos, Vec3f subPos);
    void setPos(Vec3d approxPos);
    void setPos(Vec3f approxPos);
    void setScale(Vec3f scale);
    void setScale(float uniformScale);
    void setRotation(Vec3f rotation);
    void setCenterOfRotation(Vec3f center);
    void setCenterOfRotation();
    void setSkybox(bool skybox);

private:
    void setup();
    void cleanup();
    void bindAtlases(nch::Shader* shader) const;
    static void unbindAtlases(const std::vector<Atlas*>& atlases);

    bool built = false;
    GLuint glVAO, glVBO, glEBO;
    GLsizei drawnIndexCount = 0;
    nch::Vec3i64 chkPos = {0};
    nch::Vec3f subPos = {0};
    nch::Vec3f scale = {1.0f, 1.0f, 1.0f};
    nch::Vec3f rotation = {0.0f, 0.0f, 0.0f};
    nch::Vec3f centerOfRotation = {0.0f, 0.0f, 0.0f};
    bool skybox = false;

    std::multimap<std::tuple<int, int, int>, MPoly> polyMap;
    std::multimap<std::tuple<int, int, int>, std::vector<GLuint>> indicesMap;
    std::vector<Vertex> vertices;
    std::vector<GLuint> indices;
    std::vector<Atlas*> atlases;
    FrustumCache frustumCache;
}; }
