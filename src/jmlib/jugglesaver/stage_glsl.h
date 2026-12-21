/*
 * JuggleMaster / JuggleSaver
 *
 * The sets of the stages that are places (STAGE_HALL, STAGE_THEATRE, STAGE_PARK): one
 * string literal of GLSL, written in what GLSL ES 3.00 and GLSL 1.20 share, that
 * shaders.h includes into the backdrop shader, which draws a set along each pixel's ray,
 * and into the Phong shader, which shades the shadows on its ground.  No geometry: a room
 * is a box seen from wherever the camera is, showing the faces a ray leaves through, so a
 * camera outside it looks in through the near walls.  As the backdrop has no depth, what
 * stands in a set (a park's trees) is left out where it would come in front of the jugglers.
 *
 * Lengths are in the scene's units, 4.8 to a metre.
 */
R"(
// The STAGE_ number of the set to draw (0: none)
uniform float uSet;
uniform float uFloorY;
uniform float uShowGround;
// The pool of light on the floor: centre x and z, and radius (0: an evenly lit floor)
uniform vec3 uSpot;
// A theatre's stage: half its width, and z of the curtain and of the front edge
uniform vec3 uRoom;
// Seconds, for what moves by itself
uniform float uTime;

const vec2 HALL = vec2(80.0, 46.0);
const float HALL_HEIGHT = 42.0;
// A basketball court, 28 m by 15 m
const vec2 COURT = vec2(67.2, 36.0);
const float THEATRE_HEIGHT = 46.0;
// Towards the sun: against kShadowLight in render_shader.cpp
const vec3 SUN = vec3(-0.23, 0.919, 0.321);
// A park's trees and bushes stand in a ring far around the jugglers, so many to each of
// the sectors it is cut into: a ray only meets those of the few sectors it crosses
const float SECTORS = 60.0;
const int SECTOR_TREES = 8;
const int SECTOR_BUSHES = 5;
// How far from the jugglers the ring starts and how deep it is, and what reaches highest
const float PLANTS_FROM = 145.0;
const float PLANTS_DEPTH = 460.0;
const float PLANTS_TOP = 45.0;

float hash1(float n) { return fract(sin(n * 127.1) * 43758.5453); }
float hash2(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }

float valueNoise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash2(i), hash2(i + vec2(1.0, 0.0)), f.x),
               mix(hash2(i + vec2(0.0, 1.0)), hash2(i + vec2(1.0, 1.0)), f.x), f.y);
}

float cloudNoise(vec2 p) {
    return 0.5 * valueNoise(p) + 0.25 * valueNoise(p * 2.03 + 7.0) + 0.125 * valueNoise(p * 4.01 + 13.0)
         + 0.0625 * valueNoise(p * 8.1 + 5.0);
}

// How much of a band of half-width h shows at distance d from its middle, where a pixel
// covers w: a band thinner than a pixel fades instead of flickering
float stroke(float d, float h, float w) {
    return clamp((h - d) / w + 0.5, 0.0, 1.0) * min(1.0, 2.0 * h / w);
}

// How much of a shape shows at signed distance d from its edge (inside below 0)
float fill(float d, float w) { return clamp(0.5 - d / w, 0.0, 1.0); }

// Signed distance to the rectangle of half-size e around the origin
float box(vec2 p, vec2 e) {
    vec2 q = abs(p) - e;
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0);
}

