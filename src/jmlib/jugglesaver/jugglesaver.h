/* Juggler3D, Copyright (c) 2005-2008 Brian Apps <brian@jugglesaver.co.uk>
 *
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * Copyright (C) Per Johan Groland 2025-2026
 *
 * Permission to use, copy, modify, distribute, and sell this software and its
 * documentation for any purpose is hereby granted without fee, provided that
 * the above copyright notice appear in all copies and that both that copyright
 * notice and this permission notice appear in supporting documentation.  No
 * representations are made about the suitability of this software for any
 * purpose.  It is provided "as is" without express or implied warranty.
 */

#ifndef JUGGLESAVER_H
#define JUGGLESAVER_H

#ifdef JMWIN
// required to compile when using MFC
#include "../../jmwin/src/stdafx.h"
#endif

// OpenGL headers
#include "gl_includes.h"
#include "gltrackball.h"

#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

#undef countof
#define countof(x) (sizeof((x))/sizeof((*x)))

#define DEFAULTS    \
    "*delay: 20000\n*showFPS: False\n*wireframe: False\n"

# define refresh_juggler3d 0
# define release_juggler3d 0

/* A selection of macros to make functions from math.h return single precision
 * numbers.  Arguably it's better to work at a higher precision and cast it
 * back but littering the code with casts makes it less readable -- without
 * the casts you can get tons of warnings from the compiler (particularily
 * MSVC which enables loss of precision warnings by default)
 */
#define cosf(a) (float)(cos((a)))
#define sinf(a) (float)(sin((a)))
#define tanf(a) (float)(tan((a)))
#define sqrtf(a) (float)(sqrt((a)))
#define powf(a, b) (float)(pow((a), (b)))

#undef max
#undef min

#define max(a, b) ((a) > (b) ? (a) : (b))
#define min(a, b) ((a) < (b) ? (a) : (b))

#define CARRY_TIME 0.56f
#ifndef PI
#define PI 3.14159265f
#endif

/******************************************************************************
 *
 * The code is broadly split into the following parts:
 *
 * In engine.cpp:
 *  - Engine.  The process of determining the position of the juggler and
 *        objects being juggled at an arbitrary point in time.  This is
 *        independent from any drawing code.
 *  - Sites.  The process of creating a random site swap pattern or parsing
 *        a Juggle Saver compatible siteswap for use by the engine.  For an
 *        introduction to juggling site swaps check out
 *         http://www.jugglingdb.com/
 * In render.c--
 *  - Rendering.  OpenGL drawing code that animates the juggler.
 *
 *****************************************************************************/


/*****************************************************************************
 *
 * Data structures
 *
 *****************************************************************************/

/* POS is used to represent the position of a hand when it catches or throws
 * an object; as well as the orientation of the object.  The rotation and
 * elevation are specified in degrees.  These angles are not normalised so that
 * it is possible to specify how the object spins and rotates as it is thrown
 * from the 'From' position to the 'To' position.
 *
 * Because this is the position of the hand some translation is required with
 * rings and clubs to get the centre of rotation position.
 */
typedef struct
{
    float x;
    float y;
    float z;
    float Rot;
    float Elev;
} POS;


/* An array of THROW_INFOs are configured with each entry corresponding to the
 * position in the site swap (In fact we double up odd length patterns to ensure
 * there is left/right symmetry).  It allows us to quickly determine where an
 * object and the hands are at a given time.  The information is specified in
 * terms of throws, and positions where throws aren't present (0's and 2's) are
 * simply ignored.
 *
 * TotalTime - The count of beats before this object is thrown again.  Typically
 *    this is the same as the weight of the throw but where an object is held it
 *    is longer.  e.g. the first throw of the site 64242.7. will be 10, 6 for
 *    throw and 4 (two 2's) for the carry.
 * TimeInAir - The weight of the throw.
 * PrevThrow - zero based index into array of THROW_INFOs of the previous throw.
 *     e.g. for the throw '8' in the site 345678..... the PrevThrow is 1
 *    (i.e. the 4)
 * FromPos, FromVelocity, ToPos, ToVelocity - The position and speeds at the
 *    start and end of the throw.  These are used to generate a spline while
 *    carrying an object and while moving the hand from a throw to a catch.
 * NextForHand - Number of beats before the hand that throws this object will
 *    throw another object.  This is always going to be at least 2.  When there
 *    are gaps in the pattern (0's) or holds (2's) NextForHand increases.
 * Slot - The beat the throw is made on (its index for a beat's first throw).
 * NextThrow - Index of the throw the object makes next, after any holds.
 * NextMember - Index of the next throw of the same multiplex, or -1.
 * CatchFrom - For a beat's first throw: the throw whose object the hand
 *    catches on that beat, or -1.
 *
 * Entries [0, ThrowLen) are one per beat: the throw the hand follows, the
 * beat's highest (a hold only when the hand throws nothing else).  The other
 * throws of a multiplex follow from ThrowLen.
 */
