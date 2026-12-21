/*
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * Copyright (c) Per Johan Groland 2025-2026
 *
 * Common definitions for JuggleSaver rendering (Legacy and Shader paths)
 */

#include <algorithm>
#include <chrono>
#include <vector>

#include "render_common.h"

// Shared lighting constants
const float LightPos[] = {0.0f, 200.0f, 400.0f, 1.0f};
const float LightDiff[] = {1.0f, 1.0f, 1.0f, 0.0f};
const float LightAmb[] = {0.02f, 0.02f, 0.02f, 0.0f};
const float SpecCol[] = {1.0f, 1.0f, 1.0f, 1.0f};
const float BodyCol[] = {0.6f, 0.6f, 0.45f, 1.0f};
const float HandleCol[] = {0.45f, 0.45f, 0.45f, 1.0f};
// Fish club: white knob/handle over a bright single-color body
const float FishHandleCol[] = {0.92f, 0.92f, 0.92f, 1.0f};

// Juggler 0 keeps BodyCol; the others get muted tints of similar brightness
static const float JugglerTints[][4] = {
    {0.6f, 0.6f, 0.45f, 1.0f},
    {0.42f, 0.52f, 0.68f, 1.0f},
    {0.66f, 0.44f, 0.42f, 1.0f},
    {0.44f, 0.6f, 0.44f, 1.0f},
    {0.6f, 0.48f, 0.66f, 1.0f},
    {0.44f, 0.6f, 0.6f, 1.0f},
    {0.7f, 0.54f, 0.34f, 1.0f},
    {0.55f, 0.55f, 0.55f, 1.0f},
};
static int colourJugglers = 1;

const float* JugglerBodyColour(int Jugglers, int Juggler) {
    if (Jugglers <= 1 || !colourJugglers) return BodyCol;
    return JugglerTints[Juggler % (int)(sizeof(JugglerTints) / sizeof(JugglerTints[0]))];
}

void SetColourJugglers(int on) { colourJugglers = on != 0; }
int GetColourJugglers(void) { return colourJugglers; }

static int floorMode = SCENE_AUTO;
static int shadowsMode = SCENE_AUTO;
static int legsMode = SCENE_AUTO;
static bool hands = false;

static int sceneMode(int mode) { return mode == SCENE_OFF || mode == SCENE_ON ? mode : SCENE_AUTO; }
static int shows(int mode, const PATTERN_INFO* pPattern) {
    return mode == SCENE_ON || (mode == SCENE_AUTO && (StageIsPlace() || (pPattern != NULL && pPattern->Bounces)));
}

void SetFloor(int mode) { floorMode = sceneMode(mode); }
int GetFloor(void) { return floorMode; }
void SetShadows(int mode) { shadowsMode = sceneMode(mode); }
int GetShadows(void) { return shadowsMode; }
void SetHands(int on) { hands = on != 0; }
int ShowsHands(void) { return hands; }
void SetLegs(int mode) { legsMode = sceneMode(mode); }
int GetLegs(void) { return legsMode; }
int ShowsFloor(const PATTERN_INFO* pPattern) { return shows(floorMode, pPattern); }
int ShowsShadows(const PATTERN_INFO* pPattern) { return shadowsMode == SCENE_ON || (shadowsMode == SCENE_AUTO && ShowsFloor(pPattern) && shows(shadowsMode, pPattern)); }
int ShowsLegs(const PATTERN_INFO* pPattern) { return shows(legsMode, pPattern); }

const float FloorCol[] = {0.14f, 0.14f, 0.16f, 1.0f};

static int stage = STAGE_PLAIN;
void SetStage(int s) { stage = s >= STAGE_STUDIO && s <= STAGE_PARK ? s : STAGE_PLAIN; }
int GetStage(void) { return stage; }
int StageIsPlace(void) { return stage >= STAGE_HALL; }

static int trails = 0;
void SetTrails(int mode) { trails = mode == TRAILS_AIR || mode == TRAILS_FULL ? mode : TRAILS_OFF; }
int GetTrails(void) { return trails; }

void PanLookAt(float Right, float Up, float Eye[3], float Target[3]) {
    float fy = Target[1] - Eye[1];
    float fz = Target[2] - Eye[2];
    float len = sqrtf(fy * fy + fz * fz);
    float uy = len > 0.0f ? -fz / len : 1.0f;
    float uz = len > 0.0f ? fy / len : 0.0f;
    Eye[0] += Right;
    Target[0] += Right;
    Eye[1] += Up * uy;
    Target[1] += Up * uy;
    Eye[2] += Up * uz;
    Target[2] += Up * uz;
}

static const double FRAMING_EASE_SECONDS = 1.2;
static double easeStart = -1.0;
static float easeFrom[3], easeLast[3];
static int haveLast = 0;

