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
/* Where the jugglers stand: about 1 m below the hands (a unit is about 0.21 m) */
#define FLOOR_Y (-4.8f)
/* Where a bouncing object's centre turns: a ball's radius above the floor */
#define BOUNCE_Y (FLOOR_Y + 0.34f)
/* How much of its speed a ball keeps in a bounce: a good silicone bounce ball */
#define BOUNCE_RESTITUTION 0.9f
#define JS_MAX_BOUNCES 4    /* bounces of one throw, "4BBBB" */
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

/* An object's flight from its throw to its catch (or on through the hand to its next throw) at Points
 * moments evenly apart, and how much of it (0 to 1) is done; no points while there is none */
#define FLIGHT_SAMPLES 64
typedef struct
{
    int Points;
    float Done;
    POS At[FLIGHT_SAMPLES];
} FLIGHT_PATH;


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
    int Pancake;  /* ring released flat and flipped about a diameter */
    int GivenCatch;  /* the pattern gives where it is caught */
    float Spread;    /* how far SeparatePasses moved where it leaves the hand (a multiplex's members follow its first) */
    int Behind;      /* thrown from behind the back: the hand goes round the body to throw, and back */
    float ForwardX;  /* behind the back: the way it goes forward (a pass, towards its catch), slowly */
    float ForwardZ;  /* at first, so that it rises behind the back and comes over the shoulder: */
    float Ease;      /* as its time in the air to this power; or a pass, after Wait of it, at a speed */
    float Wait;      /* that grows over Ramp of it, and then stays (BehindForward) */
    float Ramp;
    int Bounces;      /* times it bounces on the floor on the way, 0 for none (as juggled: */
    int BounceStyle;  /* BOUNCE_LIFT etc.; the flight time may not allow what the site asks) */
    float BounceAt[JS_MAX_BOUNCES];  /* when it bounces, in slots after the throw */
    float BounceUp[JS_MAX_BOUNCES];  /* its upward speed after each bounce */
} THROW_INFO;


/* OBJECT_POSITION works with the array of THROW_INFOs to allow us to determine
 * exactly where an object or hand is.
 *
 * TimeOffset - The total number of beats expired when the object was thrown.
 * ThrowIndex - The zero based index into the THROW_INFO array for the current
 *     throw.
 * ObjectType - One of the OBJECT_XX defines.
 * Look - One of the LOOK_XX defines.
 * Decoration - One of the DECORATION_XX defines, for a club or a fish.
 * TotalTwist - Only relevant for OBJECT_BALL, this is the total amount the ball
 *     has twisted while in the air.  When segmented balls are drawn you see a
 *     spinning effect similar to what happens when you juggle beanbags.
 * Top, Bottom - The highest and lowest the object reaches in the pattern,
 *     drawn as each shape (SHAPE_XX), whatever its ObjectType becomes.
 * Near, Far - The nearest to the front and furthest back its position goes.
 */
#define OBJECT_DEFAULT 0
#define OBJECT_BALL 1
#define OBJECT_CLUB 2
#define OBJECT_RING 3
#define OBJECT_FISH 5

/* How an object of a type looks (OBJECT_POSITION's Look): only the drawing, not how it moves */
#define LOOK_STANDARD 0  /* a ball all in its colour */
#define LOOK_BEANBAG 1   /* a ball in panels of its two colours */
#define LOOK_STAGE 2     /* a larger glossy ball */
#define LOOK_SILICONE 3  /* a smaller glossy ball, as a bounce pattern bounces */
#define LOOK_SLIM 4      /* a slimmer club with a longer neck */
#define LOOK_TWO_TONE 5  /* a ring with a face in each of its colours */

/* How a club or a fish is decorated (OBJECT_POSITION's Decoration; ClubPart) */
#define DECORATION_STANDARD 0      /* a plain body, a silver handle, a black knob and end cap */
#define DECORATION_WHITE_HANDLE 1  /* the same with a white handle */
#define DECORATION_STRIPES 2       /* silver stripes down the body, a white knob and end cap */
#define DECORATION_BANDS 3         /* the body in three bands, the middle one white */
#define DECORATION_SINGLE 4        /* all in its colour */
#define DECORATION_SPIRAL 5        /* a spiral of tape in its second colour round the body */
#define DECORATION_GLITTER 6       /* a glittering body */
#define DECORATIONS 7

