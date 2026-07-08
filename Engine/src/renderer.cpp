#include "renderer.h"
#include "gl_core.h"
#include <cstdio>

void LineBatch::circle(Vec3 center, Vec3 u, Vec3 v, float radius, int segments, Vec3 color) {
    Vec3 prev = center + u * radius;
    for (int i = 1; i <= segments; ++i) {
        float a = (float)i / segments * 2.0f * PI_F;
        Vec3 p = center + (u * std::cos(a) + v * std::sin(a)) * radius;
        line(prev, p, color);
        prev = p;
    }
}

void perpBasis(Vec3 axis, Vec3& u, Vec3& v) {
    Vec3 ref = std::fabs(axis.z) < 0.9f ? Vec3{0, 0, 1} : Vec3{1, 0, 0};
    u = normalize(cross(axis, ref));
    v = cross(axis, u);
}

void LineBatch::tube(Vec3 base, Vec3 axis, float radius, float len, int segments, int longs, Vec3 color) {
    Vec3 u, v;
    perpBasis(axis, u, v);
    Vec3 top = base + axis * len;
    circle(base, u, v, radius, segments, color);
    circle(top, u, v, radius, segments, color);
    for (int i = 0; i < longs; ++i) {
        float a = (float)i / longs * 2.0f * PI_F;
        Vec3 off = (u * std::cos(a) + v * std::sin(a)) * radius;
        line(base + off, top + off, color);
    }
}

void LineBatch::box(Vec3 c, Vec3 h, Vec3 color) {
    Vec3 p[8];
    for (int i = 0; i < 8; ++i)
        p[i] = {c.x + (i & 1 ? h.x : -h.x), c.y + (i & 2 ? h.y : -h.y), c.z + (i & 4 ? h.z : -h.z)};
    int e[12][2] = {{0,1},{2,3},{4,5},{6,7},{0,2},{1,3},{4,6},{5,7},{0,4},{1,5},{2,6},{3,7}};
    for (auto& ed : e) line(p[ed[0]], p[ed[1]], color);
}

void LineBatch::polyline(const std::vector<Vec3>& pts, Vec3 color) {
    for (size_t i = 1; i < pts.size(); ++i) line(pts[i - 1], pts[i], color);
}

namespace {

const char* VS_SRC = R"(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aColor;
uniform mat4 uMVP;
out vec3 vColor;
void main() {
    vColor = aColor;
    gl_Position = uMVP * vec4(aPos, 1.0);
}
)";

const char* FS_SRC = R"(#version 330 core
in vec3 vColor;
out vec4 fragColor;
void main() {
    fragColor = vec4(vColor, 1.0);
}
)";

GLuint compile(GLenum type, const char* src) {
    GLuint sh = glCreateShader(type);
    glShaderSource(sh, 1, &src, nullptr);
    glCompileShader(sh);
    GLint ok = 0;
    glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(sh, sizeof(log), nullptr, log);
        std::fprintf(stderr, "shader compile error: %s\n", log);
        glDeleteShader(sh);
        return 0;
    }
    return sh;
}

} // namespace

bool LineRenderer::init() {
    GLuint vs = compile(GL_VERTEX_SHADER, VS_SRC);
    GLuint fs = compile(GL_FRAGMENT_SHADER, FS_SRC);
    if (!vs || !fs) return false;

    program_ = glCreateProgram();
    glAttachShader(program_, vs);
    glAttachShader(program_, fs);
    glLinkProgram(program_);
    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint ok = 0;
    glGetProgramiv(program_, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetProgramInfoLog(program_, sizeof(log), nullptr, log);
        std::fprintf(stderr, "program link error: %s\n", log);
        return false;
    }
    mvpLoc_ = glGetUniformLocation(program_, "uMVP");

    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(LineVertex), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(LineVertex), (void*)offsetof(LineVertex, color));
    glBindVertexArray(0);
    return true;
}

void LineRenderer::shutdown() {
    if (vbo_) glDeleteBuffers(1, &vbo_);
    if (vao_) glDeleteVertexArrays(1, &vao_);
    if (program_) glDeleteProgram(program_);
    vbo_ = vao_ = program_ = 0;
}

void LineRenderer::draw(const LineBatch& batch, const Mat4& viewProj) {
    const auto& verts = batch.vertices();
    if (verts.empty()) return;

    glUseProgram(program_);
    glUniformMatrix4fv(mvpLoc_, 1, GL_FALSE, viewProj.m);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(verts.size() * sizeof(LineVertex)),
                 verts.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_LINES, 0, (GLsizei)verts.size());
    glBindVertexArray(0);
}

Vec3 OrbitCamera::eye() const {
    float cp = std::cos(pitchRad), sp = std::sin(pitchRad);
    float cy = std::cos(yawRad), sy = std::sin(yawRad);
    return target + Vec3{cp * sy, sp, cp * cy} * distance;
}

Mat4 OrbitCamera::viewProj(float aspect) const {
    Mat4 proj = Mat4::perspective(degToRad(45.0f), aspect, 0.01f, 50.0f);
    Mat4 view = Mat4::lookAt(eye(), target, {0, 1, 0});
    return proj * view;
}
