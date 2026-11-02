#pragma once
#include <GL/glew.h>
#include <nch/math-utils/vec3.h>
#include <set>
#include <string>
#include <unordered_map>

namespace nch { class Shader {
public:
    Shader(std::string vertexCode, std::string fragmentCode);
    ~Shader();
    static Shader* readFromFiles(std::string vertexFilePath, std::string fragmentFilePath);
    static Shader* readFromAssetPath(std::string assetPath);
    static Shader* createDefault2D_TexOrSolid();
    static Shader* createDefault2D_Tex();
    static Shader* createDefault3D();
    
    GLuint getID() const;
    GLint getUniformLoc(const std::string& name) const;
    std::set<std::string> getUniformList() const;
    std::string getUniformCamMatrix() const;
    std::string getUniformCamPos() const;

    void setModelMatrix(nch::Vec3f scale, nch::Vec3f rotation, nch::Vec3f centerOfRotation);
    void setModelMatrix(nch::Vec3f scale);
    void resetModelMatrix();
    void useProgram();
    void deleteProgram();
private:
    void compileErrors(GLuint shader, std::string type);

    GLuint id;
    std::set<std::string> uniformList;
    std::string uniformCamMatrix = "";
    std::string uniformCamPos = "";
    //A location never changes once the program is linked, and asking the driver is a string search every time.
    mutable std::unordered_map<std::string, GLint> uniformLocs;
}; }