#define SHAPE_BALL 0
#define SHAPE_CLUB 1  /* a club or a fish */
#define SHAPE_RING 2
#define SHAPES 3

typedef struct
{
    int TimeOffset;
    int ThrowIndex;
    float TotalTwist;
    int ObjectType;
    int Look;
    int Decoration;
    float Top[SHAPES];
    float Bottom[SHAPES];
    float Near;
    float Far;
} OBJECT_POSITION;

/* A box a view frames: from Bottom up to Top, and from Far (back, -z) to Near */
typedef struct
{
    float Top;
    float Bottom;
    float Near;
    float Far;
} FRAMED_BOX;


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
/* Where the jugglers stand.  A pattern can name its formation after its throws
 * ("<3p 3|3p 3|3p 3> @line", see formation.cpp); juggler 1 is the pattern's first. */
#define FORMATION_AUTO 0  /* facing pair, or a circle for three or more */
#define FORMATION_FEED 1  /* one juggler facing a line of the others */
#define FORMATION_CIRCLE 2  /* a circle facing its centre */
#define FORMATION_LINE 3  /* a file each way facing the other: 1 and 2 face each other, 3 stands
                           * behind 1, 4 behind 2, and so on */
#define FORMATION_Y 4  /* 1 at the fork facing the last two, who stand apart; the rest behind 1 */
#define FORMATION_W 5  /* a zigzag, each juggler facing the next across it */
#define FORMATION_BACK_TO_BACK 6  /* a ring facing out */
#define FORMATION_SIDE_BY_SIDE 7  /* a row facing the same way, 1 on the left */
#define FORMATION_BODY 8  /* Juggling Lab's body positions (Track) */
#define FORMATION_WEAVE 9  /* 1 feeds the other three, who weave a figure of eight in front: the
                            * feeder's passes go right, middle, left, middle in turn */

/* Where a juggler stands; Facing is the yaw in degrees (0 faces +z). */
typedef struct
{
    float x;
    float z;
    float Facing;
} JUGGLER_PLACEMENT;

/* Where each juggler stands on given beats of their own, in between moving
 * smoothly from one to the next; after Beats beats the keys repeat.  A juggler
 * without keys stands where the formation would place them. */
#define JS_MAX_KEYS 32
typedef struct
{
    float Beat;
    JUGGLER_PLACEMENT Place;
} JUGGLER_KEY;

typedef struct
{
    int Keys[JS_MAX_JUGGLERS];
    int Beats[JS_MAX_JUGGLERS];
    JUGGLER_KEY Key[JS_MAX_JUGGLERS][JS_MAX_KEYS];
} JUGGLER_TRACK;

typedef struct
{
    int Jugglers;
    int HandShift[JS_MAX_HANDS];
    int Index[JS_MAX_JUGGLERS];
    int Formation;
    int Feeder;  /* FORMATION_FEED: who feeds */
    int ByFlight;  /* hands given or jugglers moved: heights follow flights, not weights */
    JUGGLER_TRACK Track;  /* FORMATION_BODY */
} PASSING_LAYOUT;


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
    JUGGLER_PLACEMENT Placement[JS_MAX_JUGGLERS];  /* where each juggler is now (PlaceJugglers) */
    int Moves;  /* the jugglers move: Track says where they are when */
    JUGGLER_TRACK Track;
    float BeatStart[JS_MAX_JUGGLERS];  /* when each juggler's first beat is, for Track */
    THROW_INFO* pLocalInfo;  /* moving: pThrowInfo in the frames of the jugglers who throw and catch */
    int LocalReady;  /* pLocalInfo is up to date */
    float PlacedAt;  /* the time PlaceJugglers last placed them for */

    int MaxWeight;

    float Height;
    float Alpha;
    float Tempo;  /* beats a second compared with the usual: a bounce pattern's height scale keeps the gravity */

    int Styled;  /* throws placed by a JuggleMaster style (SetJugglingStyle) */
    int Bounces;  /* some throw bounces on the floor, which the view then shows */
    int HoldsMove;  /* holds (2s) are throws of their own and the hand goes through their places */
    int ByFlight;  /* PASSING_LAYOUT.ByFlight: the notation gives hands or jugglers were moved */
    int KeepCrossing;  /* without ByFlight, whole-beat crossing passes keep right too (SeparatePasses) */
    int CatchSelf;  /* a hand catching a pass and a self together goes for the self (InitPatternInfoEx) */

    /* Taking over from another pattern (BlendFrom): for BlendSlots from BlendStart the objects and
     * hands are drawn off by what is left of their offsets from where the other had them */
    float BlendStart;
    float BlendSlots;
    POS* pBlendObjects;
    POS BlendHands[JS_MAX_HANDS];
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
#define HAS_BOUNCE 16
#define HAS_PANCAKE 64
#define HAS_BEHIND 32  /* thrown from behind the back ("3~") */