// A sports floor marked for basketball (FIBA): boundary, centre line and circle, and at
// each end the key with its free-throw circle, the three-point line and the no-charge
// semicircle under the basket, which is 1.575 m in from the baseline
vec3 hallFloor(vec2 p, float w) {
    vec3 c = vec3(0.29, 0.43, 0.46) * (0.98 + 0.04 * valueNoise(p * 0.35));
    float h = 0.12;
    // one end stands for both
    vec2 q = vec2(abs(p.x), p.y);
    float key = box(q - vec2(COURT.x - 13.92, 0.0), vec2(13.92, 11.76));
    float circle = length(p) - 8.64;
    c = mix(c, vec3(0.19, 0.30, 0.37), 0.6 * max(fill(key, w), fill(circle, w)));

    vec2 basket = vec2(COURT.x - 7.56, 0.0);
    float line = stroke(abs(box(p, COURT)), h, w);
    line = max(line, stroke(abs(circle), h, w));
    line = max(line, stroke(abs(key), h, w));
    if (abs(p.y) < COURT.y) line = max(line, stroke(q.x, h, w));
    if (q.x < COURT.x - 27.84) line = max(line, stroke(abs(length(q - vec2(COURT.x - 27.84, 0.0)) - 8.64), h, w));
    if (q.x < COURT.x - 14.35) line = max(line, stroke(abs(length(q - basket) - 32.4), h, w));
    else if (q.x < COURT.x) line = max(line, stroke(abs(abs(q.y) - 31.68), h, w));
    if (q.x < basket.x) line = max(line, stroke(abs(length(q - basket) - 6.0), h, w));
    c = mix(c, vec3(0.92, 0.93, 0.90), 0.8 * line);

    vec2 gap = HALL - abs(p);
    return c * mix(0.8, 1.0, smoothstep(0.0, 14.0, min(gap.x, gap.y)));
}

// A window at across from its middle and up above it, of half-size 5.4 by 4.6: a frame
// set into the wall, three panes of sky and a sill.  rgb, and how much of it shows.
vec4 hallWindow(float across, float up, float u, float w) {
    float d = max(across - 5.4, abs(up) - 4.6);
    vec3 sky = mix(vec3(0.84, 0.91, 0.97), vec3(0.58, 0.74, 0.92), smoothstep(-4.6, 4.6, up));
    sky = mix(sky, vec3(0.96, 0.97, 0.98), 0.5 * smoothstep(0.45, 0.75, valueNoise(vec2(u * 0.045, up * 0.11 + 3.0))));
    // the top of the opening shades the glass below it
    sky *= 1.0 - 0.22 * smoothstep(1.4, 0.0, 4.2 - up);
    float glass = fill(d + 0.4, w) * (1.0 - stroke(abs(across - 1.75), 0.16, w));
    vec3 c = mix(vec3(0.93, 0.93, 0.91), sky, glass);
    // the sill, lit from above
    float sill = fill(max(across - 5.9, abs(up + 4.95) - 0.35), w);
    return vec4(mix(c, vec3(0.95, 0.94, 0.90), sill * (1.0 - fill(d, w))), max(fill(d, w), sill));
}

// A backboard on an end wall at across from its middle and h above the floor: the board
// 1.8 m by 1.05 m, its target square and the ring at 3.05 m.  rgb, and how much shows.
vec4 hallBackboard(float across, float h, float w) {
    float d = max(across - 4.32, abs(h - 16.44) - 2.52);
    vec3 c = vec3(0.93, 0.93, 0.92);
    c = mix(c, vec3(0.12, 0.12, 0.13), max(stroke(abs(d + 0.12), 0.12, w),
                                           stroke(abs(max(across - 1.42, abs(h - 15.72) - 1.08)), 0.1, w)));
    vec4 board = vec4(c, fill(d, w));
    // the net below the ring
    float net = fill(max(across - 1.08 + 0.2 * (14.5 - h), abs(h - 13.5) - 1.0), w)
              * (0.35 + 0.35 * step(0.5, fract(across * 2.2 + h * 1.6)));
    board = mix(board, vec4(0.93, 0.93, 0.93, 1.0), net * (1.0 - board.a));
    return mix(board, vec4(0.90, 0.36, 0.12, 1.0), fill(max(across - 1.08, abs(h - 14.64) - 0.14), w));
}