static double Seconds(void) {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

void StartFramingEase(void) {
    if (!haveLast) return;
    for (int i = 0; i < 3; i++) easeFrom[i] = easeLast[i];
    easeStart = Seconds();
}

void EaseFraming(float* EyeY, float* EyeZ, float* CentreY) {
    float* v[3] = {EyeY, EyeZ, CentreY};
    if (easeStart >= 0.0) {
        double u = (Seconds() - easeStart) / FRAMING_EASE_SECONDS;
        if (u >= 1.0) {
            easeStart = -1.0;
        } else {
            float k = (float) (u * u * (3.0 - 2.0 * u));
            for (int i = 0; i < 3; i++) *v[i] = easeFrom[i] + k * (*v[i] - easeFrom[i]);
        }
    }
    for (int i = 0; i < 3; i++) easeLast[i] = *v[i];
    haveLast = 1;
}

static float viewHeight = 10.0f;
void SetViewHeight(float Height) { viewHeight = Height; }
float GetViewHeight(void) { return viewHeight; }

float FramedBottom(const PATTERN_INFO* pPattern) {
    if (!ShowsLegs(pPattern) && (pPattern == NULL || !pPattern->Bounces)) return -1.0f;
    // a theatre from a little below its stage, so that the front edge is in view
    return stage == STAGE_THEATRE && ShowsFloor(pPattern) ? FLOOR_Y - 2.2f : FLOOR_Y;
}

static int centreFixed = 0;
static float centreHeight = 0.0f;

void SetCameraCentre(int Fixed, float Height) {
    centreFixed = Fixed;
    centreHeight = Height;
}

int GetCameraCentreFixed(void) { return centreFixed; }

float CameraCentre(float Framed, float Fixed) { return Framed + Fixed * (centreHeight - Framed); }

static double cameraEaseStart = -1.0, cameraEaseSeconds = 0.5;
static CAMERA_VIEW cameraFrom, cameraLast;
static int haveCameraLast = 0;
// How far the ease has gone (1 when there is none), and the framing (the eye's height and distance and the
// height it looks at) it eases from and was drawn with last
static float cameraEased = 1.0f;
static float framingFrom[3], framingLast[3];
// The angles eased to, gone round as far as the state's have from where the ease began: a target that turns
// past the far side of the start keeps going the way it went
static float spinTarget, facingTarget;
static int haveTargets = 0;
static float zoomShift = 0.0f;
static int follow = CAMERA_FOLLOW_OFF;

void StartCameraEase(float Duration) {
    if (!haveCameraLast) return;
    cameraFrom = cameraLast;
    for (int i = 0; i < 3; i++) framingFrom[i] = framingLast[i];
    cameraEaseStart = Duration > 0.0f ? Seconds() : -1.0;
    cameraEaseSeconds = Duration;
    haveTargets = 0;
}

int CameraEasing(void) {
    return cameraEaseStart >= 0.0 && Seconds() - cameraEaseStart < cameraEaseSeconds;
}

void CutCamera(void) {
    haveCameraLast = 0;
    cameraEaseStart = -1.0;
}

void SetCameraZoomShift(float Shift) { zoomShift = Shift; }

void SetCameraFollow(int Follow) { follow = Follow; }

int GetCameraFollow(void) { return follow; }

// The juggler followed in a pattern, or -1 for the middle of them all; 0 when it follows none there
static int Followed(const PATTERN_INFO* pPattern, int* pJuggler) {
    if (pPattern == NULL || pPattern->Jugglers <= 1 || follow == CAMERA_FOLLOW_OFF) return 0;
    *pJuggler = follow == CAMERA_FOLLOW_ALL ? -1 : follow - CAMERA_FOLLOW_JUGGLER;
    return *pJuggler < pPattern->Jugglers;
}

static void JugglersMiddle(const PATTERN_INFO* pPattern, float* pX, float* pZ) {
    *pX = *pZ = 0.0f;
    for (int j = 0; j < pPattern->Jugglers; j++) {
        *pX += pPattern->Placement[j].x / pPattern->Jugglers;
        *pZ += pPattern->Placement[j].z / pPattern->Jugglers;
    }
}

int FramedPlaces(const PATTERN_INFO* pPattern, JUGGLER_PLACEMENT* pPlaces, int Max) {
    int Juggler;
    if (!Followed(pPattern, &Juggler)) return FormationPlaces(pPattern, pPlaces, Max);
    // one juggler is framed as a solo one, the others that stand facing them out of the view
    if (Juggler >= 0) return 0;
    float x, z;
    JugglersMiddle(pPattern, &x, &z);
    int n = min(pPattern->Jugglers, Max);
    for (int j = 0; j < n; j++) {
        pPlaces[j] = pPattern->Placement[j];
        pPlaces[j].x -= x;
        pPlaces[j].z -= z;
    }
    return n;
}

void FollowedObjectsBox(const PATTERN_INFO* pPattern, const FRAMED_BOX* pJugglers, FRAMED_BOX* pBox) {
    int Juggler;
    if (!Followed(pPattern, &Juggler)) return;
    // the objects are framed as deep as the jugglers, whose box is about whom it follows
    pBox->Near = pJugglers->Near;
    pBox->Far = pJugglers->Far;
}

// About the height of the hands, which a close-up looks at from a little above
#define CLOSE_UP_HEIGHT 1.5f
#define CLOSE_UP_EYE 2.5f
// How far a tour zooms in to look at the hands alone
#define CLOSE_UP_ZOOM 0.7f

void CloseUp(float* EyeY, float* CentreY, const CAMERA_VIEW* pView) {
    float Close = min(1.0f, max(0.0f, pView->Shift / CLOSE_UP_ZOOM));
    *EyeY += Close * (CLOSE_UP_EYE - *EyeY);
    *CentreY += Close * (CLOSE_UP_HEIGHT - *CentreY);
}

// An angle's difference from another, the short way round (-180 to 180)
static float AngleFrom(float Angle, float From) {
    float d = fmodf(Angle - From, 360.0f);
    if (d > 180.0f) d -= 360.0f;
    if (d < -180.0f) d += 360.0f;
    return d;
}

void ShownCamera(const PATTERN_INFO* pPattern, const FRAMED_BOX Boxes[2], float Spin, float Elev, float Zoom,
                 float PanX, float PanY, int Drawn, CAMERA_VIEW* pView) {
    // turned round the middle of what it frames, a view from behind is as far away as one from the front
    float Pivot = 0.5f * (max(Boxes[0].Near, Boxes[1].Near) + min(Boxes[0].Far, Boxes[1].Far));
    // raised past the high preset towards straight down, it looks more and more at the top view's centre,
    // as the middle of the framing turns up out of the view
    float High = min(1.0f, max(0.0f, (Elev - 40.0f) / 50.0f));
    float Fixed = max(centreFixed ? 1.0f : 0.0f, High * High * (3.0f - 2.0f * High));
    *pView = {Spin, Elev, min(MAX_EXTRA_ZOOM, max(MIN_EXTRA_ZOOM, Zoom + zoomShift)), PanX, PanY, Fixed, Pivot,
              0.0f, 0.0f, 0.0f, zoomShift};
    int Juggler;
    if (Followed(pPattern, &Juggler)) {
        if (Juggler < 0) {
            JugglersMiddle(pPattern, &pView->FollowX, &pView->FollowZ);
        } else {
            const JUGGLER_PLACEMENT& Place = pPattern->Placement[Juggler];
            pView->FollowX = Place.x;
            pView->FollowZ = Place.z;
            pView->FollowFacing = Place.Facing;
        }
    }
    cameraEased = 1.0f;
    if (cameraEaseStart >= 0.0) {
        double u = (Seconds() - cameraEaseStart) / cameraEaseSeconds;
        if (u >= 1.0) {
            if (Drawn) cameraEaseStart = -1.0;
        } else {
            float k = (float) (u * u * (3.0 - 2.0 * u));
            cameraEased = k;
            const CAMERA_VIEW& f = cameraFrom;
            float Spin = haveTargets ? spinTarget + AngleFrom(pView->Spin, spinTarget)
                                     : f.Spin + AngleFrom(pView->Spin, f.Spin);
            float Facing = haveTargets ? facingTarget + AngleFrom(pView->FollowFacing, facingTarget)
                                       : f.FollowFacing + AngleFrom(pView->FollowFacing, f.FollowFacing);
            if (Drawn) {
                spinTarget = Spin;
                facingTarget = Facing;
                haveTargets = 1;
            }
            pView->Spin = f.Spin + k * (Spin - f.Spin);
            pView->Elev = f.Elev + k * (pView->Elev - f.Elev);
            pView->Zoom = f.Zoom + k * (pView->Zoom - f.Zoom);
            pView->PanX = f.PanX + k * (pView->PanX - f.PanX);
            pView->PanY = f.PanY + k * (pView->PanY - f.PanY);
            pView->Fixed = f.Fixed + k * (pView->Fixed - f.Fixed);
            pView->Pivot = f.Pivot + k * (pView->Pivot - f.Pivot);
            pView->Shift = f.Shift + k * (pView->Shift - f.Shift);
            pView->FollowX = f.FollowX + k * (pView->FollowX - f.FollowX);
            pView->FollowZ = f.FollowZ + k * (pView->FollowZ - f.FollowZ);
            pView->FollowFacing = f.FollowFacing + k * (Facing - f.FollowFacing);
        }
    }
    if (Drawn) {
        cameraLast = *pView;
        haveCameraLast = 1;
    }
}

void EaseCameraFraming(float* EyeY, float* EyeZ, float* CentreY, int Drawn) {
    float* v[3] = {EyeY, EyeZ, CentreY};
    for (int i = 0; i < 3; i++) {
        *v[i] = framingFrom[i] + cameraEased * (*v[i] - framingFrom[i]);
        if (Drawn) framingLast[i] = *v[i];
    }
}

void ObjectsBox(const PATTERN_INFO* pPattern, FRAMED_BOX* pBox) {
    *pBox = {-1e9f, 1e9f, -1e9f, 1e9f};
    for (int i = 0; i < pPattern->Objects; i++) {
        const OBJECT_POSITION* pObj = &pPattern->pObjectInfo[i];
        int Shape = ObjectShape(pObj->ObjectType);
        float Reach = ObjectReach(pObj->ObjectType, pObj->Look);
        // a larger ball is drawn higher (BallRadiusFor)
        float Lift = Shape == SHAPE_BALL ? max(0.0f, 2.0f * (BallRadiusFor(pObj->Look) - BALL_RADIUS)) : 0.0f;
        pBox->Top = max(pBox->Top, pObj->Top[Shape] + Lift);
        pBox->Bottom = min(pBox->Bottom, pObj->Bottom[Shape]);
        pBox->Near = max(pBox->Near, pObj->Near + Reach);
        pBox->Far = min(pBox->Far, pObj->Far - Reach);
    }
}

void JugglersBox(const PATTERN_INFO* pPattern, FRAMED_BOX* pBox) {
    // the body, about the torso, in front of the juggler's place
    const float Back = -ShoulderPos[2] - JUGGLER_DEPTH, Front = -ShoulderPos[2] + JUGGLER_DEPTH;
    *pBox = {JUGGLER_TOP, FramedBottom(pPattern), Front, Back};
    if (pPattern == NULL || pPattern->Jugglers <= 1) return;
    // turned any way, somewhere within the body's reach of each place they take
    JUGGLER_PLACEMENT places[JS_MAX_JUGGLERS * FORMATION_SAMPLES];
    int n = FramedPlaces(pPattern, places, JS_MAX_JUGGLERS * FORMATION_SAMPLES);
    for (int i = 0; i < n; i++) {
        float z = places[i].z, Reach = ShoulderPos[2] + JUGGLER_DEPTH;
        pBox->Near = max(pBox->Near, z + Reach);
        pBox->Far = min(pBox->Far, z - Reach);
    }
}

void FramingCorners(const FRAMED_BOX* pBoxes, int Count, float TopAngle, float BottomAngle, float* pTopZ,
                    float* pTopY, float* pBottomZ, float* pBottomY) {
    // a point lies under the top edge of the view as far as y cos a - z sin a says
    float Highest = -1e30f, Lowest = 1e30f;
    for (int i = 0; i < Count; i++) {
        for (int k = 0; k < 2; k++) {
            float z = k == 0 ? pBoxes[i].Near : pBoxes[i].Far;
            float t = pBoxes[i].Top * cosf(TopAngle) - z * sinf(TopAngle);
            float b = pBoxes[i].Bottom * cosf(BottomAngle) - z * sinf(BottomAngle);
            if (t > Highest) {
                Highest = t;
                *pTopZ = z;
                *pTopY = pBoxes[i].Top;
            }
            if (b < Lowest) {
                Lowest = b;
                *pBottomZ = z;
                *pBottomY = pBoxes[i].Bottom;
            }
        }
    }
}

void ShadowOf(float Radius, float Height, float* pRadius, float* pAlpha) {
    // softer and wider the higher it is
    float h = Height > 0.0f ? Height : 0.0f;
    *pRadius = Radius * (1.0f + 0.08f * h);
    *pAlpha = 0.5f / (1.0f + 0.25f * h);
}

const float LegRadius[LEG_POINTS - 1] = {0.3f, 0.25f, 0.18f};
static const float FootHalf[3] = {0.1f, 0.03f, 0.38f};
static const float FootRadius[3] = {0.15f, 0.06f, 0.15f};

void FootStep(const PATTERN_INFO* pPattern, int Juggler, int Left, float Step[3]) {
    Step[0] = Step[1] = Step[2] = 0.0f;
    if (pPattern == NULL || !pPattern->Moves) return;
    // how fast it goes in its own frame, in units a beat
    const float d = 0.05f, t = pPattern->PlacedAt, beat = (float)pPattern->Jugglers;
    JUGGLER_PLACEMENT a = PlacementAt(pPattern, Juggler, t - d), b = PlacementAt(pPattern, Juggler, t + d);
    float vx = (b.x - a.x) / (2.0f * d) * beat, vz = (b.z - a.z) / (2.0f * d) * beat;
    float s = sinf(b.Facing * PI / 180.0f), c = cosf(b.Facing * PI / 180.0f);
    float lx = vx * c - vz * s, lz = vx * s + vz * c, speed = sqrtf(lx * lx + lz * lz);
    if (speed < 0.01f) return;
    // a foot goes forward lifted while the other is down and the body goes over it,
    // half a step either side of where it stands
    float phase = PI * (t - pPattern->BeatStart[Juggler]) / beat + (Left ? PI : 0.0f);
    float along = -0.5f * sinf(phase);
    Step[0] = lx * along;
    Step[2] = lz * along;
    Step[1] = min(0.4f, 0.15f * speed) * max(0.0f, cosf(phase));
}

int ClubStyle(int ObjectType, int Look) {
    return ObjectType == OBJECT_FISH ? CLUB_STYLE_FISH : Look == LOOK_SLIM ? CLUB_STYLE_SLIM : CLUB_STYLE_STANDARD;
}

static const float ClubBlack[4] = {0.07f, 0.07f, 0.07f, 1.0f};

const float* ClubPartColour(int Part, const float* Colour, const float* Alt, int Night) {
    if (Night) return Colour;
    switch (Part) {
        case CLUB_PART_ALT: return Alt;
        case CLUB_PART_SILVER: return HandleCol;
        case CLUB_PART_BLACK: return ClubBlack;
        case CLUB_PART_WHITE: return FishHandleCol;
        default: return Colour;
    }
}

float ClubPartSpecular(int Part) {
    return Part == CLUB_PART_SILVER ? 1.6f : Part == CLUB_PART_GLITTER ? 1.3f : Part == CLUB_PART_BLACK ? 0.5f : 1.0f;
}

float ClubPartShininess(int Part) {
    return Part == CLUB_PART_SILVER || Part == CLUB_PART_GLITTER ? 90.0f : 0.0f;
}

// Each style's outline as (z, radius) from the knob's end to the end cap's middle, closed at both ends,
// as drawn (the standard club's ClubProfile, with a knob), and where its knob, handle and body end
struct ClubOutline {
    const float (*Points)[2];
    int Count;
    float KnobEnd, HandleEnd, BodyEnd;
};
static const float StandardOutline[][2] = {
    {-1.4f, 0.0f}, {-1.4f, 0.075f}, {-1.36f, 0.09f}, {-1.3f, 0.085f}, {-1.26f, 0.065f},
    {-0.4f, 0.1f}, {0.35f, 0.34f}, {1.1f, 0.17f}, {1.1f, 0.0f}};
static const float SlimOutline[][2] = {
    {-1.4f, 0.0f}, {-1.4f, 0.075f}, {-1.36f, 0.09f}, {-1.3f, 0.085f}, {-1.26f, 0.06f},
    {-0.2f, 0.09f}, {0.45f, 0.27f}, {1.1f, 0.15f}, {1.1f, 0.0f}};
// measured from photos of fish clubs: a long thin handle, then a slender cone swelling into a ball
// at the body's middle and a cone back
static const float FishOutline[][2] = {
    {-1.45f, 0.0f}, {-1.45f, 0.001f}, {-1.38f, 0.09f}, {-1.29f, 0.062f}, {-1.27f, 0.058f},
    {-0.26f, 0.058f}, {-0.22f, 0.07f}, {0.05f, 0.105f}, {0.31f, 0.145f}, {0.37f, 0.24f}, {0.44f, 0.267f},
    {0.51f, 0.24f}, {0.57f, 0.145f}, {0.82f, 0.105f}, {1.06f, 0.07f}, {1.09f, 0.065f}, {1.09f, 0.0f}};
#define OUTLINE(o) o, (int)(sizeof(o) / sizeof(o[0]))
static const ClubOutline Outlines[CLUB_STYLES] = {
    {OUTLINE(StandardOutline), -1.26f, -0.4f, 1.03f},
    {OUTLINE(SlimOutline), -1.26f, -0.2f, 1.03f},
    {OUTLINE(FishOutline), -1.27f, -0.26f, 1.03f},
};

#define SPIRAL_TURNS 3.0f

// Which part of a decoration the surface at z along the club and angle a round it is, u through the body
static int DecorationPart(int Decoration, const ClubOutline& o, float z, float a) {
    const bool stripes = Decoration == DECORATION_STRIPES, single = Decoration == DECORATION_SINGLE;
    if (z < o.KnobEnd || z > o.BodyEnd)
        return single ? CLUB_PART_BODY : stripes ? CLUB_PART_WHITE : CLUB_PART_BLACK;
    if (z < o.HandleEnd)
        return single ? CLUB_PART_BODY : Decoration == DECORATION_WHITE_HANDLE ? CLUB_PART_WHITE : CLUB_PART_SILVER;
    const float u = (z - o.HandleEnd) / (o.BodyEnd - o.HandleEnd), turn = a / (2.0f * PI);
    switch (Decoration) {
        case DECORATION_STRIPES: return (int)(turn * 24.0f) % 2 ? CLUB_PART_SILVER : CLUB_PART_BODY;
        case DECORATION_BANDS: return u > 1.0f / 3.0f && u < 2.0f / 3.0f ? CLUB_PART_WHITE : CLUB_PART_BODY;
        case DECORATION_SPIRAL: {
            float f = turn + SPIRAL_TURNS * u;
            return f - floorf(f) < 0.3f ? CLUB_PART_ALT : CLUB_PART_BODY;
        }
        case DECORATION_GLITTER: return CLUB_PART_GLITTER;
        default: return CLUB_PART_BODY;
    }
}

struct ClubMeshData {
    std::vector<float> Vertices;
    std::vector<unsigned int> Indices[DECORATIONS][CLUB_PARTS];
    CLUB_MESH Mesh;
};

// Lathed with rings at the outline's points and the parts' ends, smooth between them but where the outline
// turns sharply (the ends); each segment of the outline has its own rings. The spiral has rings of its own,
// Step apart through the body and twisted round it as the spiral goes, so its edges run along them
static void BuildClubMeshPass(int Style, bool Spiral, ClubMeshData* d) {
    const int Round = Spiral ? 48 : 24;
    const float Step = 0.02f, Sharp = 0.75f;  // cos of the sharpest turn shaded smooth
    const ClubOutline& o = Outlines[Style];
    const float Cuts[] = {o.KnobEnd, o.HandleEnd, o.BodyEnd, o.HandleEnd + (o.BodyEnd - o.HandleEnd) / 3.0f,
                          o.HandleEnd + 2.0f * (o.BodyEnd - o.HandleEnd) / 3.0f};
    auto normal = [&](int k, float* n) {  // of segment k, outward: (radial, along)
        float dz = o.Points[k + 1][0] - o.Points[k][0], dr = o.Points[k + 1][1] - o.Points[k][1];
        float l = sqrtf(dz * dz + dr * dr) + 1e-9f;
        n[0] = dz / l;
        n[1] = -dr / l;
    };
    // the normal at end e (0 or 1) of segment k, shared with the next segment unless it turns sharply
    auto endNormal = [&](int k, int e, float* n) {
        float m[2];
        normal(k, n);
        int j = e ? k + 1 : k - 1;
        if (j < 0 || j > o.Count - 2) return;
        normal(j, m);
        if (n[0] * m[0] + n[1] * m[1] < Sharp) return;
        float x = n[0] + m[0], y = n[1] + m[1], l = sqrtf(x * x + y * y) + 1e-9f;
        n[0] = x / l;
        n[1] = y / l;
    };
    for (int k = 0; k + 1 < o.Count; k++) {
        const float z0 = o.Points[k][0], r0 = o.Points[k][1], z1 = o.Points[k + 1][0], r1 = o.Points[k + 1][1];
        std::vector<float> at;  // where the rings are through the segment, 0 to 1
        const bool body = Spiral && z0 < o.BodyEnd && z1 > o.HandleEnd;
        int steps = body ? max(1, (int)ceilf((z1 - z0) / Step)) : 1;
        for (int i = 0; i <= steps; i++) at.push_back((float)i / steps);
        if (z1 > z0)
            for (float c : Cuts)
                if (c > z0 && c < z1) at.push_back((c - z0) / (z1 - z0));
        std::sort(at.begin(), at.end());
        float n0[2], n1[2];
        endNormal(k, 0, n0);
        endNormal(k, 1, n1);
        const unsigned First = (unsigned)(d->Vertices.size() / 6);
        for (float t : at) {
            float z = z0 + t * (z1 - z0), r = r0 + t * (r1 - r0);
            float nr = n0[0] + t * (n1[0] - n0[0]), nz = n0[1] + t * (n1[1] - n0[1]), l = sqrtf(nr * nr + nz * nz) + 1e-9f;
            float u = min(1.0f, max(0.0f, (z - o.HandleEnd) / (o.BodyEnd - o.HandleEnd)));
            float twist = Spiral ? -2.0f * PI * SPIRAL_TURNS * u : 0.0f;
            for (int i = 0; i <= Round; i++) {
                float a = i * 2.0f * PI / Round + twist, c = cosf(a), s = sinf(a);
                const float v[6] = {r * c, r * s, z, nr / l * c, nr / l * s, nz / l};
                d->Vertices.insert(d->Vertices.end(), v, v + 6);
            }
        }
        for (int j = 0; j + 1 < (int)at.size(); j++) {
            float z = z0 + 0.5f * (at[j] + at[j + 1]) * (z1 - z0);
            for (int i = 0; i < Round; i++) {
                // round the club, then along it: facing out
                unsigned a = First + j * (Round + 1) + i, b = a + Round + 1;
                const unsigned Tri[6] = {a, a + 1, b, a + 1, b + 1, b};
                for (int Decoration = 0; Decoration < DECORATIONS; Decoration++) {
                    if ((Decoration == DECORATION_SPIRAL) != Spiral) continue;
                    float u = (z - o.HandleEnd) / (o.BodyEnd - o.HandleEnd), twist = Spiral ? -2.0f * PI * SPIRAL_TURNS * u : 0.0f;
                    std::vector<unsigned int>& Idx =
                        d->Indices[Decoration][DecorationPart(Decoration, o, z, (i + 0.5f) * 2.0f * PI / Round + twist)];
                    Idx.insert(Idx.end(), Tri, Tri + 6);
                }
            }
        }
    }
}

static void BuildClubMesh(int Style, ClubMeshData* d) {
    BuildClubMeshPass(Style, false, d);
    BuildClubMeshPass(Style, true, d);
    d->Mesh.Vertices = d->Vertices.data();
    d->Mesh.VertexCount = (int)(d->Vertices.size() / 6);
    for (int Decoration = 0; Decoration < DECORATIONS; Decoration++)
        for (int Part = 0; Part < CLUB_PARTS; Part++) {
            d->Mesh.Indices[Decoration][Part] = d->Indices[Decoration][Part].data();
            d->Mesh.IndexCount[Decoration][Part] = (int)d->Indices[Decoration][Part].size();
        }
}

const CLUB_MESH* GetClubMesh(int Style) {
    static ClubMeshData Meshes[CLUB_STYLES];
    static bool Built[CLUB_STYLES];
    if (Style < 0 || Style >= CLUB_STYLES) Style = CLUB_STYLE_STANDARD;
    if (!Built[Style]) {
        BuildClubMesh(Style, &Meshes[Style]);
        Built[Style] = true;
    }
    return &Meshes[Style].Mesh;
}

void LegPoints(float x, float HipY, float BodyZ, int Left, const float* pStep, POS Points[LEG_POINTS]) {
    // Left is the juggler's left, on +x as in DrawArm
    float side = Left ? 1.0f : -1.0f;
    float ankle = FLOOR_Y + LegRadius[2];
    float knee = (HipY + ankle) / 2.0f;
    memset(Points, 0, sizeof(POS) * LEG_POINTS);
    Points[0].x = x + side * HIP_HALF_WIDTH;
    Points[0].y = HipY;
    Points[0].z = BodyZ;
    Points[1].x = x + side * (HIP_HALF_WIDTH + 0.1f);
    Points[1].y = knee;
    Points[1].z = BodyZ + 0.15f;
    Points[2].x = x + side * (HIP_HALF_WIDTH + 0.15f);
    Points[2].y = ankle;
    Points[2].z = BodyZ;
    // the heel just behind the ankle
    Points[3].x = Points[2].x;
    Points[3].y = FLOOR_Y + FootHalf[1] + FootRadius[1];
    Points[3].z = BodyZ - LegRadius[2] + FootHalf[2] + FootRadius[2];
    if (pStep == NULL) return;
    // a step moves the foot, and the knee half as far
    for (int k = 1; k < LEG_POINTS; k++) {
        float share = k == 1 ? 0.5f : 1.0f;
        Points[k].x += share * pStep[0];
        Points[k].y += share * pStep[1];
        Points[k].z += share * pStep[2];
    }
}

void TangentCone(POS* p1, float* r1, POS* p2, float* r2) {
    float d[3] = {p2->x - p1->x, p2->y - p1->y, p2->z - p1->z};
    float len = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (len <= fabsf(*r1 - *r2)) return;
    float s = (*r1 - *r2) / len, c = sqrtf(1.0f - s * s);
    float k1 = *r1 * s / len, k2 = *r2 * s / len;
    p1->x += d[0] * k1; p1->y += d[1] * k1; p1->z += d[2] * k1;
    p2->x += d[0] * k2; p2->y += d[1] * k2; p2->z += d[2] * k2;
    *r1 *= c;
    *r2 *= c;
}

void RoundedBoxMesh(const float Half[3], const float Radius[3], float Data[ROUNDED_VERTICES * 6],
                    unsigned short Indices[ROUNDED_INDICES]) {
    // An ellipsoid split along its three seams and pulled apart into the corners: each
    // row and quarter of the columns is on one side, and the seams, where the side
    // changes, open into the flat faces between them
    const int Q = ROUNDED_QUARTER;
    const float step = 3.14159265f / (2 * Q);
    float* d = Data;
    for (int i = 0; i < ROUNDED_ROWS; i++) {
        int top = i > Q;
        float lat = (top ? i - Q - 1 : i - Q) * step;
        for (int j = 0; j < ROUNDED_COLUMNS; j++) {
            int quarter = j < ROUNDED_COLUMNS - 1 ? j / (Q + 1) : 0;
            float lon = (j < ROUNDED_COLUMNS - 1 ? quarter * Q + j % (Q + 1) : 0) * step;
            float side[3] = {quarter < 2 ? 1.0f : -1.0f, top ? 1.0f : -1.0f,
                             quarter == 0 || quarter == 3 ? 1.0f : -1.0f};
            float u[3] = {cosf(lat) * sinf(lon), sinf(lat), cosf(lat) * cosf(lon)};
            float n[3], len = 0.0f;
            for (int k = 0; k < 3; k++) {
                n[k] = u[k] / Radius[k];
                len += n[k] * n[k];
            }
            len = sqrtf(len);
            for (int k = 0; k < 3; k++) *d++ = Radius[k] * u[k] + side[k] * Half[k];
            for (int k = 0; k < 3; k++) *d++ = n[k] / len;
        }
    }
    unsigned short* p = Indices;
    for (int i = 0; i + 1 < ROUNDED_ROWS; i++)
        for (int j = 0; j + 1 < ROUNDED_COLUMNS; j++) {
            unsigned short v00 = i * ROUNDED_COLUMNS + j, v01 = v00 + 1;
            unsigned short v10 = v00 + ROUNDED_COLUMNS, v11 = v10 + 1;
            *p++ = v00; *p++ = v01; *p++ = v11;
            *p++ = v00; *p++ = v11; *p++ = v10;
        }
    // the flat bottom and top, between the corners the poles were pulled into
    for (int i = 0; i < ROUNDED_ROWS; i += ROUNDED_ROWS - 1) {
        unsigned short c[4];
        for (int q = 0; q < 4; q++) c[q] = i * ROUNDED_COLUMNS + q * (Q + 1);
        int up = i > 0;
        *p++ = c[0]; *p++ = c[up ? 1 : 2]; *p++ = c[up ? 2 : 1];
        *p++ = c[0]; *p++ = c[up ? 2 : 3]; *p++ = c[up ? 3 : 2];
    }
}

void TorsoMesh(float Height, float Data[ROUNDED_VERTICES * 6], unsigned short Indices[ROUNDED_INDICES]) {
    const float r = LegRadius[0];
    const float half[3] = {HIP_HALF_WIDTH, Height / 2.0f, 0.0f};
    const float radius[3] = {r, r, r};
    RoundedBoxMesh(half, radius, Data, Indices);
    for (int v = 0; v < ROUNDED_VERTICES; v++) Data[v * 6 + 1] += Height / 2.0f;
}

void FootMesh(float Data[ROUNDED_VERTICES * 6], unsigned short Indices[ROUNDED_INDICES]) {
    RoundedBoxMesh(FootHalf, FootRadius, Data, Indices);
}

void FitFormationInView(const PATTERN_INFO* pPattern, float FovDeg, float Aspect, float cy,
                        float* ey, float* ez) {
    int Juggler;
    // a juggler followed fills the view, the others beside them going out of it
    if (pPattern == NULL || pPattern->Jugglers <= 1 || (Followed(pPattern, &Juggler) && Juggler >= 0)) return;

    // Arm reach and the arc of the throws beyond a juggler's body
    const float reach = 4.0f;
    float halfWidth = 0.0f, nearZ = 0.0f;
    JUGGLER_PLACEMENT places[JS_MAX_JUGGLERS * FORMATION_SAMPLES];
    int n = FramedPlaces(pPattern, places, JS_MAX_JUGGLERS * FORMATION_SAMPLES);
    for (int i = 0; i < n; i++) {
        halfWidth = max(halfWidth, fabsf(places[i].x) + reach);
        nearZ = max(nearZ, places[i].z + reach);
    }

    // The height fit already frames a scene 3 deep around the origin; jugglers
    // nearer the camera than that push the eye back by the difference
    float tanHalf = tanf(FovDeg * PI / 360.0f) * (Aspect > 0.0f ? Aspect : 1.0f);
    float dist = sqrtf(*ez * *ez + (*ey - cy) * (*ey - cy));
    float need = max(halfWidth / tanHalf, dist) + max(0.0f, nearZ - 3.0f);
    if (need <= dist || dist <= 0.0f) return;

    float k = need / dist;
    *ey = cy + (*ey - cy) * k;
    *ez *= k;
}

const char* PatternText[] =
{
    "9b@(-2.5,0,-70,40)>(2.5,0,70)*2 1b@(1,0,10)>(-1,0,-10)",

    "3b@(1,-0.4)>(2,4.2)/(-2,1)3b@(-1.8,4.4)>(-2.1,0)",

    "7c@(-2,0,-20)>(1.2,0,-5)7c@(2,0,20)>(-1.2,0,5)",

    "3b@(-0.5,0)>(1.5,0) 3b@(0.5,0)>(-1.5,0) 3r@(-2.5,3,-90,80)>(2,1,90,30)"
    "3b@(0.5,0)>(-1.5,0) 3b@(-0.5,0)>(1.5,0) 3r@(2.5,3,90,80)>(-2,1,-90,30)",

    "5c@(2,1.9,10)>(-1,1,10)5c@(2,1.8,10)>(-0.5,1.6,10)/(5,-1)"
    "5c@(1.6,0.2,10)>(0,-1,10)/(9,-2)5c@(-2,1.9,-10)>(1,1,-10)"
    "5c@(-2,1.8,-10)>(0.5,1.6,-10)/(-5,-1)5@(-1.6,0.2,-10)>(0,-1,-10)/(-9,-2)",

    "3c@(-1.5,0,0)>(-1.5,1,0)3c@(1.5,-0.2,0)>(1.5,-0.1,0)3c@(0,-0.5,0)>(0,1,0)"
    "3@(-1.5,2,0)>(-1.5,-1,0)3@(1.5,0,0)>(1.5,1,0)3@(0,0,0)>(0,-0.5,0)",

    "9c@(-2.5,0,-70,40)>(2.5,0,70)*2 1c@(1,0,10)>(-1,0,-10)*0",

    "3c@(2,0.5,60,0)>(1.5,4,60,80)/(-6,-12)"
    "3c@(-2,0.5,-60,0)>(-1.5,4,-60,80)/(6,-12)",

    "3c@(-0.2,0)>(1,0)3c@(0.2,0)>(-1,0)3c@(-2.5,2,-85,30)>(2.5,2,85,40)*2 "
    "3@(0.2,0)>(-1,0) 3@(-0.2,0)>(1,0) 3@(2.5,2,85,30)>(-2.5,2,-85,40)*2",

    "3c@(-0.5,-0.5,20,-30)>(2.6,4.3,60,60)/(0,1)*1 "
    "3c@(1.6,5.6,60,80)>(-2.6,0,-80)*0",

    "5c@(-0.3,0,10)>(1.2,0,10) 5c@(0.3,0,-10)>(-1.2,0,-10)"
    "5c@(-0.3,0,10)>(1.2,0,10) 5c@(0.3,0,-10)>(-1.2,0,-10)"
    "5c@(-3,3.5,-65,80)>(3,2.5,65) 5c@(0.3,0,-10)>(-1.2,0,-10)"
    "5@(-0.3,0,10)>(1.2,0,10) 5@(0.3,0,-10)>(-1.2,0,-10)"
    "5@(-0.3,0,10)>(1.2,0,10)5@(3,3.5,65,80)>(-3,2.5,-65)"
};

const int PatternTextCount = sizeof(PatternText) / sizeof(PatternText[0]);


const float AltCols[][4] =
{
    {0.0f, 0.7f, 0.0f, 1.0f},
    {0.0f, 0.0f, 0.9f, 1.0f},
    {0.0f, 0.9f, 0.9f, 1.0f},
    {0.45f, 0.0f, 0.9f, 1.0f},
    {0.9f, 0.45f, 0.0f, 1.0f},
    {0.0f, 0.45f, 0.9f, 1.0f},
    {0.9f, 0.0f, 0.9f, 1.0f},
    {0.9f, 0.9f, 0.0f, 1.0f},
    {0.9f, 0.0f, 0.45f, 1.0f},
    {0.45f, 0.15f, 0.6f, 1.0f},
    {0.9f, 0.0f, 0.0f, 1.0f},
    {0.0f, 0.9f, 0.45f, 1.0f},
};

const int AltColsCount = sizeof(AltCols) / sizeof(AltCols[0]);


const float Cols[][4] =
{
    {0.9f, 0.0f, 0.0f, 1.0f},  /*  0 */
    {0.0f, 0.7f, 0.0f, 1.0f},  /*  1 */
    {0.04f, 0.08f, 1.0f, 1.0f}, /*  2: #0a14ff */
    {0.0f, 0.9f, 0.9f, 1.0f},  /*  3 */
    {0.9f, 0.0f, 0.9f, 1.0f},  /*  4 */
    {0.9f, 0.9f, 0.0f, 1.0f},  /*  5 */
    {0.9f, 0.45f, 0.0f, 1.0f}, /*  6 */
    {0.9f, 0.0f, 0.45f, 1.0f}, /*  7 */
    {0.45f, 0.9f, 0.0f, 1.0f}, /*  8 */
    {0.0f, 0.9f, 0.45f, 1.0f}, /*  9 */
    {0.45f, 0.0f, 0.9f, 1.0f}, /* 10 */
    {0.0f, 0.45f, 0.9f, 1.0f}, /* 11 */
};

const int ColsCount = sizeof(Cols) / sizeof(Cols[0]);

static int objectColouring = OBJECT_COLOURING_OBJECT;
#define MAX_SHOWN 630
static float shownColours[MAX_SHOWN][4];
static float shownAltColours[MAX_SHOWN][4];
static int shownCount = 0;

void SetObjectColouring(int mode) {
    objectColouring = mode == OBJECT_COLOURING_THROW || mode == OBJECT_COLOURING_THROWER ? mode
                                                                                            : OBJECT_COLOURING_OBJECT;
}
int GetObjectColouring(void) { return objectColouring; }

// One per throw value from 1 to 9; higher throws take the last. Keep in step with
// diagram.ts (VALUE_COLORS) and Diagram.swift (valueColors)
static const unsigned ValueColours[] = {0xF472B6, 0xA3A3A3, 0x60A5FA, 0x4ADE80, 0xFACC15,
                                        0xFB923C, 0xF87171, 0xC084FC, 0x2DD4BF};

unsigned ThrowValueRgb(float Beats) {
    const int Count = (int)(sizeof(ValueColours) / sizeof(ValueColours[0]));
    int Value = (int)lroundf(Beats);
    return ValueColours[(Value < 1 ? 1 : Value > Count ? Count : Value) - 1];
}

// The juggler's body tint with its colour brought out, so it reads on a small object
unsigned ThrowerRgb(int Juggler) {
    const float* Tint = JugglerTints[Juggler % (int)(sizeof(JugglerTints) / sizeof(JugglerTints[0]))];
    float Mean = (Tint[0] + Tint[1] + Tint[2]) / 3.0f, c[3], Top = 0.0f;
    unsigned Rgb = 0;
    int k;
    for (k = 0; k < 3; k++) {
        c[k] = Mean + (Tint[k] - Mean) * 2.5f;
        c[k] = c[k] < 0.0f ? 0.0f : c[k];
        Top = c[k] > Top ? c[k] : Top;
    }
    for (k = 0; k < 3; k++)
        Rgb = (Rgb << 8) | (unsigned)lroundf(c[k] * 0.9f / Top * 255.0f);
    return Rgb;
}

unsigned ThrowingHandRgb(int Hand) { return Hand == 0 ? 0xF87171 : 0x60A5FA; }

void SetShownColours(const unsigned* Rgb, int Count) {
    int i, k;
    shownCount = Count < MAX_SHOWN ? Count : MAX_SHOWN;
    for (i = 0; i < shownCount; i++) {
        for (k = 0; k < 3; k++) {
            shownColours[i][k] = (float)((Rgb[i] >> (16 - 8 * k)) & 0xFF) / 255.0f;
            shownAltColours[i][k] = shownColours[i][k] * 0.6f;
        }
        shownColours[i][3] = shownAltColours[i][3] = 1.0f;
    }
}

int HasShownColours(void) { return shownCount > 0; }

const float* ObjectColour(int i) { return i < shownCount ? shownColours[i] : Cols[i % ColsCount]; }
const float* ObjectAltColour(int i) { return i < shownCount ? shownAltColours[i] : AltCols[i % AltColsCount]; }