typedef struct
{
    int TotalTime;
    int TimeInAir;
    int PrevThrow;

    POS FromPos;
    POS FromVelocity;
    POS ToPos;
    POS ToVelocity;

    int NextForHand;

    int IsPass;       /* thrown to another juggler */
    float TwistSign;  /* ball twist direction when there are several jugglers */

    int Slot;
    int NextThrow;
    int NextMember;
    int CatchFrom;
    int GivenCatch;  /* the pattern gives where it is caught */
    float Spread;    /* how far SeparatePasses moved where it leaves the hand (a multiplex's members follow its first) */
} THROW_INFO;


/* OBJECT_POSITION works with the array of THROW_INFOs to allow us to determine
 * exactly where an object or hand is.
 *
 * TimeOffset - The total number of beats expired when the object was thrown.
 * ThrowIndex - The zero based index into the THROW_INFO array for the current
 *     throw.
 * ObjectType - One of the OBJECT_XX defines.
 * TotalTwist - Only relevant for OBJECT_BALL, this is the total amount the ball
 *     has twisted while in the air.  When segmented balls are drawn you see a
 *     spinning effect similar to what happens when you juggle beanbags.
 */
#define OBJECT_DEFAULT 0
#define OBJECT_BALL 1
#define OBJECT_CLUB 2
#define OBJECT_RING 3
#define OBJECT_FISH 5

typedef struct
{
    int TimeOffset;
    int ThrowIndex;
    float TotalTwist;
    int ObjectType;
} OBJECT_POSITION;


/* Passing: J jugglers share one interleaved site.  Slot s is thrown by hand
 * h = s mod 2J, which belongs to juggler h mod J on side h / J (side 0 is the
 * juggler's right hand, drawn at -x).  Times are in slots, so a juggler throws
 * every 2J slots and a throw of value t is a self when t mod J == 0.  With
 * J = 1 this is the plain siteswap. */
#define JS_MAX_JUGGLERS 8
#define JS_MAX_HANDS (2 * JS_MAX_JUGGLERS)
#define JS_MAX_MULTIPLEX 6  /* throws one hand makes at once, "[54]" */

/* How several jugglers (or one juggler's hands) share a site: a slot thrown by
 * hand h is thrown HandShift[h] slots later than its index, so hands can throw
 * at the same moment; Index[j] is how far juggler j's throws are re-indexed
 * (slot (k + Index[j]) * J + j holds its throw k). */
#define FORMATION_AUTO 0  /* facing pair, or a circle for three or more */
#define FORMATION_FEED 1  /* one juggler facing a line of the others */

typedef struct
{
    int Jugglers;
    int HandShift[JS_MAX_HANDS];
    int Index[JS_MAX_JUGGLERS];
    int Formation;
    int Feeder;  /* FORMATION_FEED: who feeds */
    int ByFlight;  /* hands given or jugglers moved: heights follow flights, not weights */
} PASSING_LAYOUT;

/* Where a juggler stands; Facing is the yaw in degrees (0 faces +z). */
typedef struct
{
    float x;
    float z;
    float Facing;
} JUGGLER_PLACEMENT;


/* PATTERN_INFO is the main structure that holds the information about a
 * juggling pattern.
 *
 * pThrowInfo is an array of ThrowLen elements that describes each throw in the
 *     pattern.
 * pObjectInfo gives the current position of all objects at a given instant.
 *     These values are updated as the pattern is animated.
 * Hands describes the current position of each hand (2 * Jugglers of them).
 * Throw and catch positions in pThrowInfo are in world space; Placement maps
 *     each juggler's own frame into it.
 * CarryTime is CARRY_TIME in slots.
 * MaxWeight is the maximum weight of the all throws in pThrowInfo.
 * Height and Alpha are parameters that describe how objects fall under the
 *     influence of gravity.  See SetHeightAndAlpha() for the gory details.
 */