// A wall at u along it and h above the floor: wood panelling below a pale wall.  A long
// wall (ends 0) has a row of eight high windows, an end wall (1) a backboard.
vec3 hallWall(float u, float h, float w, float ends) {
    vec3 c = mix(vec3(0.52, 0.40, 0.27), vec3(0.82, 0.80, 0.74), smoothstep(-w, w, h - 10.5));
    c *= mix(0.8, 1.0, smoothstep(0.0, 9.0, h)) * mix(1.0, 0.88, smoothstep(HALL_HEIGHT - 8.0, HALL_HEIGHT, h));
    if (ends > 0.5) {
        vec4 board = hallBackboard(abs(u), h, w);
        return mix(c, board.rgb, board.a);
    }
    float period = 16.8;
    float across = abs(fract(u / period) - 0.5) * period;
    vec4 window = hallWindow(across, h - 31.0, u, w);
    return mix(c, window.rgb, window.a * step(abs(u), 4.0 * period));
}

vec3 hallCeiling(vec2 p, float w) {
    float beam = stroke(abs(fract(p.x / 16.0) - 0.5) * 16.0, 0.7, w);
    return vec3(0.64, 0.65, 0.64) * (1.0 - 0.3 * beam);
}

// Stage boards running from the curtain to the front edge, in the pool of light
vec3 boards(vec2 p, float w) {
    float plank = p.x / 0.62;
    float id = floor(plank);
    float seam = 0.31 - abs(fract(plank) - 0.5) * 0.62;
    float joint = 4.5 - abs(fract(p.y / 9.0 + hash1(id + 17.0)) - 0.5) * 9.0;
    vec3 c = vec3(0.42, 0.26, 0.13) * (0.84 + 0.32 * hash1(id));
    c *= 0.93 + 0.14 * valueNoise(vec2(p.x * 7.0, p.y * 0.6)) * min(1.0, 0.15 / w);
    c *= 1.0 - 0.6 * max(stroke(seam, 0.025, w), stroke(joint, 0.025, w));
    float r = length(p - uSpot.xy) / (1.5 * uSpot.z);
    return c * (0.2 + 1.2 * (1.0 - smoothstep(0.0, 1.0, r)));
}

// A red curtain at x along it and h above the stage, lit from below
vec3 curtain(float x, float h) {
    float fold = 0.5 + 0.5 * sin(x * 1.7 + 1.3 * sin(x * 0.41) + 0.6 * sin(x * 3.1));
    float lit = mix(1.0, 0.2, smoothstep(0.0, 34.0, h)) * (0.5 + 0.5 * smoothstep(0.0, 0.8, h));
    return vec3(0.24, 0.03, 0.045) * mix(0.35, 1.0, fold * fold) * lit;
}

// Where plant number slot of a sector stands, and its size: anywhere across the sector
// and the depth of the ring, so that throws are watched against the sky
vec3 plantAt(float sector, float slot) {
    float h = hash1(sector * 16.0 + slot + 3.0);
    float bearing = (sector + h) * 6.2832 / SECTORS;
    float away = uSpot.z + PLANTS_FROM + PLANTS_DEPTH * fract(h * 57.31);
    return vec3(uSpot.xy + away * vec2(sin(bearing), cos(bearing)), 0.75 + 0.6 * fract(h * 113.17));
}

// Mown grass in stripes 2 m wide
vec3 grass(vec2 p, float w) {
    vec3 c = mix(vec3(0.25, 0.44, 0.17), vec3(0.35, 0.54, 0.23), valueNoise(p * 0.12));
    c *= 0.93 + 0.14 * valueNoise(p * 1.9) * min(1.0, 0.5 / w);
    float stripe = sin(p.x * 3.14159 / 9.6);
    c *= 1.0 + 0.07 * clamp(stripe / max(w * 0.33, 0.05), -1.0, 1.0) * min(1.0, 6.0 / w);
    return c;
}

// The ground of the set at p (x and z), where a pixel covers w
vec3 setGround(vec2 p, float w) {
    if (uSet < 3.5) return hallFloor(p, w);
    if (uSet < 4.5) return boards(p, w);
    return grass(p, w);
}

