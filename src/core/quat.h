// Rotazioni come quaternioni, per lo scheletro. (a * b) applica prima b e poi a: globale = padre * locale.
#pragma once
#include "math.h"

struct Quat {
    float x = 0, y = 0, z = 0, w = 1;
};

inline Quat operator*(const Quat& a, const Quat& b) {
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}
inline Quat conj(const Quat& q) { return {-q.x, -q.y, -q.z, q.w}; }
inline float dot(const Quat& a, const Quat& b) { return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w; }
inline Quat normalize(const Quat& q) {
    const float l = std::sqrt(dot(q, q));
    if (l < 1e-9f) return Quat();
    return {q.x / l, q.y / l, q.z / l, q.w / l};
}
// Interpolazione per la via piu breve (basta e avanza fra fotogrammi vicini e nelle dissolvenze).
inline Quat nlerp(const Quat& a, const Quat& b, float t) {
    const float s = dot(a, b) < 0 ? -1.0f : 1.0f;
    return normalize({a.x + (b.x * s - a.x) * t, a.y + (b.y * s - a.y) * t, a.z + (b.z * s - a.z) * t, a.w + (b.w * s - a.w) * t});
}
inline Vec3 rotate(const Quat& q, const Vec3& v) {
    const Vec3 u(q.x, q.y, q.z);
    return u * (2.0f * dot(u, v)) + v * (q.w * q.w - dot(u, u)) + cross(u, v) * (2.0f * q.w);
}
inline Quat axisAngle(const Vec3& axis, float angle) {
    const Vec3 a = normalize(axis);
    const float s = std::sin(angle * 0.5f);
    return {a.x * s, a.y * s, a.z * s, std::cos(angle * 0.5f)};
}
// La rotazione piu corta che porta la direzione 'from' su 'to'.
inline Quat fromTo(const Vec3& from, const Vec3& to) {
    const Vec3 a = normalize(from), b = normalize(to);
    const float d = dot(a, b);
    if (d < -0.9999f) {
        Vec3 side = cross(Vec3(1, 0, 0), a);
        if (length(side) < 1e-3f) side = cross(Vec3(0, 1, 0), a);
        return axisAngle(side, PI);
    }
    const Vec3 c = cross(a, b);
    return normalize(Quat{c.x, c.y, c.z, 1.0f + d});
}
// Matrice per vettori riga: le righe sono le immagini degli assi.
inline Mat4 rotationMatrix(const Quat& q) {
    const Vec3 x = rotate(q, {1, 0, 0}), y = rotate(q, {0, 1, 0}), z = rotate(q, {0, 0, 1});
    Mat4 r = identity();
    r.m[0][0] = x.x, r.m[0][1] = x.y, r.m[0][2] = x.z;
    r.m[1][0] = y.x, r.m[1][1] = y.y, r.m[1][2] = y.z;
    r.m[2][0] = z.x, r.m[2][1] = z.y, r.m[2][2] = z.z;
    return r;
}
// La rotazione di una matrice (righe = assi), ignorando la scala.
inline Quat quatFromMatrix(const Mat4& m) {
    const Vec3 x = normalize(Vec3(m.m[0][0], m.m[0][1], m.m[0][2])), y = normalize(Vec3(m.m[1][0], m.m[1][1], m.m[1][2])),
               z = normalize(Vec3(m.m[2][0], m.m[2][1], m.m[2][2]));
    // Matrice per colonne: colonna 0 = x, 1 = y, 2 = z.
    const float m00 = x.x, m11 = y.y, m22 = z.z, m01 = y.x, m02 = z.x, m10 = x.y, m12 = z.y, m20 = x.z, m21 = y.z;
    Quat q;
    const float trace = m00 + m11 + m22;
    if (trace > 0) {
        const float s = std::sqrt(trace + 1.0f) * 2;
        q = {(m21 - m12) / s, (m02 - m20) / s, (m10 - m01) / s, 0.25f * s};
    } else if (m00 > m11 && m00 > m22) {
        const float s = std::sqrt(1.0f + m00 - m11 - m22) * 2;
        q = {0.25f * s, (m01 + m10) / s, (m02 + m20) / s, (m21 - m12) / s};
    } else if (m11 > m22) {
        const float s = std::sqrt(1.0f + m11 - m00 - m22) * 2;
        q = {(m01 + m10) / s, 0.25f * s, (m12 + m21) / s, (m02 - m20) / s};
    } else {
        const float s = std::sqrt(1.0f + m22 - m00 - m11) * 2;
        q = {(m02 + m20) / s, (m12 + m21) / s, 0.25f * s, (m10 - m01) / s};
    }
    return normalize(q);
}