typedef struct
{
    THROW_INFO* pThrowInfo;
    int ThrowLen;
    int Throws;  /* ThrowLen plus the other throws of multiplexes */

    OBJECT_POSITION* pObjectInfo;
    int Objects;

    OBJECT_POSITION Hands[JS_MAX_HANDS];
    int Jugglers;
    float CarryTime;
    int HandShift[JS_MAX_HANDS];
    int Formation;
    JUGGLER_PLACEMENT Placement[JS_MAX_JUGGLERS];

    int MaxWeight;

    float Height;
    float Alpha;

    int Styled;  /* throws placed by a JuggleMaster style (SetJugglingStyle) */
    int HoldsMove;  /* holds (2s) are throws of their own and the hand goes through their places */
    int ByFlight;  /* PASSING_LAYOUT.ByFlight: the notation gives hands or jugglers were moved */
    int KeepCrossing;  /* without ByFlight, whole-beat crossing passes keep right too (SeparatePasses) */
    int CatchSelf;  /* a hand catching a pass and a self together goes for the self (InitPatternInfoEx) */
} PATTERN_INFO;


/* EXT_SITE_INFO is used to initialise a PATTERN_INFO object using a Juggle
 * Saver compatible site swap.  These contain additional information about the
 * type of object thrown, the positions of throw and catch etc.
 * A parsed site has one entry per beat, the beat's highest throw, followed by
 * the other throws of its multiplexes, chained through NextMember.
 */
#define HAS_FROM_POS 1
#define HAS_TO_POS 2
#define HAS_SNATCH 4
#define HAS_SPINS 8

typedef struct
{
    unsigned Flags;
    int Weight;
    int ObjectType;
    POS FromPos;
    POS ToPos;
    float SnatchX;
    float SnatchY;
    int Spins;
    unsigned char FromFields;  /* which of x, y, Rot, Elev (bits 0-3) the pattern gave */
    unsigned char ToFields;
    int NextMember;  /* the next throw of the same multiplex, or -1 */
} EXT_SITE_INFO;


/* RENDER_STATE is used to co-ordinate the OpenGL rendering of the juggler and
 * objects:
 * pPattern - The pattern to be juggled
 * CameraElev - The elevation angle (in degrees) that the camera is looking
 *    along.  0 is horizontal and a +ve angle is looking down.  This value
 *    should be between -90 and +90.
 * AspectRatio - Window width to height ratio.
 * DLStart - The number for the first display list created, any others directly
 *    follow this.
 * Time - Animation time (in beats)
 * TranslateAngle - Cumulative translation (in degrees) for the juggling figure.
 * SpinAngle- Cumulative spin (in degrees) for the juggling figure.
 */

typedef struct
{
    PATTERN_INFO* pPattern;
    float CameraElev;
    float AspectRatio;
    int DLStart;

    float Time;
    float TranslateAngle;
    float SpinAngle;
    float orbitElevation;

    trackball_state *trackball;
    int button_down_p;

} RENDER_STATE;

/* JUGGLEMASTER_JUGGLER is used to keep coordinates for rendering the juggler
 * JuggleMaster style
 */
typedef struct
{
  float rx[6], ry[6];   // coordinates of the right arm
  float lx[6], ly[6];   // coordinates of the left arm
  float z[6];   // z coordinates for left and right arm
  float rad[6]; // radius of each joint
  float hx, hy, hz, hr; // coordinates of the head
} JUGGLEMASTER_JUGGLER;

/* JUGGLEMASTER_RENDER_STATE is used to transfer data from JuggleMaster to the JuggleSaver
 * rendering engine
 */
typedef struct
{
    float TranslateAngle;
    float SpinAngle;
    int DLStart; // display list
    int objectCount;
    POS objects[630];
    int objectTypes[630]; // 0 - ball, 1 - ring, 2 - club
    POS leftHand;
    POS rightHand;
    JUGGLEMASTER_JUGGLER juggler; // Data for drawing JuggleMaster juggler
    trackball_state *trackball;
    bool UseJMJuggler; // set to true to use JuggleMaster juggler for drawing
} JUGGLEMASTER_RENDER_STATE;