// How far along the ray from o along d it leaves the box from lo to hi (below 0: it
// misses the box); tf is how far along it passes the far side on each axis
float boxExit(vec3 o, vec3 d, vec3 lo, vec3 hi, out vec3 tf) {
    vec3 inv = 1.0 / (d + step(abs(d), vec3(0.0)) * 1e-6);
    vec3 t1 = (lo - o) * inv;
    vec3 t2 = (hi - o) * inv;
    vec3 tn = min(t1, t2);
    tf = max(t1, t2);
    float leave = min(min(tf.x, tf.y), tf.z);
    return leave < max(max(max(tn.x, tn.y), tn.z), 0.0) ? -1.0 : leave;
}

// The untextured background under the set, also sampled by explicit shadows.
vec3 bareGround(float y) {
    if (uSet < 3.5) return vec3(0.10, 0.11, 0.12);
    if (uSet < 4.5) return vec3(0.03, 0.026, 0.03) * (1.0 - 0.7 * smoothstep(0.0, 0.5, abs(y)));
    return mix(vec3(0.25, 0.43, 0.26), vec3(0.10, 0.16, 0.13), smoothstep(0.0, 0.6, -y));
}

vec3 hall(vec3 o, vec3 d) {
    vec3 tf;
    float leave = boxExit(o, d, vec3(-HALL.x, uFloorY, -HALL.y), vec3(HALL.x, uFloorY + HALL_HEIGHT, HALL.y), tf);
    vec3 q = o + leave * d;
    float w = length(fwidth(q)) + 1e-4;
    if (leave < 0.0) return vec3(0.10, 0.11, 0.12);
    float h = q.y - uFloorY;
    if (leave == tf.y && d.y < 0.0 && uShowGround < 0.5) return bareGround(d.y);
    if (leave == tf.y) return d.y < 0.0 ? hallFloor(q.xz, w) : hallCeiling(q.xz, w);
    if (leave == tf.z) return hallWall(q.x, h, w, 0.0);
    return 0.93 * hallWall(q.z, h, w, 1.0);
}

// The stage seen through its open front: boards, a curtain behind and down both sides
// as far as the front edge, and the dark house beyond it
vec3 theatre(vec3 o, vec3 d) {
    vec3 tf;
    float leave = boxExit(o, d, vec3(-uRoom.x, uFloorY, uRoom.y), vec3(uRoom.x, uFloorY + THEATRE_HEIGHT, uRoom.z), tf);
    vec3 q = o + leave * d;
    float w = length(fwidth(q)) + 1e-4;
    vec3 house = bareGround(d.y);
    if (uShowGround < 0.5 && (leave < 0.0 || leave == tf.y)) return house;
    if (leave < 0.0) {
        // the front of the stage, below its edge
        float t = (uRoom.z - o.z) / min(d.z, -1e-6);
        vec3 f = o + t * d;
        float below = uFloorY - f.y;
        if (d.z >= 0.0 || t < 0.0 || abs(f.x) > uRoom.x || below < 0.0 || below > 5.0) return house;
        float r = length(vec2(f.x, uRoom.z) - uSpot.xy) / (1.5 * uSpot.z);
        float lit = 0.25 + 0.75 * (1.0 - smoothstep(0.0, 1.0, r));
        return mix(vec3(0.10, 0.06, 0.035) * (1.0 - 0.12 * below), vec3(0.62, 0.45, 0.24), stroke(below, 0.3, length(fwidth(f)) + 1e-4)) * lit;
    }
    float h = q.y - uFloorY;
    if (leave == tf.y) return d.y < 0.0 ? boards(q.xz, w) : house;
    if (leave == tf.z) return d.z < 0.0 ? curtain(q.x, h) : house;
    // a little darker into the corners, where the side curtains meet the back one
    return curtain(q.z + 0.7, h) * (0.62 + 0.3 * smoothstep(0.0, 10.0, q.z - uRoom.y));
}

