// Wireframe line renderer: batch up colored 3D line segments each frame,
// then draw them all with one GL_LINES call.
#pragma once
#include "mathlib.h"
#include <vector>

struct LineVertex {
    Vec3 pos;
    Vec3 color;
};

class LineBatch {
public:
    void clear() { verts_.clear(); clearTransform(); }

    // All points added while a transform is set are mapped through it — used to
    // place a sub-assembly (e.g. the engine model) inside a larger scene.
    void setTransform(Vec3 bx, Vec3 by, Vec3 bz, Vec3 origin) {
        xform_ = true; bx_ = bx; by_ = by; bz_ = bz; o_ = origin;
    }
    void clearTransform() { xform_ = false; }
    Vec3 applyTransform(Vec3 p) const {
        return xform_ ? bx_ * p.x + by_ * p.y + bz_ * p.z + o_ : p;
    }

    void line(Vec3 a, Vec3 b, Vec3 color) {
        verts_.push_back({applyTransform(a), color});
        verts_.push_back({applyTransform(b), color});
    }

    // Circle around `center` in the plane spanned by unit vectors u, v.
    void circle(Vec3 center, Vec3 u, Vec3 v, float radius, int segments, Vec3 color);

    // Open-ended tube: two end rings plus longitudinal lines. `axis` must be unit length.
    void tube(Vec3 base, Vec3 axis, float radius, float len, int segments, int longs, Vec3 color);

    // Axis-aligned box outline.
    void box(Vec3 center, Vec3 halfExtents, Vec3 color);

    void polyline(const std::vector<Vec3>& pts, Vec3 color);

    const std::vector<LineVertex>& vertices() const { return verts_; }

private:
    std::vector<LineVertex> verts_;
    bool xform_ = false;
    Vec3 bx_{1, 0, 0}, by_{0, 1, 0}, bz_{0, 0, 1}, o_{0, 0, 0};
};

// Builds an orthonormal basis (u, v) perpendicular to unit vector `axis`.
void perpBasis(Vec3 axis, Vec3& u, Vec3& v);

class LineRenderer {
public:
    bool init();       // requires a current GL context with gl_core loaded
    void shutdown();
    void draw(const LineBatch& batch, const Mat4& viewProj);

private:
    unsigned int program_ = 0, vao_ = 0, vbo_ = 0;
    int mvpLoc_ = -1;
};

struct OrbitCamera {
    float yawRad = 0.7f;
    float pitchRad = 0.3f;
    float distance = 1.0f;
    Vec3 target{0.0f, 0.05f, 0.0f};

    Vec3 eye() const;
    Mat4 viewProj(float aspect) const;
};