/* How a bounce throw meets the floor, as in Juggling Lab: lift (thrown up or
 * dropped, caught rising), force (thrown down, caught rising), and their
 * hyper forms, caught falling after the last bounce */
#define BOUNCE_LIFT 0
#define BOUNCE_FORCE 1
#define BOUNCE_HYPERLIFT 2
#define BOUNCE_HYPERFORCE 3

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
    int Bounces;      /* times it bounces on the floor (HAS_BOUNCE), 0 for a throw */
    int BounceStyle;  /* BOUNCE_LIFT etc. */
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
    int objectTypes[630]; // OBJECT_XX
    int objectLooks[630]; // LOOK_XX
    int objectDecorations[630]; // DECORATION_XX
    POS leftHand;
    POS rightHand;
    JUGGLEMASTER_JUGGLER juggler; // Data for drawing JuggleMaster juggler
    trackball_state *trackball;
    bool UseJMJuggler; // set to true to use JuggleMaster juggler for drawing
    FRAMED_BOX Objects; // what the objects reach in the pattern
    const FLIGHT_PATH* paths; // each object's flight while the trails show (objectCount of them), else NULL
} JUGGLEMASTER_RENDER_STATE;

// engine.cpp
void GetHandPosition(PATTERN_INFO* pPattern, int RightHand, float Time, POS* pPos);
void GetHandPositionEx(PATTERN_INFO* pPattern, int Hand, float Time, POS* pPos);
int JugglerHand(const PATTERN_INFO* pPattern, int Juggler, int Side);
/* Whether a solo site is exactly one throw, without multiplex */
int IsOneThrow(const char* Site);
/* Where each beat of a site starts in it (at most Max), as ParseSite reads it: the
 * number of beats, -1 when it is not a site */
int SiteBeatStarts(const char* Site, int* pStarts, int Max);
/* A site's beats as ParseSite reads them (multiplexes' other throws after the beats, linked by
 * NextMember), where each starts (at most Max), and the jugglers of a "J<n>:" site; NULL when it is
 * not a site.  The caller frees it. */
EXT_SITE_INFO* ReadSiteBeats(const char* Site, int* pLen, int* pJugglers, int* pStarts, int Max);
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
/* The rows SetJugglingStyle set (at most MaxRows of them to Data): how many, 0 for none */
int GetJugglingStyle(signed char* Data, int MaxRows);
/* The JuggleMaster style that puts the hands where a solo site places its
 * throws, JuggleSaver's own positions for the throws it does not place: rows
 * written to Data (at most MaxRows), 0 for a site with several jugglers.  It
 * is SetJugglingStyle's inverse, to within a style unit. */
int JugglingStyleOf(const char* Site, signed char* Data, int MaxRows);
int GetFeedWidth(void);
float FeedWidthMetres(int Width);
void WorldToJuggler(const PATTERN_INFO* pPattern, int Juggler, const POS* pWorld, POS* pLocal);
void JugglerToWorld(const PATTERN_INFO* pPattern, int Juggler, POS* pPos);
/* Where a juggler is at Time, and Placement set to where each is at Time */
JUGGLER_PLACEMENT PlacementAt(const PATTERN_INFO* pPattern, int Juggler, float Time);
void PlaceJugglers(PATTERN_INFO* pPattern, float Time);
/* Every place a juggler takes over the pattern, FORMATION_SAMPLES of them for
 * one who moves (at most Max in all): how many */
#define FORMATION_SAMPLES 64
int FormationPlaces(const PATTERN_INFO* pPattern, JUGGLER_PLACEMENT* pPlaces, int Max);

// formation.cpp
/* Where the formation after a pattern's throws starts in Site (at its '@'), or
 * the length of Site when it has none */
int FormationStart(const char* Site);
/* Reads the formation Text names (from its '@') for a pattern of Jugglers into
 * pLayout's Formation and Track: false when it is not one */