// How far along the ray from o along d (any length) it meets the ball at c of radius r
// (1e9: it misses); edge is how deep the ray passes inside it, 0 at its outline
float ballHit(vec3 o, vec3 d, vec3 c, float r, out float edge) {
    vec3 oc = o - c;
    float a = dot(d, d);
    float b = dot(oc, d);
    float disc = b * b - a * (dot(oc, oc) - r * r);
    edge = sqrt(max(disc, 0.0) / a) / r;
    float t = (-b - sqrt(max(disc, 0.0))) / a;
    return disc > 0.0 && t > 0.0 ? t : 1e9;
}

// Whether something r wide standing at c (x and z) would come between the camera at o
// and the jugglers, who are in the pool of light
bool inFront(vec3 o, vec2 c, float r) {
    vec2 to = uSpot.xy - o.xz;
    float far = length(to);
    if (far < 1.0) return false;
    float along = dot(c - o.xz, to / far);
    return along < far + uSpot.z && length(c - o.xz - along * to / far) < uSpot.z + r;
}

// Leaves at pos on a clump of them whose surface faces n, the ray passing edge deep inside
// the clump (0 at its outline): mottled, darker in the gaps between clumps and lighter
// towards the top (up from 0 at the bottom of the plant to 1)
vec3 foliage(vec3 pos, vec3 n, float edge, float up, float tint) {
    float clumps = valueNoise(vec2(pos.x + 0.7 * pos.z, 1.2 * pos.y) * 0.55 + tint * 9.0);
    float leaves = valueNoise(vec2(pos.z - 0.6 * pos.x, pos.y) * 2.1 + tint * 5.0);
    vec3 leaf = mix(vec3(0.17, 0.36, 0.12), vec3(0.50, 0.66, 0.24), 0.15 + 0.45 * clumps + 0.3 * leaves + 0.1 * tint);
    float lit = 0.62 + 0.55 * max(dot(n, SUN), 0.0);
    return leaf * lit * mix(0.72, 1.0, smoothstep(0.0, 0.8, edge)) * mix(0.78, 1.1, clamp(up, 0.0, 1.0));
}

// Tree fi along the ray as far as limit, standing at tree (x and z of its foot, and its
// size, 1: 5 m tall): a trunk and a crown of fourteen clumps of leaves of all sizes, each
// a ball.  Where it is nearer than best it becomes what is found; cover is how much of
// anything shows, with soft outlines only where nothing else is behind.
void parkTree(vec3 o, vec3 d, float limit, vec3 tree, float fi, inout float best, inout vec3 found, inout float cover) {
    float s = tree.z;
    float edge;
    vec3 foot = vec3(tree.x, uFloorY, tree.y);
    // the trunk: an upright cylinder
    vec2 oc = o.xz - tree.xy;
    float a = dot(d.xz, d.xz);
    float b = dot(oc, d.xz);
    float disc = b * b - a * (dot(oc, oc) - 0.8 * s * s);
    float t = (-b - sqrt(max(disc, 0.0))) / max(a, 1e-6);
    float up = o.y + t * d.y - uFloorY;
    if (disc > 0.0 && t > 0.0 && t < best && up > 0.0 && up < 13.0 * s) {
        best = t;
        cover = 1.0;
        float side = dot(normalize(o.xz + t * d.xz - tree.xy), normalize(SUN.xz));
        found = vec3(0.33, 0.24, 0.16) * (0.65 + 0.35 * side);
    }
    // nothing of the crown is outside this ball
    if (ballHit(o, d, foot + vec3(0.0, 16.0 * s, 0.0), 16.5 * s, edge) > 1e8) return;
    // some crowns are tall, some wide
    float tall = 0.75 + 0.6 * hash1(fi + 61.0);
    for (int k = 0; k < 14; k++) {
        float fk = float(k);
        float turn = fk * 2.4 + fi * 1.7;
        float size = hash1(fk * 3.0 + fi * 5.0);
        float reach = k == 0 ? 0.0 : 7.0 * (0.3 + 0.7 * hash1(fk * 7.0 + fi)) / tall;
        float r = s * (k == 0 ? 5.2 : 2.4 + 2.8 * size * size);
        vec3 c = foot + s * vec3(reach * cos(turn), 16.0 + 10.0 * tall * (hash1(fk * 13.0 + fi * 3.0) - 0.45), reach * sin(turn));
        t = ballHit(o, d, c, r, edge);
        if (t > limit) continue;
        cover = max(cover, clamp(edge / 0.25, 0.0, 1.0));
        if (t < best) {
            best = t;
            vec3 pos = o + t * d;
            found = foliage(pos, (pos - c) / r, edge, (pos.y - foot.y - 8.0 * s) / (16.0 * s), hash1(fi + 41.0));
        }
    }
}

