/*
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * Copyright (c) Per Johan Groland 2025-2026
 *
 * Common definitions for JuggleSaver rendering (Legacy and Shader paths)
 */

#ifndef JM_RENDER_COMMON_H
#define JM_RENDER_COMMON_H

#include "jugglesaver.h"

#ifdef __cplusplus
extern "C" {
#endif

// Display List IDs (Legacy) / IDs for logic (Shared)
#define DL_BALL 0
#define DL_RING 1
#define DL_TORSO 2
#define DL_FOREARM 3
#define DL_UPPERARM 4
#define DL_RING_FRONT 5   // LOOK_TWO_TONE: the sides and one face,
#define DL_RING_BACK 6    // and the other
#define DL_COUNT 7

// Juggle Saver Patterns
extern const char* PatternText[];
extern const int PatternTextCount; // sizeof is unavailable on an extern array

// Shared lighting and material constants
extern const float LightPos[4];
extern const float LightDiff[4];
extern const float LightAmb[4];
extern const float SpecCol[4];
extern const float BodyCol[4];
extern const float HandleCol[4];
extern const float FishHandleCol[4];
// The arm, in the juggler's frame: shoulder at (+-x, y, -z), upper and lower
// arm lengths (engine.cpp, which keeps held objects against it)
extern const float ShoulderPos[3];
extern const float UArmLen;
extern const float LArmLen;
// How an arm turns to reach a hand x across, y up and dz in front of its shoulder, Out the shoulder's
// side (1 or -1): about the vertical (radians), and the roll (degrees) that sets where the elbow
// points, down and out while the hand is in front, out and back while it is beside or behind the body
void ArmTurn(float x, float y, float dz, float Out, float* pYaw, float* pRoll);

// The clubs' shapes: a club, a slim club (LOOK_SLIM) and a fish (OBJECT_FISH)
#define CLUB_STYLE_STANDARD 0
#define CLUB_STYLE_SLIM 1
#define CLUB_STYLE_FISH 2
#define CLUB_STYLES 3
int ClubStyle(int ObjectType, int Look);

// The colours a club's decoration (DECORATION_XX) is made of
#define CLUB_PART_BODY 0     // the club's colour
#define CLUB_PART_ALT 1      // its second colour
#define CLUB_PART_SILVER 2
#define CLUB_PART_BLACK 3
#define CLUB_PART_WHITE 4
#define CLUB_PART_GLITTER 5  // the club's colour, glittering
#define CLUB_PARTS 6
// A part's colour for a club in Colour and Alt, and how shiny it is (times the usual specular, and the
// shininess, 0 for the usual); on the night stage a light-up club is all in its colour
const float* ClubPartColour(int Part, const float* Colour, const float* Alt, int Night);
float ClubPartSpecular(int Part);
float ClubPartShininess(int Part);

// A club of a style lathed round its length, as drawn with HandleLen 1 (the handle's end on -z):
// positions and normals, 6 floats a vertex, and the triangles of each decoration's parts. The parts
// along it are the knob, the handle, the body and the end cap; engine.cpp's ClubProfile is the
// standard club's outline without the knob
typedef struct
{
    const float* Vertices;
    int VertexCount;
    const unsigned int* Indices[DECORATIONS][CLUB_PARTS];
    int IndexCount[DECORATIONS][CLUB_PARTS];
} CLUB_MESH;
const CLUB_MESH* GetClubMesh(int Style);

// Body colour of a juggler: BodyCol unless several jugglers are told apart by tint
const float* JugglerBodyColour(int Jugglers, int Juggler);
void SetColourJugglers(int on);
int GetColourJugglers(void);

// The floor (at FLOOR_Y), the shadows on it and the legs: each off (SCENE_OFF), on
// (SCENE_ON) or, by default, on for a pattern that bounces on the floor (SCENE_AUTO)
#define SCENE_OFF 0
#define SCENE_ON 1
#define SCENE_AUTO 2
void SetFloor(int mode);
int GetFloor(void);
void SetShadows(int mode);
int GetShadows(void);
void SetLegs(int mode);
int GetLegs(void);
// Whether they show for a pattern (NULL for a JuggleMaster one, which never bounces)
int ShowsFloor(const PATTERN_INFO* pPattern);
int ShowsShadows(const PATTERN_INFO* pPattern);
int ShowsLegs(const PATTERN_INFO* pPattern);
extern const float FloorCol[4];

void SetHands(int on);
int ShowsHands(void);

// What the scene stands in: black with no rim light (STAGE_PLAIN, the default), a
// studio with a backdrop, a pool of light on the floor and rim-lit figures and objects
// (STAGE_STUDIO), or a night stage where the objects glow, light what is near them and
// leave trails (STAGE_NIGHT).  The rest are places with their own ground: a sports hall
// with a basketball court on the floor (STAGE_HALL), a theatre's stage in front of a
// curtain (STAGE_THEATRE) and a park (STAGE_PARK).  Shader renderer only.
#define STAGE_PLAIN 0
#define STAGE_STUDIO 1
#define STAGE_NIGHT 2
#define STAGE_HALL 3
#define STAGE_THEATRE 4
#define STAGE_PARK 5
void SetStage(int stage);
int GetStage(void);
// Whether the stage is a place: there the floor, the shadows and the legs show when left
// on SCENE_AUTO, as nobody floats above a real floor
int StageIsPlace(void);
// A dotted line along each object's path, the part done in its own colour (FLIGHT_PATH): none
// (TRAILS_OFF), its flight while in the air (TRAILS_AIR) or its whole throw, through the hand to
// its next one (TRAILS_FULL)
#define TRAILS_OFF 0
#define TRAILS_AIR 1
#define TRAILS_FULL 2
void SetTrails(int mode);
int GetTrails(void);
// Moves the eye and the point it looks at (both at x 0) together by Right and Up along the
// view's right and up, so the scene slides across the screen without turning
void PanLookAt(float Right, float Up, float Eye[3], float Target[3]);
// The height the view shows at the point it looks at, kept by the renderer as it frames the
// camera: a pan by a fraction of the screen height moves that fraction of it
void SetViewHeight(float Height);
float GetViewHeight(void);
// Eases the framing (the eye's height and distance, and the height it looks at) from where it was
// to where it is wanted over a second or so, when the pattern changes without a cut; EaseFraming
// takes the framing wanted each frame and gives the one to use
void StartFramingEase(void);
void EaseFraming(float* EyeY, float* EyeZ, float* CentreY);
// Where the camera is drawn from: turned Spin round the vertical through the middle of the framed
// boxes' depth (Pivot) and raised Elev (degrees), with the extra zoom and the pan, looking at the
// fixed centre (SetCameraCentre) as far as Fixed goes from 0 to 1, and with a follow, at FollowX,
// FollowZ in the world, turned with the juggler followed by FollowFacing
typedef struct {
    float Spin, Elev, Zoom, PanX, PanY, Fixed, Pivot;
    float FollowX, FollowZ, FollowFacing;
    float Shift;  // the part of Zoom a tour adds
} CAMERA_VIEW;
// Brings the eye and the height it looks at down to the hands as a tour zooms in
void CloseUp(float* EyeY, float* CentreY, const CAMERA_VIEW* pView);
// The camera to draw from now, framing Boxes: the state's spin, elevation, extra zoom and pan, with
// what a tour adds to the zoom and the follow of the pattern's jugglers (NULL for a JuggleMaster
// pattern), eased from the camera drawn last while a change of camera eases in. Drawn when a frame is
// drawn from it, which the next ease starts from; the camera placed between frames is not
void ShownCamera(const PATTERN_INFO* pPattern, const FRAMED_BOX Boxes[2], float Spin, float Elev, float Zoom,
                 float PanX, float PanY, int Drawn, CAMERA_VIEW* pView);
// Eases the framing the camera's view gives (the eye's height and distance and the height it looks at)
// along with the rest of it, after ShownCamera
void EaseCameraFraming(float* EyeY, float* EyeZ, float* CentreY, int Drawn);
// Has the camera ease over Duration seconds from where it is drawn now to wherever the state puts it next
void StartCameraEase(float Duration);
int CameraEasing(void);
// A new pattern cuts to its camera: a change asked for before it is drawn is not eased into
void CutCamera(void);
// What a camera tour adds to the extra zoom
void SetCameraZoomShift(float Shift);
// Whom the camera follows: CAMERA_FOLLOW_OFF, the middle of the jugglers where they are now
// (CAMERA_FOLLOW_ALL), or a juggler (CAMERA_FOLLOW_JUGGLER + the juggler), turning with them;
// a pattern without that juggler is framed as with none
#define CAMERA_FOLLOW_OFF 0
#define CAMERA_FOLLOW_ALL 1
#define CAMERA_FOLLOW_JUGGLER 2
void SetCameraFollow(int Follow);
int GetCameraFollow(void);
// The places the camera frames the jugglers in: all they take through the pattern, where they
// are now about their middle when it follows them all, or none (one juggler, as in a solo) when
// it follows one
int FramedPlaces(const PATTERN_INFO* pPattern, JUGGLER_PLACEMENT* pPlaces, int Max);
// With a follow, the objects' box as deep as the jugglers' (JugglersBox), which is about whom
// it follows
void FollowedObjectsBox(const PATTERN_INFO* pPattern, const FRAMED_BOX* pJugglers, FRAMED_BOX* pBox);
// Beyond the far plane, so the floor reaches the horizon the camera sees
#define FLOOR_RADIUS 500.0f
// The shadow under an object, about its size (a ball's radius is 0.34)
#define OBJECT_SHADOW_RADIUS 0.45f
// The lowest point of the juggler the camera frames: the floor when the legs show
// or the pattern bounces on it, else the hips
float FramedBottom(const PATTERN_INFO* pPattern);
// The top of the juggler's head, and how far the body goes in front of and behind
// the torso
#define JUGGLER_TOP 3.7f
#define JUGGLER_DEPTH 0.5f
// What the camera frames: what the objects of a pattern reach, drawn as they are
// now, and the jugglers (NULL for a JuggleMaster pattern)
void ObjectsBox(const PATTERN_INFO* pPattern, FRAMED_BOX* pBox);
void JugglersBox(const PATTERN_INFO* pPattern, FRAMED_BOX* pBox);
// The corners of the boxes that touch the top and bottom edges of a view whose
// edges look down at TopAngle and BottomAngle (radians)
void FramingCorners(const FRAMED_BOX* pBoxes, int Count, float TopAngle, float BottomAngle, float* pTopZ,
                    float* pTopY, float* pBottomZ, float* pBottomY);
// A shadow on the floor under something of the given radius Height above it
void ShadowOf(float Radius, float Height, float* pRadius, float* pAlpha);
// The shadow under a juggler: its radius across and its alpha
#define BODY_SHADOW_RADIUS 1.3f
#define BODY_SHADOW_DEPTH 0.7f
#define BODY_SHADOW_ALPHA 0.45f

// The legs of a juggler whose torso ends at (x, HipY, BodyZ) in the juggler's
// frame: hip, knee and ankle, with the leg's radius at each (a ball there, and the
// leg tapers from one to the next), and the middle of the foot (FootMesh) below;
// pStep (or NULL) moves the foot (FootStep)
#define LEG_POINTS 4
#define HIP_HALF_WIDTH 0.45f
extern const float LegRadius[LEG_POINTS - 1];
void LegPoints(float x, float HipY, float BodyZ, int Left, const float* pStep, POS Points[LEG_POINTS]);
// Where a walking juggler's foot is from where it stands (x, lifted, z in the juggler's
// frame) when the jugglers were last placed (PlaceJugglers): a step a beat, as long as
// they go in it; none for a juggler standing still
void FootStep(const PATTERN_INFO* pPattern, int Juggler, int Left, float Step[3]);
// Moves the ends of a cone from balls of radius *r1 at *p1 and *r2 at *p2 to where it
// touches them, so that it joins them without an edge
void TangentCone(POS* p1, float* r1, POS* p2, float* r2);

// A box Half[] in half-size round (0, 0, 0), rounded along its edges by an ellipsoid of
// the given radii.  Each vertex is a position and a normal; the triangles face out
// counter-clockwise.
#define ROUNDED_QUARTER 6
#define ROUNDED_ROWS (2 * ROUNDED_QUARTER + 2)
#define ROUNDED_COLUMNS (4 * ROUNDED_QUARTER + 5)
#define ROUNDED_VERTICES (ROUNDED_ROWS * ROUNDED_COLUMNS)
#define ROUNDED_INDICES ((ROUNDED_ROWS - 1) * (ROUNDED_COLUMNS - 1) * 6 + 12)
void RoundedBoxMesh(const float Half[3], const float Radius[3], float Data[ROUNDED_VERTICES * 6],
                    unsigned short Indices[ROUNDED_INDICES]);
// The torso of a juggler whose hips are at (0, 0, 0): a slab as wide as the hips and
// Height high, rounded along its edges like the hip and shoulder bars it joins
void TorsoMesh(float Height, float Data[ROUNDED_VERTICES * 6], unsigned short Indices[ROUNDED_INDICES]);
// A foot round its middle: flat, wider than the ankle, the toe towards +z
void FootMesh(float Data[ROUNDED_VERTICES * 6], unsigned short Indices[ROUNDED_INDICES]);

// Moves the eye (0, ey, ez), looking at (0, cy, 0), back along its line of sight
// until a formation of several jugglers fits the width; no-op for one juggler
void FitFormationInView(const PATTERN_INFO* pPattern, float FovDeg, float Aspect, float cy,
                        float* ey, float* ez);

// Color arrays
extern const float AltCols[][4];
extern const int AltColsCount;

extern const float Cols[][4];
extern const int ColsCount;

// What colours the objects: each its own (Cols and AltCols), the value of its
// throw, or the juggler who throws it (for one juggler, the hand). A throw's colour shows from the catch
// that leads to it, so a held object has the colour of the throw it makes next.
#define OBJECT_COLOURING_OBJECT 0
#define OBJECT_COLOURING_THROW 1
#define OBJECT_COLOURING_THROWER 2
void SetObjectColouring(int mode);
int GetObjectColouring(void);
// 0xRRGGBB for a throw of this many beats (the diagrams' colours) and for a juggler
unsigned ThrowValueRgb(float Beats);
unsigned ThrowerRgb(int Juggler);
// 0xRRGGBB for the right (0) or left (1) hand, telling one juggler's throws apart
unsigned ThrowingHandRgb(int Hand);
// The colours objects 0 to Count - 1 are drawn in this frame, 0xRRGGBB, for any
// colouring but the objects' own; Count 0 goes back to Cols
void SetShownColours(const unsigned* Rgb, int Count);
int HasShownColours(void);
// Object i's colour, and the second colour of a ball's stripes
const float* ObjectColour(int i);
const float* ObjectAltColour(int i);

#ifdef __cplusplus
}
#endif

#endif // JM_RENDER_COMMON_H