// engine.cpp
void GetHandPosition(PATTERN_INFO* pPattern, int RightHand, float Time, POS* pPos);
void GetHandPositionEx(PATTERN_INFO* pPattern, int Hand, float Time, POS* pPos);
int JugglerHand(const PATTERN_INFO* pPattern, int Juggler, int Side);
/* Whether a solo site is exactly one throw, without multiplex */
int IsOneThrow(const char* Site);
/* A time by which every hand and object has made its first throw */
float PatternStartTime(const PATTERN_INFO* pPattern);
/* How far apart the jugglers being fed stand: width 0 (narrowest) to
 * FEED_WIDTHS - 1 (widest); applies to patterns set up afterwards */
#define FEED_WIDTHS 6
#define FEED_WIDTH_DEFAULT 3  /* about 1.6 m */
void SetFeedWidth(int Width);
/* A JuggleMaster style for the patterns set up afterwards: Rows rows of
 * {catch x, catch y}{throw x, throw y} in JuggleMaster's units, one row a beat
 * for each juggler.  NULL or 0 rows keeps JuggleSaver's own throw positions;
 * otherwise the style replaces the positions a site gives. */
/* How much higher than usual the patterns set up afterwards throw (1 is usual;
 * a JuggleMaster pattern's height ratio over its default) */
void SetHeightScale(float Scale);
/* How much longer than usual one juggler carries objects in the patterns set up
 * afterwards (1 is usual; a JuggleMaster pattern's dwell ratio over its default) */
void SetDwellScale(float Scale);
#define JS_STYLE_MAX_ROWS 3000
void SetJugglingStyle(const signed char* Data, int Rows);
/* The JuggleMaster style that puts the hands where a solo site places its
 * throws, JuggleSaver's own positions for the throws it does not place: rows
 * written to Data (at most MaxRows), 0 for a site with several jugglers.  It
 * is SetJugglingStyle's inverse, to within a style unit. */
int JugglingStyleOf(const char* Site, signed char* Data, int MaxRows);
int GetFeedWidth(void);
float FeedWidthMetres(int Width);
void WorldToJuggler(const PATTERN_INFO* pPattern, int Juggler, const POS* pWorld, POS* pLocal);
void GetObjectPosition(PATTERN_INFO* pPattern, int Obj, float Time, float HandleLen, POS* pPos);
void ReleasePatternInfo(PATTERN_INFO* pPattern);
char* GetCurrentSite();
EXT_SITE_INFO* ParsePattern(const char* Site, int* pLen);
EXT_SITE_INFO* ParsePatternEx(const char* Site, int* pLen, PASSING_LAYOUT* pLayout);
void InitPatternInfo(PATTERN_INFO* pPattern, const int* Site, const EXT_SITE_INFO* pExtInfo, int Len);
void InitPatternInfoEx(PATTERN_INFO* pPattern, const int* Site, const EXT_SITE_INFO* pExtInfo, int Len,
    const PASSING_LAYOUT* pLayout);
int* Generate(int Len, int MaxWeight, int ObjCount);

// render.cpp
void InitGLSettings(RENDER_STATE* pState, int WireFrame);
void ResizeGL(RENDER_STATE* pState, int w, int h);
void Zoom(RENDER_STATE* pState, float zoom);
void SetCameraOffset(RENDER_STATE* pState, float deltaX_, float deltaY_);
void ResetZoom(RENDER_STATE* pState);
void MoveCamera(RENDER_STATE* pState, float deltaX_, float deltaY_);
void DrawGLScene(RENDER_STATE* pState);
void JMDrawGLScene(JUGGLEMASTER_RENDER_STATE* jmState, RENDER_STATE* jsState);

// render.cpp -> move to engine.cpp?
void SetPattern(RENDER_STATE* pState, char* pattern);
void UpdatePattern(RENDER_STATE* pState, int MinBalls, int MaxBalls, int MinHeightInc, int MaxHeightInc);

// JuggleMaster needs extra zoom for the camera
void SetCameraExtraZoom(float f);
float GetCameraExtraZoom(void);

#ifdef __cplusplus
}
#endif

#endif // JUGGLESAVER_H