// Bush fi likewise, about 1 m tall: eight clumps
void parkBush(vec3 o, vec3 d, float limit, vec3 bush, float fi, inout float best, inout vec3 found, inout float cover) {
    float s = bush.z;
    float edge;
    vec3 foot = vec3(bush.x, uFloorY, bush.y);
    if (ballHit(o, d, foot + vec3(0.0, 2.0 * s, 0.0), 6.5 * s, edge) > 1e8) return;
    for (int k = 0; k < 8; k++) {
        float fk = float(k);
        float turn = fk * 2.4 + fi * 2.3;
        float size = hash1(fk * 11.0 + fi * 3.0);
        float reach = k == 0 ? 0.0 : 3.4 * (0.4 + 0.6 * hash1(fk * 5.0 + fi));
        float r = s * (k == 0 ? 2.4 : 1.0 + 1.5 * size * size);
        vec3 c = foot + s * vec3(reach * cos(turn), 0.9 + 2.2 * hash1(fk * 17.0 + fi * 7.0), reach * sin(turn));
        float t = ballHit(o, d, c, r, edge);
        if (t > limit) continue;
        cover = max(cover, clamp(edge / 0.3, 0.0, 1.0));
        if (t < best) {
            best = t;
            vec3 pos = o + t * d;
            found = foliage(pos, (pos - c) / r, edge, (pos.y - foot.y) / (5.0 * s), hash1(fi + 53.0));
        }
    }
}

// How far along the ray from o along d (x and z) it leaves (out 1) or enters (out -1) the
// circle of radius r around the origin; below 0 where it does neither ahead
float circleCross(vec2 o, vec2 d, float r, float outwards) {
    float a = max(dot(d, d), 1e-8);
    float b = dot(o, d);
    float disc = b * b - a * (dot(o, o) - r * r);
    return disc < 0.0 ? -1.0 : (-b + outwards * sqrt(disc)) / a;
}

// The trees and bushes of a park along the ray, as far as limit along it: rgb, and how
// much of them shows
vec4 parkPlants(vec3 o, vec3 d, float limit) {
    // the ring, with room for a crown on each side
    float inner = uSpot.z + PLANTS_FROM - 24.0;
    float outer = uSpot.z + PLANTS_FROM + PLANTS_DEPTH + 24.0;
    vec2 from = o.xz - uSpot.xy;
    // where the ray is low enough to meet anything: until it reaches the ground or
    // climbs above the tallest crown
    float low = limit;
    if (d.y > 0.0) low = (uFloorY + PLANTS_TOP - o.y) / d.y;
    float leaves = circleCross(from, d.xz, outer, 1.0);
    float last = min(low, leaves);
    bool inside = length(from) < inner;
    float first = max(inside ? circleCross(from, d.xz, inner, 1.0) : circleCross(from, d.xz, outer, -1.0), 0.0);
    if (leaves < 0.0 || last < first) return vec4(0.0);

    // the sectors between the bearings at which it is in the ring, and a crown to each side
    vec2 a = from + first * d.xz;
    vec2 b = from + last * d.xz;
    float width = 6.2832 / SECTORS;
    float start = atan(a.x, a.y);
    float turn = mod(atan(b.x, b.y) - start + 3.14159, 6.2832) - 3.14159;
    float margin = 24.0 / (uSpot.z + PLANTS_FROM);
    float sector = floor((start + min(turn, 0.0) - margin) / width);
    float count = floor((start + max(turn, 0.0) + margin) / width) - sector + 1.0;

    float best = limit;
    vec3 found = vec3(0.0);
    float cover = 0.0;
    for (int k = 0; k < 8; k++) {
        if (float(k) >= count) break;
        float at = mod(sector + float(k), SECTORS);
        for (int j = 0; j < SECTOR_TREES; j++) {
            vec3 tree = plantAt(at, float(j));
            // a camera out in the ring has them between it and the jugglers
            if (!inside && inFront(o, tree.xy, 16.0 * tree.z)) continue;
            parkTree(o, d, limit, tree, at * 16.0 + float(j), best, found, cover);
        }
        for (int j = 0; j < SECTOR_BUSHES; j++) {
            vec3 bush = plantAt(at, float(SECTOR_TREES + j));
            if (!inside && inFront(o, bush.xy, 6.0 * bush.z)) continue;
            parkBush(o, d, limit, bush, at * 16.0 + float(SECTOR_TREES + j), best, found, cover);
        }
    }
    // paler with distance
    return vec4(mix(found, vec3(0.60, 0.74, 0.70), 1.0 - exp(-best / 900.0)), cover);
}