int ReadFormation(const char* Text, int Jugglers, PASSING_LAYOUT* pLayout);
/* A bounce modifier at p, Juggling Lab's "B" once per bounce then L, F, HL or
 * HF ("BBF"), or the same after '^' (as generated J<n>: sites write it, where
 * 'B' is a throw): the characters it takes, 0 for none */
int ReadBounce(const char* p, int* pBounces, int* pStyle);
/* Ring plane at the time just sampled by GetObjectPosition. */
float RingTilt(const PATTERN_INFO* pPattern, int Obj, float Time);
void GetObjectPosition(PATTERN_INFO* pPattern, int Obj, float Time, float HandleLen, POS* pPos);
/* How far through its carry object Obj is at Time, from 0 as it is caught to 1 as it is thrown; -1 in
 * the air, and 1 for one held all along */
/* Object Obj's flight at Time, or with Whole its whole throw through the carry to its next one, its
 * points placed as GetObjectPosition places them for HandleLen */
void GetFlightPath(PATTERN_INFO* pPattern, int Obj, float Time, float HandleLen, int Whole, FLIGHT_PATH* pPath);
/* pTo, juggled from ToTime, takes over from pFrom juggled at FromTime (the same objects and
 * jugglers): its objects are renumbered to be pFrom's nearest ones and take their types, and they
 * and the hands move from where pFrom had them to their own paths over Slots */
void BlendFrom(PATTERN_INFO* pTo, float ToTime, PATTERN_INFO* pFrom, float FromTime, float Slots);
/* The throw each object shows at Time: the one it is on, or once caught (or
 * held) the one it makes next; its beats in the air and in the hand, and the
 * juggler and hand (0 right, 1 left) that make it. Returns how many objects. */
int ShownThrows(const PATTERN_INFO* pPattern, float Time, float* pBeats, int* pJugglers, int* pHands, int Max);
/* A club's (or a fish's) profile from the position it is drawn at (HandleLen
 * 1): {along its axis, radius} at the knob, the handle's end, the widest and
 * the end; a ball's radius, and a ring's (held at its rim, HandleLen 1) */
#define CLUB_PROFILE_POINTS 4
extern const float ClubProfile[CLUB_PROFILE_POINTS][2];
#define BALL_RADIUS 0.34f
#define STAGE_BALL_RADIUS 0.40f
#define SILICONE_BALL_RADIUS 0.29f
#define RING_RADIUS 1.0f
/* A ball's radius in a look; it is drawn that much higher than a standard ball, less 0.34, so it sits
 * on the hand and touches the floor where a standard one does */
float BallRadiusFor(int Look);
/* The shape an object type is drawn as (SHAPE_XX), and the furthest it reaches
 * from the position it is drawn at, whichever way it turns */
int ObjectShape(int ObjectType);
float ObjectReach(int ObjectType, int Look);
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
/* Frames the pattern for the view */
void SetCamera(RENDER_STATE* pState);
void SetCameraOffset(RENDER_STATE* pState, float deltaX_, float deltaY_);
/* The camera looks at the given height (before its offset) when Fixed, else at
 * the middle of what it frames; CameraCentre gives the height from the middle, as far
 * towards the fixed one as Fixed (0 to 1, CAMERA_VIEW) goes */
void SetCameraCentre(int Fixed, float Height);
int GetCameraCentreFixed(void);
float CameraCentre(float Framed, float Fixed);
void ResetZoom(RENDER_STATE* pState);
void MoveCamera(RENDER_STATE* pState, float deltaX_, float deltaY_);
void DrawGLScene(RENDER_STATE* pState);
void JMDrawGLScene(JUGGLEMASTER_RENDER_STATE* jmState, RENDER_STATE* jsState);

// render.cpp -> move to engine.cpp?
void SetPattern(RENDER_STATE* pState, char* pattern);
void UpdatePattern(RENDER_STATE* pState, int MinBalls, int MaxBalls, int MinHeightInc, int MaxHeightInc);

// JuggleMaster needs extra zoom for the camera
/* How far Zoom goes in (towards 1) and out (below 0, the camera backing away) */
#define MAX_EXTRA_ZOOM 0.9f
#define MIN_EXTRA_ZOOM -0.8f
void SetCameraExtraZoom(float f);
float GetCameraExtraZoom(void);

#ifdef __cplusplus
}
#endif

#endif // JUGGLESAVER_H
