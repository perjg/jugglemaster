// A JuggleSaver juggler and its objects as the renderers draw them, made of balls and tapered limbs, for
// the checks of what touches what (behind_test, collision_check)
#pragma once

#include "jugglesaver.h"
#include "render_common.h"

#include <math.h>
#include <string>

inline float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

// A library pattern's object ("club"), OBJECT_DEFAULT for none
inline int objectType(const std::string& name) {
    return name == "ball" ? OBJECT_BALL : name == "club" ? OBJECT_CLUB : name == "ring" ? OBJECT_RING
         : name == "fish" ? OBJECT_FISH : OBJECT_DEFAULT;
}

inline float distance(const POS& a, const POS& b) {
    return sqrtf((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
}

// The head (a short cylinder tipped back) as a ball, above the torso's middle
#define HEAD_RISE 1.15f
#define HEAD_RADIUS 0.5f
// The arms, the shoulder bar and the torso's rounding; a forearm tapers to half at the hand (DrawForearm)
#define LIMB_RADIUS 0.3f
#define HAND_RADIUS 0.15f
// The bottom of the torso, where the legs start
#define HIP_Y (-1.0f)
// A ring's band, from RING_INNER 0.7 to RING_OUTER 1.0 (render_shader.cpp)
#define RING_BAND_MIDDLE 0.85f
#define RING_BAND_HALF 0.15f

// How far a point in the juggler's frame is outside the torso, the head and the shoulder bar
inline float outsideTorso(const POS& p) {
    const float z = p.z + ShoulderPos[2];
    float dx = fmaxf(fabsf(p.x) - HIP_HALF_WIDTH, 0.0f);
    float dy = p.y < HIP_Y ? HIP_Y - p.y : fmaxf(p.y - ShoulderPos[1], 0.0f);
    return sqrtf(dx * dx + dy * dy + z * z) - LIMB_RADIUS;
}
inline float outsideHead(const POS& p) {
    const float z = p.z + ShoulderPos[2], hy = p.y - ShoulderPos[1] - HEAD_RISE;
    return sqrtf(p.x * p.x + hy * hy + z * z) - HEAD_RADIUS;
}
inline float outsideShoulders(const POS& p) {
    const float z = p.z + ShoulderPos[2], sx = clampf(p.x, -ShoulderPos[0], ShoulderPos[0]);
    return sqrtf((p.x - sx) * (p.x - sx) + (p.y - ShoulderPos[1]) * (p.y - ShoulderPos[1]) + z * z) - LIMB_RADIUS;
}
inline float outsideBody(const POS& p, bool bar = true) {
    float out = fminf(outsideTorso(p), outsideHead(p));
    return bar ? fminf(out, outsideShoulders(p)) : out;
}

inline POS shoulder(int side) {
    POS s = {0};
    s.x = (side ? 1.0f : -1.0f) * ShoulderPos[0];
    s.y = ShoulderPos[1];
    s.z = -ShoulderPos[2];
    return s;
}

// The elbow of the arm reaching for a hand, as the renderers draw it (DrawArm)
inline POS elbow(const POS& hand, int side) {
    float o = side ? 1.0f : -1.0f;
    float x = hand.x - o * ShoulderPos[0], y = hand.y - ShoulderPos[1], dz = ShoulderPos[2] + hand.z;
    float len = sqrtf(x * x + y * y + dz * dz);
    float c = (UArmLen * UArmLen + len * len - LArmLen * LArmLen) / (2.0f * UArmLen * len);
    float a = acosf(clampf(c, -1.0f, 1.0f)), yaw, roll, t, b;
    ArmTurn(x, y, dz, o, &yaw, &roll);
    float ex = 0.0f, ey = -UArmLen * sinf(a), ez = UArmLen * cosf(a);
    b = roll * (float)M_PI / 180.0f;
    t = ex * cosf(b) - ey * sinf(b); ey = ex * sinf(b) + ey * cosf(b); ex = t;
    b = -asinf(y / len);
    t = ey * cosf(b) - ez * sinf(b); ez = ey * sinf(b) + ez * cosf(b); ey = t;
    t = ex * cosf(yaw) + ez * sinf(yaw); ez = -ex * sinf(yaw) + ez * cosf(yaw); ex = t;
    POS e = hand;
    e.x = o * ShoulderPos[0] + ex;
    e.y = ShoulderPos[1] + ey;
    e.z = -ShoulderPos[2] + ez;
    return e;
}

// How far p is outside a limb from a to b, its radius going from ra to rb
inline float outsideLimb(const POS& p, const POS& a, const POS& b, float ra, float rb) {
    float vx = b.x - a.x, vy = b.y - a.y, vz = b.z - a.z;
    float u = clampf(((p.x - a.x) * vx + (p.y - a.y) * vy + (p.z - a.z) * vz) / (vx * vx + vy * vy + vz * vz + 1e-9f), 0, 1);
    POS q = a;
    q.x += u * vx;
    q.y += u * vy;
    q.z += u * vz;
    return distance(p, q) - (ra + u * (rb - ra));
}

// An object as balls that fill it, in the world frame; returns how many (at most OBJECT_BALLS)
struct Ball {
    POS c;
    float r;
};
#define RING_BALLS 24
#define CLUB_BALLS 12
#define OBJECT_BALLS RING_BALLS

inline int objectBalls(PATTERN_INFO* p, int o, float t, int shape, Ball* out) {
    POS c;
    if (shape == SHAPE_BALL) {
        float r = BallRadiusFor(p->pObjectInfo[o].Look);
        GetObjectPosition(p, o, t, 0.0f, &c);
        c.y += r - BALL_RADIUS;
        out[0] = {c, r};
        return 1;
    }
    GetObjectPosition(p, o, t, 1.0f, &c);
    float r = c.Rot * (float)M_PI / 180.0f, e = c.Elev * (float)M_PI / 180.0f;
    float ax = sinf(r) * cosf(e), ay = sinf(e), az = cosf(r) * cosf(e);
    if (shape == SHAPE_RING) {
        // round the band, in the plane of the way it is held and the way across it
        float ux = -sinf(r) * sinf(e), uy = cosf(e), uz = -cosf(r) * sinf(e);
        for (int k = 0; k < RING_BALLS; k++) {
            float a = k * 2.0f * (float)M_PI / RING_BALLS, ca = RING_BAND_MIDDLE * cosf(a), sa = RING_BAND_MIDDLE * sinf(a);
            out[k].c = c;
            out[k].c.x += ca * ax + sa * ux;
            out[k].c.y += ca * ay + sa * uy;
            out[k].c.z += ca * az + sa * uz;
            out[k].r = RING_BAND_HALF;
        }
        return RING_BALLS;
    }
    const float from = ClubProfile[0][0], to = ClubProfile[CLUB_PROFILE_POINTS - 1][0];
    for (int k = 0; k < CLUB_BALLS; k++) {
        float along = from + (to - from) * k / (CLUB_BALLS - 1), radius = ClubProfile[0][1];
        for (int i = 1; i < CLUB_PROFILE_POINTS; i++)
            if (along <= ClubProfile[i][0]) {
                float u = (along - ClubProfile[i - 1][0]) / (ClubProfile[i][0] - ClubProfile[i - 1][0]);
                radius = ClubProfile[i - 1][1] + u * (ClubProfile[i][1] - ClubProfile[i - 1][1]);
                break;
            }
        out[k].c = c;
        out[k].c.x += along * ax;
        out[k].c.y += along * ay;
        out[k].c.z += along * az;
        out[k].r = radius;
    }
    return CLUB_BALLS;
}