// The far edge of a park at bearing: how high its trees stand above the horizon, as the
// height the ray climbs.  Whole numbers of waves, so it meets itself all the way round.
float treeLine(float bearing) {
    return 0.024 + 0.008 * sin(5.0 * bearing) + 0.007 * sin(17.0 * bearing + 1.0)
         + 0.012 * abs(sin(39.0 * bearing)) + 0.006 * abs(sin(74.0 * bearing + 2.0));
}

// Grass to the horizon, trees and bushes a long way off, two lines of trees beyond
// them and a sky with a few clouds drifting across
vec3 park(vec3 o, vec3 d) {
    float t = (uFloorY - o.y) / min(d.y, -1e-5);
    vec2 p = o.xz + t * d.xz;
    float w = length(fwidth(p)) + 1e-4;
    float edge = fwidth(d.y) + 1e-4;
    vec3 haze = vec3(0.80, 0.88, 0.92);
    vec3 c;
    if (d.y < 0.0) {
        c = uShowGround > 0.5 ? mix(grass(p, w), haze * vec3(0.80, 0.93, 0.80), 1.0 - exp(-t / 700.0))
                              : bareGround(d.y);
    } else {
        c = mix(haze, vec3(0.33, 0.58, 0.88), smoothstep(0.0, 0.6, d.y));
        vec2 over = d.xz / (d.y + 0.25) * 1.5 + vec2(0.011, 0.004) * uTime;
        float cover = smoothstep(0.52, 0.74, cloudNoise(over)) * smoothstep(0.02, 0.2, d.y);
        float under = smoothstep(0.45, 0.85, cloudNoise(over + vec2(0.07, 0.05)));
        c = mix(c, mix(vec3(1.0, 0.99, 0.97), vec3(0.80, 0.85, 0.91), 0.7 * under), 0.85 * cover);
        float bearing = atan(d.x, d.z);
        c = mix(c, vec3(0.45, 0.60, 0.55), 1.0 - smoothstep(-edge, edge, d.y - 1.35 * treeLine(bearing)));
        c = mix(c, vec3(0.25, 0.43, 0.26), 1.0 - smoothstep(-edge, edge, d.y - 0.8 * treeLine(bearing + 1.2)));
    }
    vec4 plants = parkPlants(o, d, d.y < 0.0 ? t : 1e8);
    return mix(c, plants.rgb, plants.a);
}

// The set seen along the ray from o along d
vec3 setBackdrop(vec3 o, vec3 d) {
    if (uSet < 3.5) return hall(o, d);
    if (uSet < 4.5) return theatre(o, d);
    return park(o, d);
}

// How much the corners of the picture darken
float setVignette() { return uSet > 3.5 && uSet < 4.5 ? 0.2 : 0.05; }
)"
