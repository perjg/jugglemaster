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

#include "jugglesaver.h"
#include "js_passing.h"
#include "render_common.h"

#include <ctype.h>

#include <algorithm>

#ifdef __cplusplus
extern "C" {
#endif

/*****************************************************************************
 *
 * Engine
 *
 ****************************************************************************
 *
 * The main purpose of the engine is to work out the exact position of all the
 * juggling objects and the juggler's hands at any point in time.  The motion
 * of the objects can be split into two parts: in the air and and being carried.
 *
 * While in the air, the motion is governed by a standard parabolic trajectory.
 * The only minor complication is that the engine has no fixed concept of
 * gravity, instead it using a term called Alpha that varies according to the
 * pattern (see SetHeightAndAlpha).
 *
 * The motion while an object is carried comes from fitting a spline through the
 * catch and throw points and maintaining the catch and throw velocities at
 * each end.  In the simplest case this boils down to cubic Bezier spline.  The
 * only wrinkle occurs when a ball is being carried for a long time.  The simple
 * cubic spline maths produces a curve that goes miles away -- here we do a
 * bit of reparameterisation so things stay within sensible bounds.
 * (On a related note, this scheme is _much_ simpler than the Juggle Saver
 * one.  Juggle Saver achieves 2nd order continuity and much care is taken
 * to avoid spline ringing.)
 *
 * The motion of the hands is identical to the ball carrying code. It uses two
 * splines: one while an object is being carried; and another when it moves from
 * the previous throw to the next catch.
 */

/* While a ball is thrown it twists slighty about an axis, this routine gives
 * the total about of twist for a given ball throw. */

static int FlightSlots(const PATTERN_INFO* pPattern, int Slot, int Weight);

float GetBallTwistAmount(const PATTERN_INFO* pPattern, const THROW_INFO* pThrow)
{
    /* by flight where hand shifts make it longer than the weight */
    int Flight = pPattern->ByFlight ? FlightSlots(pPattern, pThrow->Slot, pThrow->TimeInAir) : pThrow->TimeInAir;
    if (pPattern->Jugglers > 1)
        return pThrow->TwistSign * 18.0f *
            powf((float) Flight / pPattern->Jugglers, 1.5);

    if (pThrow->FromPos.x > pThrow->ToPos.x)
        return 18.0f * powf(pThrow->TimeInAir, 1.5);
    else
        return -18.0f * powf(pThrow->TimeInAir, 1.5);
}


float NormaliseAngle(float Ang)
{
    if (Ang >= 0.0f)
    {
        int i = (int) (Ang + 180.0f) / 360;
        return Ang - 360.0f * i;
    }
    else
    {
        int i = (int)(180.0f - Ang) / 360;
        return Ang + i * 360.0f;
    }
}


/* The interpolate routine for ball carrying and hand motion.  We are given the
 * start (P0) and end (P1) points and the velocities at these points, the task
 * is to form a function P(t) such that:
 *    P(0) = P0
 *    P(TLen) = P1
 *    P'(0) = V0
 *    P'(TLen) = V1
 */

POS InterpolatePosition(
    const POS* pP0, const POS* pV0, const POS* pP1, const POS* pV1,
    float CarryTime, float TLen, float t)
{
    POS p;
    float a, b, c, d, tt, tc;

    /* The interpolation is based on a simple cubic that achieves 1st order
     * continuity at the end points.  However the spline can become too long if
     * the TLen parameter is large.  In this case we cap the curve's length (fix
     * the shape) and then reparameterise time to achieve the continuity
     * conditions. */

    tc = CarryTime;

    /* only clearly longer: barely longer, A below would be so small that
     * rounding steps the position */
    if (TLen > tc + 1e-3f)
    {
        /* The reparameterisation tt(t) gives:
         *  tt(0) = 0, tt(TLen) = tc, tt'(0) = 1, tt'(TLen) = 1
         * and means we can set t = tt(t), TLen = tc and then fall through
         * to use the normal cubic spline fit.
         *
         * The reparameterisation is based on two piecewise quadratics, one
         * that goes from t = 0 to t = TLen / 2 and the other, mirrored in
         * tt and t that goes from t = TLen / 2 to t = TLen.
         * Because TLen > tc we can arrange for tt to be unique in the range if
         * we specify the quadratic in tt.  i.e. t = A * tt ^ 2 + B * tt + C.
         *
         * Considering the first piece and applying initial conditions.
         *   tt = 0 when t = 0   =>  C = 0
         *   tt' = 1 when t = 0   =>  B = 1
         *   tt = tc / 2 when t = TLen / 2  =>  A = 2 * (TLen - tc) / tc^2
         *
         * writing in terms of t
         *   tt = (-B + (B ^ 2 + 4At) ^ 0.5) / 2A
         * or
         *   tt = ((1 + 4At) ^ 0.5 - 1) / 2A */

        float A = 2.0f * (TLen - tc) / (tc * tc);

        if (t > TLen / 2.0f)
            t = tc - (sqrtf(1.0f + 4.0f * A * (TLen - t)) - 1.0f) / (2.0f * A);
        else
            t = (sqrtf(1.0f + 4.0f * A * t) - 1.0f) / (2.0f * A);

        TLen = tc;
    }

    /* The cubic spline takes the form:
     *   P(t) = p0 * a(t) + v0 * b(t) + p1 * c(t) + v1 * d(t)
     * where p0 is the start point, v0 the start velocity, p1 the end point and
     * v1 the end velocity.  a(t), b(t), c(t) and d(t) are cubics in t.
     * We can show that:
     *
     *  a(t) = 2 * (t / TLen) ^ 3 - 3 * (t / TLen) ^ 2 + 1
     *  b(t) = t ^ 3 / TLen ^ 2 - 2 * t ^ 2 / TLen + t
     *  c(t) = -2 * (t / TLen) ^ 3 + 3 * (t / TLen) ^ 2
     *  d(t) = t ^ 3 / TLen ^ 2 - t ^ 2 / TLen
     *
     * statisfy the boundary conditions:
     *    P(0) = p0, P(TLen) = p1, P'(0) = v0 and P'(TLen) = v1  */

    tt = t / TLen;

    a = tt * tt * (2.0f * tt - 3.0f) + 1.0f;
    b = t * tt * (tt - 2.0f) + t;
    c = tt * tt * (3.0f - 2.0f * tt);
    d = t * tt * (tt - 1.0f);

    p.x = a * pP0->x + b * pV0->x + c * pP1->x + d * pV1->x;
    p.y = a * pP0->y + b * pV0->y + c * pP1->y + d * pV1->y;
    p.z = a * pP0->z + b * pV0->z + c * pP1->z + d * pV1->z;

    p.Rot = a * NormaliseAngle(pP0->Rot) + b * pV0->Rot +
        c * NormaliseAngle(pP1->Rot) + d * pV1->Rot;
    p.Elev = a * NormaliseAngle(pP0->Elev) + b * pV0->Elev +
        c * NormaliseAngle(pP1->Elev) + d * pV1->Elev;

    return p;
}


/* How long the object thrown by pThrow is carried.  Adding the whole beats
 * last keeps one juggler's timing exactly as it always was; with several
 * jugglers the carry must come out exactly CarryTime for a throw without
 * holds, or InterpolatePosition's reparameterisation degenerates. */
static float CarryLength(const PATTERN_INFO* pPattern, const THROW_INFO* pThrow)
{
    if (pPattern->Jugglers == 1)
        return pPattern->CarryTime + pThrow->TotalTime - pThrow->TimeInAir;
    return pPattern->CarryTime + (pThrow->TotalTime - pThrow->TimeInAir);
}

static void PlaceToWorld(const JUGGLER_PLACEMENT* pPlace, POS* pPos);
static void WorldToPlace(const JUGGLER_PLACEMENT* pPlace, const POS* pWorld, POS* pLocal);
static void TurnToPlace(const JUGGLER_PLACEMENT* pPlace, const POS* pWorld, POS* pLocal);
static int SlotSide(int Slot, int Jugglers);
static int SlotJuggler(int Slot, int Jugglers);

/* Half the width and depth of the body with a hand's object beside it */
#define ROUND_WIDTH 1.25f
#define ROUND_DEPTH 0.8f

/* A point and its velocity round the middle of the body (in the juggler's frame), with the body
 * scaled to a circle of radius 1: the angle from straight ahead towards +x in x, the distance in z */
static void ToAround(const POS* pPos, const POS* pVel, POS* pAt, POS* pRate)
{
    float X = pPos->x / ROUND_WIDTH, Z = (pPos->z + ShoulderPos[2]) / ROUND_DEPTH;
    float vx = pVel->x / ROUND_WIDTH, vz = pVel->z / ROUND_DEPTH;
    float r2 = X * X + Z * Z, r = sqrtf(r2);
    *pAt = *pPos;
    *pRate = *pVel;
    pAt->x = atan2f(X, Z);
    pAt->z = r;
    pRate->x = r2 > 0.0f ? (Z * vx - X * vz) / r2 : 0.0f;
    pRate->z = r > 0.0f ? (X * vx + Z * vz) / r : 0.0f;
}

/* Where a hand going round the body passes its side, out from the hip */
#define ROUND_SIDE_X 1.5f
#define ROUND_SIDE_Y (-0.6f)

/* The hand of pThrow's thrower between a point in front and its throw from behind the back
 * (Back 1), or from that throw to a point in front (Back 0): in front to beside its own hip, then
 * close round the body to the throw, where it goes only up with the object.  pThrow is in the
 * juggler's own frame when it is one of pLocalInfo. */
static POS AroundBody(const PATTERN_INFO* pPattern, const THROW_INFO* pThrow, int Back,
    const POS* pP0, const POS* pV0, const POS* pP1, const POS* pV1, float TLen, float t)
{
    int J = pPattern->Jugglers;
    int Local = pPattern->pLocalInfo != NULL && pThrow >= pPattern->pLocalInfo &&
        pThrow < pPattern->pLocalInfo + pPattern->Throws;
    float o = SlotSide(pThrow->Slot, J) ? 1.0f : -1.0f;
    float Way = Back ? 1.0f : -1.0f;
    JUGGLER_PLACEMENT Place;
    POS F, VF, B, VB, W, VW, AW, RW, AB, RB, p;
    float FrontLen, BackLen, Speed, TFront, TBack, dx, dy, dz, Turn = 0.0f;

    memset(&Place, 0, sizeof Place);
    if (!Local)
        Place = pPattern->Placement[SlotJuggler(pThrow->Slot, J)];
    WorldToPlace(&Place, Back ? pP0 : pP1, &F);
    TurnToPlace(&Place, Back ? pV0 : pV1, &VF);
    WorldToPlace(&Place, Back ? pP1 : pP0, &B);
    TurnToPlace(&Place, Back ? pV1 : pV0, &VB);

    W = F;
    W.x = o * ROUND_SIDE_X;
    W.y = ROUND_SIDE_Y;
    W.z = -ShoulderPos[2];
    W.Rot = 0.5f * (NormaliseAngle(F.Rot) + NormaliseAngle(B.Rot));
    W.Elev = 0.5f * (NormaliseAngle(F.Elev) + NormaliseAngle(B.Elev));
    /* the object points out from the hip, and turns on round the way the hand goes */
    if (Back)
    {
        W.Rot = o * 90.0f;
        Turn = NormaliseAngle(B.Rot - W.Rot);
        if (Turn * o < 0.0f)
            Turn += 360.0f * o;
    }
    memset(&VW, 0, sizeof VW);
    ToAround(&W, &VW, &AW, &RW);
    ToAround(&B, &VB, &AB, &RB);
    /* on round past the side, less than a turn */
    while ((AB.x - AW.x) * o <= 0.0f)
        AB.x += 2.0f * PI * o;
    while ((AB.x - AW.x) * o > 2.0f * PI)
        AB.x -= 2.0f * PI * o;

    dx = F.x - W.x; dy = F.y - W.y; dz = F.z - W.z;
    FrontLen = sqrtf(dx * dx + dy * dy + dz * dz);
    BackLen = 0.5f * (AW.z + AB.z) * 0.5f * (ROUND_WIDTH + ROUND_DEPTH) * fabsf(AB.x - AW.x) + fabsf(B.y - W.y);
    TFront = TLen * FrontLen / (FrontLen + BackLen);
    TBack = TLen - TFront;
    Speed = (FrontLen + BackLen) / TLen;

    /* beside the hip it goes back (or forward) round the body */
    VW.z = -Way * Speed;
    RW.x = Way * o * Speed / (AW.z * ROUND_DEPTH);
    RW.z = 0.0f;
    RB.x = RB.z = 0.0f;

    if (Back ? t < TFront : t > TBack)
        p = Back ? InterpolatePosition(&F, &VF, &W, &VW, TFront, TFront, t)
                 : InterpolatePosition(&W, &VW, &F, &VF, TFront, TFront, t - TBack);
    else
    {
        float a, r;
        p = Back ? InterpolatePosition(&AW, &RW, &AB, &RB, TBack, TBack, t - TFront)
                 : InterpolatePosition(&AB, &RB, &AW, &RW, TBack, TBack, t);
        a = p.x;
        r = p.z;
        p.x = ROUND_WIDTH * r * sinf(a);
        p.z = ROUND_DEPTH * r * cosf(a) - ShoulderPos[2];
        if (Turn != 0.0f)
            p.Rot = W.Rot + Turn * (a - AW.x) / (AB.x - AW.x);
    }
    if (!Local)
        PlaceToWorld(&Place, &p);
    return p;
}

POS InterpolateCarry(const PATTERN_INFO* pPattern,
    const THROW_INFO* pThrow, const THROW_INFO* pNext, float t)
{
    float CT = CarryLength(pPattern, pThrow);
    if (pNext->Behind)
        return AroundBody(pPattern, pNext, 1, &pThrow->ToPos, &pThrow->ToVelocity,
            &pNext->FromPos, &pNext->FromVelocity, CT, t);
    POS p = InterpolatePosition(&pThrow->ToPos, &pThrow->ToVelocity,
        &pNext->FromPos, &pNext->FromVelocity, pPattern->CarryTime, CT, t);

    /* Damp the dip as the elbow straightens. The hand and its prop share this curve. */
    const int J = pPattern->Jugglers;
    POS shoulder = {};
    shoulder.x = SlotSide(pNext->Slot, J) ? ShoulderPos[0] : -ShoulderPos[0];
    shoulder.y = ShoulderPos[1];
    shoulder.z = -ShoulderPos[2];
    if (J > 1 && !pPattern->pLocalInfo)
        PlaceToWorld(&pPattern->Placement[SlotJuggler(pNext->Slot, J)], &shoulder);
    const float x = p.x - shoulder.x, y = p.y - shoulder.y, z = p.z - shoulder.z;
    const float reach = UArmLen + LArmLen;
    const float len2 = x*x + y*y + z*z;
    if (len2 > (reach - 0.05f) * (reach - 0.05f))
    {
        auto distance = [&](const POS& q) {
            float a = q.x - shoulder.x, b = q.y - shoulder.y, c = q.z - shoulder.z;
            return sqrtf(a*a + b*b + c*c);
        };
        /* A specified catch or release must still meet the flight exactly. */
        float limit = max(distance(pThrow->ToPos), distance(pNext->FromPos));
        float start = max(limit, reach - 0.05f), len = sqrtf(len2);
        if (len > start)
        {
            float room = max(0.0f, reach - start);
            float scale = (start + room * (len - start) / (len - start + room)) / len;
            p.x = shoulder.x + scale * x;
            p.y = shoulder.y + scale * y;
            p.z = shoulder.z + scale * z;
        }
    }
    return p;
}


/* How many slots after its index the throw from Slot is made (a time shift
 * of the hand that throws it). */
static int SlotShift(const PATTERN_INFO* pPattern, int Slot)
{
    int Hands = 2 * pPattern->Jugglers;
    return pPattern->HandShift[((Slot % Hands) + Hands) % Hands];
}

/* How long the throw from Slot of the given weight is in the air plus
 * carried: the slots between throw and catch, adjusted for the hands' shifts. */
static int FlightSlots(const PATTERN_INFO* pPattern, int Slot, int Weight)
{
    return Weight + SlotShift(pPattern, Slot + Weight) - SlotShift(pPattern, Slot);
}


/* Where a throw leaves from, relative to where its hand throws on that beat */
static POS BesideHand(const PATTERN_INFO* pPattern, const THROW_INFO* pThrow)
{
    const POS* pHand = &pPattern->pThrowInfo[pThrow->Slot].FromPos;
    POS Off;
    Off.x = pThrow->FromPos.x - pHand->x;
    Off.y = pThrow->FromPos.y - pHand->y;
    Off.z = pThrow->FromPos.z - pHand->z;
    return Off;
}

/* Where the hand is when it catches throw k's object: the object lands beside
 * it, already where it will be thrown from */
static POS HandCatch(const PATTERN_INFO* pPattern, int k)
{
    const THROW_INFO* pThrow = &pPattern->pThrowInfo[k];
    POS Off = BesideHand(pPattern, &pPattern->pThrowInfo[pThrow->NextThrow]);
    POS At = pThrow->ToPos;
    At.x -= Off.x;
    At.y -= Off.y;
    At.z -= Off.z;
    return At;
}

/* In a multiplex pattern a hand can catch on several beats between two throws,
 * or on none when it only throws what it holds; it goes to each catch in turn,
 * where the object lands beside it, and then to its throw.  False for a
 * pattern without multiplexes. */
static int CatchOnTheWay(const PATTERN_INFO* pPattern, int Index, float Time, POS* pPos)
{
    const THROW_INFO* pInfo = pPattern->pThrowInfo;
    const THROW_INFO* pLast = &pInfo[Index];
    const THROW_INFO* pNext = &pInfo[(Index + pLast->NextForHand) % pPattern->ThrowLen];
    int Hold = 2 * pPattern->Jugglers;
    int Catch[JS_MAX_MULTIPLEX];
    POS At[JS_MAX_MULTIPLEX];
    float When[JS_MAX_MULTIPLEX];
    int n = 0, b, j;

    if (pPattern->Throws == pPattern->ThrowLen)
        return 0;
    for (b = Hold; b <= pLast->NextForHand && n < JS_MAX_MULTIPLEX; b += Hold)
    {
        int c = pInfo[(Index + b) % pPattern->ThrowLen].CatchFrom;
        if (c >= 0)
        {
            Catch[n] = c;
            At[n] = HandCatch(pPattern, c);
            When[n++] = b - pPattern->CarryTime;
        }
    }
    if (n == 0)
    {
        /* only held objects to throw: straight on to the throw */
        *pPos = InterpolatePosition(&pLast->FromPos, &pLast->FromVelocity,
            &pNext->FromPos, &pNext->FromVelocity, pPattern->CarryTime,
            (float) pLast->NextForHand, Time);
        return 1;
    }

    if (Time < When[0])
    {
        *pPos = InterpolatePosition(&pLast->FromPos, &pLast->FromVelocity,
            &At[0], &pInfo[Catch[0]].ToVelocity, pPattern->CarryTime, When[0], Time);
        return 1;
    }
    for (j = 0; j + 1 < n; j++)
    {
        if (Time < When[j + 1])
        {
            *pPos = InterpolatePosition(&At[j], &pInfo[Catch[j]].ToVelocity,
                &At[j + 1], &pInfo[Catch[j + 1]].ToVelocity,
                pPattern->CarryTime, When[j + 1] - When[j], Time - When[j]);
            return 1;
        }
    }
    *pPos = InterpolatePosition(&At[n - 1], &pInfo[Catch[n - 1]].ToVelocity,
        &pNext->FromPos, &pNext->FromVelocity, pPattern->CarryTime,
        pLast->NextForHand - When[n - 1], Time - When[n - 1]);
    return 1;
}


/* Determine the position of the hand at a point in time. */

void GetHandPosition(
    PATTERN_INFO* pPattern, int RightHand, float Time, POS* pPos)
{
    GetHandPositionEx(pPattern, RightHand == 0 ? 0 : 1, Time, pPos);
}


/* How much of a blend's offsets is left at Time: 1 when it starts, easing to 0 */
static float BlendLeft(const PATTERN_INFO* pPattern, float Time)
{
    float u;
    if (pPattern->BlendSlots <= 0.0f)
        return 0.0f;
    u = (Time - pPattern->BlendStart) / pPattern->BlendSlots;
    if (u >= 1.0f)
        return 0.0f;
    if (u <= 0.0f)
        return 1.0f;
    return 1.0f - u * u * (3.0f - 2.0f * u);
}

static void AddBlend(POS* pPos, const POS* pOffset, float Left)
{
    pPos->x += Left * pOffset->x;
    pPos->y += Left * pOffset->y;
    pPos->z += Left * pOffset->z;
    pPos->Rot += Left * pOffset->Rot;
    pPos->Elev += Left * pOffset->Elev;
}

static void HandPosition(PATTERN_INFO* pPattern, int Hand, float Time, POS* pPos);

static void LocalFrames(PATTERN_INFO* pPattern);
static void PlaceToWorld(const JUGGLER_PLACEMENT* pPlace, POS* pPos);
static void WorldToPlace(const JUGGLER_PLACEMENT* pPlace, const POS* pWorld, POS* pLocal);
static int SlotJuggler(int Slot, int Jugglers);

/* Hand is the hand index (slot mod 2J); the position is in world space. */

void GetHandPositionEx(
    PATTERN_INFO* pPattern, int Hand, float Time, POS* pPos)
{
    float Left = BlendLeft(pPattern, Time);
    HandPosition(pPattern, Hand, Time, pPos);
    if (Left > 0.0f)
        AddBlend(pPos, &pPattern->BlendHands[Hand], Left);
}

static void HandPath(
    PATTERN_INFO* pPattern, int Hand, float Time, POS* pPos)
{
    OBJECT_POSITION* pObj = &pPattern->Hands[Hand];
    int Hold = 2 * pPattern->Jugglers;
    int Shift = pPattern->HandShift[Hand];
    THROW_INFO* pLastThrow;

    /* Upon entry, the throw information for the relevant hand may be out of
     * sync.  Therefore we advance through the pattern if required. */

    while (pPattern->pThrowInfo[pObj->ThrowIndex].NextForHand + pObj->TimeOffset + Shift
        <= (int) Time)
    {
        int w = pPattern->pThrowInfo[pObj->ThrowIndex].NextForHand;
        pObj->TimeOffset += w;
        pObj->ThrowIndex = (pObj->ThrowIndex + w) % pPattern->ThrowLen;
    }

    pLastThrow = &pPattern->pThrowInfo[pObj->ThrowIndex];

    /* The TimeInAir will only ever be a hold (2 for one juggler) or 0 if no
     * object is ever thrown by this hand.  In normal circumstances, holds in
     * the site swap are coalesced and added to TotalTime of the previous throw.
     * 0 is a hole and means that an object isn't there.  In this case we just
     * hold the hand still. */
    if (pLastThrow->TimeInAir == Hold && (pPattern->Styled || pPattern->HoldsMove))
    {
        /* a hand that holds moves: to where it catches, then on to where it
         * throws next */
        const THROW_INFO* pNext = &pPattern->pThrowInfo[
            (pObj->ThrowIndex + pLastThrow->NextForHand) % pPattern->ThrowLen];
        float Carry = pPattern->CarryTime;
        float Reach = pLastThrow->NextForHand - Carry;
        POS Still;
        memset(&Still, 0, sizeof Still);
        Time -= pObj->TimeOffset + Shift;
        if (Time < Reach)
            *pPos = InterpolatePosition(&pLastThrow->FromPos, &Still, &pLastThrow->ToPos, &Still,
                Carry, Reach, Time);
        else
            *pPos = InterpolatePosition(&pLastThrow->ToPos, &Still, &pNext->FromPos, &Still,
                Carry, Carry, Time - Reach);
    }
    else if (pLastThrow->TimeInAir == Hold || pLastThrow->TimeInAir == 0)
    {
        pPos->x = pLastThrow->FromPos.x;
        pPos->y = pLastThrow->FromPos.y;
        pPos->z = pLastThrow->FromPos.z;
    }
    else
    {
        /* The hand is either moving to catch the next object or carrying the
         * next object to its next throw position.  The way THROW_INFO is
         * structured means the relevant information for the object we're going
         * to catch is held at the point at which it was thrown
         * (pNextThrownFrom).  We can't go straight for it and instead have to
         * look at the object we've about to throw next and work out where it
         * came from. */

        THROW_INFO* pNextThrow = &pPattern->pThrowInfo[
            (pObj->ThrowIndex + pLastThrow->NextForHand) % pPattern->ThrowLen];

        THROW_INFO* pNextThrownFrom =
            &pPattern->pThrowInfo[pNextThrow->PrevThrow];

        /* tc is a measure of how long the object we're due to catch is being
         * carried for.  We use this to work out if we've actually caught it at
         * this moment in time. */

        float tc = CarryLength(pPattern, pNextThrownFrom);

        Time -= pObj->TimeOffset + Shift;

        if (CatchOnTheWay(pPattern, pObj->ThrowIndex, Time, pPos))
            return;
        if (Time > pLastThrow->NextForHand - tc)
        {
            /* carrying this ball to it's new location */
            *pPos = InterpolateCarry(pPattern, pNextThrownFrom, pNextThrow,
                (Time - (pLastThrow->NextForHand - tc)));
        }
        else
        {
            /* going for next catch */
            if (pLastThrow->Behind)
                *pPos = AroundBody(pPattern, pLastThrow, 0,
                    &pLastThrow->FromPos, &pLastThrow->FromVelocity,
                    &pNextThrownFrom->ToPos, &pNextThrownFrom->ToVelocity,
                    pLastThrow->NextForHand - tc, Time);
            else
                *pPos = InterpolatePosition(
                    &pLastThrow->FromPos, &pLastThrow->FromVelocity,
                    &pNextThrownFrom->ToPos, &pNextThrownFrom->ToVelocity,
                    pPattern->CarryTime, pLastThrow->NextForHand - tc, Time);
        }
    }
}


/* A moving juggler's hand goes its way in the juggler's own frame, which goes
 * along with them */
static void HandPosition(
    PATTERN_INFO* pPattern, int Hand, float Time, POS* pPos)
{
    THROW_INFO* pWorld = pPattern->pThrowInfo;
    JUGGLER_PLACEMENT Place;

    if (pPattern->pLocalInfo == NULL)
    {
        HandPath(pPattern, Hand, Time, pPos);
        return;
    }
    LocalFrames(pPattern);
    Place = PlacementAt(pPattern, Hand % pPattern->Jugglers, Time);
    pPattern->pThrowInfo = pPattern->pLocalInfo;
    HandPath(pPattern, Hand, Time, pPos);
    pPattern->pThrowInfo = pWorld;
    PlaceToWorld(&Place, pPos);
}

float SinDeg(float AngInDegrees)
{
    return sinf(AngInDegrees * PI / 180.0f);
}


float CosDeg(float AngInDegrees)
{
    return cosf(AngInDegrees * PI / 180.0f);
}


/* Offset the specified position to get the centre of the object based on the
 * the handle length and the current orientation */

void OffsetHandlePosition(const POS* pPos, float HandleLen, POS* pResult)
{
    pResult->x = pPos->x + HandleLen * SinDeg(pPos->Rot) * CosDeg(pPos->Elev);
    pResult->y = pPos->y + HandleLen * SinDeg(pPos->Elev);
    pResult->z = pPos->z + HandleLen * CosDeg(pPos->Rot) * CosDeg(pPos->Elev);
    pResult->Elev = pPos->Elev;
    pResult->Rot = pPos->Rot;
}


/* A ball held while its hand throws the rest of a multiplex */
static int HeldInMultiplex(const PATTERN_INFO* pPattern, const THROW_INFO* pThrow)
{
    return pThrow->TimeInAir == 2 * pPattern->Jugglers &&
        pPattern->pThrowInfo[pThrow->Slot].TimeInAir != 2 * pPattern->Jugglers;
}

const float ShoulderPos[3] = {0.95f, 2.1f, 1.7f};
const float UArmLen = 1.9f;
const float LArmLen = 2.3f;

void ArmTurn(float x, float y, float dz, float Out, float* pYaw, float* pRoll)
{
    float len2 = sqrtf(x * x + dz * dz), len = sqrtf(x * x + y * y + dz * dz);
    float Yaw = dz >= 0.0f ? (len2 > 0.0f ? asinf(x / len2) : 0.0f) : atan2f(x, dz);
    float Roll = 20.0f * Out;
    *pYaw = Yaw;
    /* nearer the body than any hand in front of it goes, on round to the side and behind the
     * back, the elbow turns to point out and back */
    if (dz < 0.9f && len > 0.0f)
    {
        float s = dz <= 0.0f ? 1.0f : 1.0f - dz / 0.9f, Pitch = -asinf(y / len);
        float px = Out, py = -0.5f, pz = -1.0f, t, Pole, d;
        /* the way out and back in the arm's own frame, before it rolls (DrawArm turns it by
         * Yaw about y, then Pitch about x, then the roll about z) */
        t = px * cosf(Yaw) - pz * sinf(Yaw);
        pz = px * sinf(Yaw) + pz * cosf(Yaw);
        px = t;
        py = py * cosf(Pitch) + pz * sinf(Pitch);
        Pole = atan2f(px, -py) * 180.0f / PI;
        d = Pole - Roll;
        d -= 360.0f * floorf((d + 180.0f) / 360.0f);
        Roll += s * s * (3.0f - 2.0f * s) * d;
    }
    *pRoll = Roll;
}

/* Where a ball held through a multiplex sits, from the hand at pHand: against
 * the outside of the forearm just behind the hand's own object, so it stays in
 * the hand however the arm turns.  The forearm is found as the renderers draw
 * the arm (DrawArm). */
static POS HeldBeside(const PATTERN_INFO* pPattern, int Hand, const POS* pHand, float Time)
{
    const float Along = 0.20f, Out = 0.66f; /* a ball's width from the hand's object */
    int J = pPattern->Jugglers, Juggler = Hand % J, Side = Hand / J;
    float sx = Side ? ShoulderPos[0] : -ShoulderPos[0];
    float o = Side ? 1.0f : -1.0f;
    JUGGLER_PLACEMENT Place = PlacementAt(pPattern, Juggler, Time);
    POS Local = *pHand, Off;
    float x, y, dz, len, a, b, c, ex, ey, ez, t, n, px, py, pz, Yaw, Roll;

    if (J > 1)
        WorldToPlace(&Place, pHand, &Local);
    x = Local.x - sx;
    y = Local.y - ShoulderPos[1];
    dz = ShoulderPos[2] + Local.z;
    len = sqrtf(x * x + y * y + dz * dz);
    c = (UArmLen * UArmLen + len * len - LArmLen * LArmLen) / (2.0f * UArmLen * len);
    a = c < -1.0f || c > 1.0f ? 0.0f : acosf(c);

    /* the elbow: the upper arm along +z turned as DrawArm turns it */
    ArmTurn(x, y, dz, o, &Yaw, &Roll);
    ex = 0.0f; ey = -UArmLen * sinf(a); ez = UArmLen * cosf(a);
    b = Roll * PI / 180.0f;
    t = ex * cosf(b) - ey * sinf(b); ey = ex * sinf(b) + ey * cosf(b); ex = t;
    b = -asinf(y / len);
    t = ey * cosf(b) - ez * sinf(b); ez = ey * sinf(b) + ez * cosf(b); ey = t;
    b = Yaw;
    t = ex * cosf(b) + ez * sinf(b); ez = -ex * sinf(b) + ez * cosf(b); ex = t;
    ex += sx - Local.x;
    ey += ShoulderPos[1] - Local.y;
    ez += -ShoulderPos[2] - Local.z;
    n = sqrtf(ex * ex + ey * ey + ez * ez);
    ex /= n; ey /= n; ez /= n;

    /* outwards, square to the forearm */
    px = o - o * ex * ex; py = -o * ex * ey; pz = -o * ex * ez;
    n = sqrtf(px * px + py * py + pz * pz);
    px /= n; py /= n; pz /= n;

    Off.x = Along * ex + Out * px;
    Off.y = Along * ey + Out * py;
    Off.z = Along * ez + Out * pz;
    if (J > 1)
    {
        float s = SinDeg(Place.Facing), k = CosDeg(Place.Facing);
        t = Off.x * k + Off.z * s;
        Off.z = -Off.x * s + Off.z * k;
        Off.x = t;
    }
    return Off;
}

/* Where the hand is at Time, leaving its own state as it was */
static POS HandAt(PATTERN_INFO* pPattern, int Hand, float Time)
{
    OBJECT_POSITION Saved = pPattern->Hands[Hand];
    POS HandPos;

    if (Saved.TimeOffset > Time)
        pPattern->Hands[Hand].TimeOffset = pPattern->Hands[Hand].ThrowIndex = Hand;
    HandPosition(pPattern, Hand, Time, &HandPos);
    pPattern->Hands[Hand] = Saved;
    return HandPos;
}

static float Clamp01(float u)
{
    return u < 0.0f ? 0.0f : (u > 1.0f ? 1.0f : u);
}

/* In a multiplex pattern an object in a hand moves with the hand: it goes from
 * Off0 beside the hand (where it was caught) at u = 0 to Off1 beside it (where
 * it is thrown next) at u = 1, or to where a held ball sits when Off1 is NULL. */
static void MoveWithHand(PATTERN_INFO* pPattern, int Hand, float Time,
    const POS* pOff0, const POS* pOff1, float u, POS* pPos)
{
    POS HandPos = HandAt(pPattern, Hand, Time), Held;

    if (pOff1 == NULL)
    {
        Held = HeldBeside(pPattern, Hand, &HandPos, Time);
        pOff1 = &Held;
    }
    u = Clamp01(u);
    pPos->x = HandPos.x + (1.0f - u) * pOff0->x + u * pOff1->x;
    pPos->y = HandPos.y + (1.0f - u) * pOff0->y + u * pOff1->y;
    pPos->z = HandPos.z + (1.0f - u) * pOff0->z + u * pOff1->z;
}

/* A ball held through a multiplex (pThrow) at u, 0 to 1 through the hold.  It
 * waits beside the hand only while the hand has another object as well: just
 * after the multiplex is thrown, and from the next catch on, when it goes to
 * where it is thrown from.  The rest of the time it is the hand's only object
 * and sits in the hand. */
static void HoldInHand(PATTERN_INFO* pPattern, const THROW_INFO* pThrow, float Time, float u, POS* pPos)
{
    int Hand = pThrow->Slot % (2 * pPattern->Jugglers);
    const THROW_INFO* pNext = &pPattern->pThrowInfo[pThrow->NextThrow];
    POS HandPos = HandAt(pPattern, Hand, Time);
    POS Held = HeldBeside(pPattern, Hand, &HandPos, Time);
    POS Off1 = HeldInMultiplex(pPattern, pNext) ? Held : BesideHand(pPattern, pNext);
    float Settle = pPattern->CarryTime / pThrow->TotalTime;
    float Catch = 1.0f - Settle;
    int Caught = pPattern->pThrowInfo[pNext->Slot].NextMember >= 0;
    float Aside, v;

    u = Clamp01(u);
    Aside = Clamp01(1.0f - u / Settle);
    if (Caught)
    {
        float Before = Clamp01((u - Catch + Settle) / Settle);
        Aside = Aside > Before ? Aside : Before;
        v = Clamp01((u - Catch) / Settle);
    }
    else
        v = u;

    pPos->x = HandPos.x + (1.0f - v) * Aside * Held.x + v * Off1.x;
    pPos->y = HandPos.y + (1.0f - v) * Aside * Held.y + v * Off1.y;
    pPos->z = HandPos.z + (1.0f - v) * Aside * Held.z + v * Off1.z;
}

static float BounceY(const PATTERN_INFO* pPattern, const THROW_INFO* pThrow, float y0, float Time);
static float BounceLift(const THROW_INFO* pThrow, int ObjectType, float FromElev, float ToElev, float Time,
    float tc);

int ShownThrows(const PATTERN_INFO* pPattern, float Time, float* pBeats, int* pJugglers, int* pHands, int Max)
{
    int Jugglers = pPattern->Jugglers;
    int Count = min(pPattern->Objects, Max);
    int i;

    for (i = 0; i < Count; i++)
    {
        const OBJECT_POSITION* pObj = &pPattern->pObjectInfo[i];
        int Index = pObj->ThrowIndex, Offset = pObj->TimeOffset;
        const THROW_INFO* pThrow;
        int Hands = 2 * Jugglers;

        /* as GetObjectPosition moves on, without moving the object */
        while (pPattern->pThrowInfo[Index].TotalTime + Offset +
            SlotShift(pPattern, Offset + pPattern->pThrowInfo[Index].TotalTime) <= (int) Time)
        {
            Offset += pPattern->pThrowInfo[Index].TotalTime;
            Index = pPattern->pThrowInfo[Index].NextThrow;
        }
        pThrow = &pPattern->pThrowInfo[Index];
        /* in the hand after its flight, or held all along: on to the throw it makes next */
        if (pThrow->TimeInAir == 2 * Jugglers || pThrow->TimeInAir == 0 ||
            Time - Offset - SlotShift(pPattern, Offset) >=
                FlightSlots(pPattern, Offset, pThrow->TimeInAir) - pPattern->CarryTime)
        {
            Offset += pThrow->TotalTime;
            pThrow = &pPattern->pThrowInfo[pThrow->NextThrow];
        }
        pBeats[i] = (float) FlightSlots(pPattern, Offset, pThrow->TimeInAir) / Jugglers;
        pJugglers[i] = ((Offset % Hands) + Hands) % Hands % Jugglers;
        pHands[i] = ((Offset % Hands) + Hands) % Hands / Jugglers;
    }
    return Count;
}

static void ObjectPosition(PATTERN_INFO* pPattern, int Obj, float Time, float HandleLen, POS* pPos);

/* How far a throw from behind the back has gone of its way forward at t of its time in the air, and
 * its speed forward at the catch (both as shares of the way, and of its time in the air) */
static float BehindForward(const THROW_INFO* pThrow, float t, float* pEndSpeed)
{
    float Speed, u;
    if (pThrow->Ramp <= 0.0f)
    {
        if (pEndSpeed != NULL)
            *pEndSpeed = pThrow->Ease;
        return powf(t, pThrow->Ease);
    }
    Speed = 1.0f / (1.0f - pThrow->Wait - 0.5f * pThrow->Ramp);
    if (pEndSpeed != NULL)
        *pEndSpeed = Speed;
    u = t - pThrow->Wait;
    if (u <= 0.0f)
        return 0.0f;
    return u < pThrow->Ramp ? 0.5f * Speed * u * u / pThrow->Ramp : Speed * (u - 0.5f * pThrow->Ramp);
}

void GetObjectPosition(
    PATTERN_INFO* pPattern, int Obj, float Time, float HandleLen, POS* pPos)
{
    float Left = BlendLeft(pPattern, Time);
    ObjectPosition(pPattern, Obj, Time, HandleLen, pPos);
    if (Left > 0.0f && pPattern->pBlendObjects != NULL)
        AddBlend(pPos, &pPattern->pBlendObjects[Obj], Left);
}

float RingTilt(const PATTERN_INFO* pPattern, int Obj, float Time)
{
    const OBJECT_POSITION& object = pPattern->pObjectInfo[Obj];
    if (object.ObjectType != OBJECT_RING)
        return 0;
    const THROW_INFO& current = pPattern->pThrowInfo[object.ThrowIndex];
    float tilt = current.Pancake ? 90.0f : 0.0f;
    float next = pPattern->pThrowInfo[current.NextThrow].Pancake ? 90.0f : 0.0f;
    if (tilt == next)
        return tilt;

    /* Change the grip only while the ring is in the hand. */
    float end = object.TimeOffset + current.TotalTime + SlotShift(pPattern, object.TimeOffset + current.TotalTime);
    float u = 1.0f - (end - Time) / CarryLength(pPattern, &current);
    u = u < 0 ? 0 : u > 1 ? 1 : u;
    return tilt + (next - tilt) * u * u * (3 - 2 * u);
}

void GetFlightPath(PATTERN_INFO* pPattern, int Obj, float Time, float HandleLen, int Whole, FLIGHT_PATH* pPath)
{
    OBJECT_POSITION* pObj = &pPattern->pObjectInfo[Obj];
    THROW_INFO* pThrow;
    POS Now;
    float Start, Span, Catch, FlightEnd, CarryStart, End;
    int k, Last, InAir;

    pPath->Points = 0;
    pPath->Done = 0.0f;
    /* brings the object to the throw it is on at Time */
    GetObjectPosition(pPattern, Obj, Time, HandleLen, &Now);
    pThrow = &pPattern->pThrowInfo[pObj->ThrowIndex];
    Start = pObj->TimeOffset + SlotShift(pPattern, pObj->TimeOffset);
    if (Whole)
    {
        /* up to where the object's next throw starts */
        float Next = pObj->TimeOffset + pThrow->TotalTime + SlotShift(pPattern, pObj->TimeOffset + pThrow->TotalTime);
        Span = Next - Start;
    }
    else
    {
        if (HeldInMultiplex(pPattern, pThrow) || pThrow->TimeInAir == 2 * pPattern->Jugglers ||
            pThrow->TimeInAir == 0)
            return;
        Span = FlightSlots(pPattern, pObj->TimeOffset, pThrow->TimeInAir) - pPattern->CarryTime;
    }
    if (Span <= 0.0f || Time < Start || Time - Start >= Span)
        return;
    /* the flight's points evenly apart up to just short of the catch, then the carry's from just after
     * it: so the line keeps the turn (or the jump) at the catch, and Done goes by points.  Every point
     * is on the same throw, so none moves the object on */
    Catch = Whole ? FlightSlots(pPattern, pObj->TimeOffset, pThrow->TimeInAir) - pPattern->CarryTime : Span;
    if (Catch <= 0.0f || Catch >= Span)
        Catch = Span;
    Last = FLIGHT_SAMPLES - 1;
    InAir = Catch < Span ? (int)(Catch / Span * Last + 0.5f) : Last;
    if (Catch < Span && InAir > Last - 2)
        InAir = Last - 2;
    if (InAir < 1)
        InAir = 1;
    FlightEnd = 0.999f * Catch;
    CarryStart = Catch + 0.001f * Span;
    End = 0.999f * Span;
    for (k = 0; k <= Last; k++)
    {
        float t = k <= InAir ? FlightEnd * k / InAir
                             : CarryStart + (End - CarryStart) * (k - InAir - 1) / (Last - InAir - 1);
        GetObjectPosition(pPattern, Obj, Start + t, HandleLen, &pPath->At[k]);
    }
    pPath->Points = FLIGHT_SAMPLES;
    Time -= Start;
    if (Time <= FlightEnd)
        pPath->Done = Time / FlightEnd * InAir / Last;
    else if (Time < Catch)
        pPath->Done = (float)InAir / Last;
    else if (Time < CarryStart)
        pPath->Done = (float)(InAir + 1) / Last;
    else if (Time < End)
        pPath->Done = (InAir + 1 + (Time - CarryStart) / (End - CarryStart) * (Last - InAir - 1)) / Last;
    else
        pPath->Done = 1.0f;
}

static float AngleBetween(float From, float To)
{
    float d = fmodf(To - From, 360.0f);
    if (d > 180.0f)
        d -= 360.0f;
    if (d < -180.0f)
        d += 360.0f;
    return d;
}

static POS Offset(const POS* pFrom, const POS* pTo)
{
    POS d;
    d.x = pTo->x - pFrom->x;
    d.y = pTo->y - pFrom->y;
    d.z = pTo->z - pFrom->z;
    d.Rot = AngleBetween(pFrom->Rot, pTo->Rot);
    d.Elev = AngleBetween(pFrom->Elev, pTo->Elev);
    return d;
}

void BlendFrom(PATTERN_INFO* pTo, float ToTime, PATTERN_INFO* pFrom, float FromTime, float Slots)
{
    int n = pTo->Objects, i, j, k, h;
    POS* pA = (POS*) malloc(sizeof(POS) * n);
    POS* pB = (POS*) malloc(sizeof(POS) * n);
    int* pMatch = (int*) malloc(sizeof(int) * n);
    int* pTaken = (int*) calloc(n, sizeof(int));
    OBJECT_POSITION* pObjects = (OBJECT_POSITION*) malloc(sizeof(OBJECT_POSITION) * n);

    pTo->BlendSlots = 0.0f;
    for (i = 0; i < n; i++)
    {
        GetObjectPosition(pFrom, i, FromTime, 0.0f, &pA[i]);
        GetObjectPosition(pTo, i, ToTime, 0.0f, &pB[i]);
        pMatch[i] = -1;
    }
    /* the closest pair left, each time */
    for (k = 0; k < n; k++)
    {
        int BestA = -1, BestB = -1;
        float Best = 0.0f;
        for (i = 0; i < n; i++)
        {
            if (pMatch[i] >= 0)
                continue;
            for (j = 0; j < n; j++)
            {
                float dx = pA[i].x - pB[j].x, dy = pA[i].y - pB[j].y, dz = pA[i].z - pB[j].z;
                float d = dx * dx + dy * dy + dz * dz;
                if (!pTaken[j] && (BestA < 0 || d < Best))
                {
                    Best = d;
                    BestA = i;
                    BestB = j;
                }
            }
        }
        pMatch[BestA] = BestB;
        pTaken[BestB] = 1;
    }

    free(pTo->pBlendObjects);
    pTo->pBlendObjects = (POS*) malloc(sizeof(POS) * n);
    for (i = 0; i < n; i++)
    {
        pObjects[i] = pTo->pObjectInfo[pMatch[i]];
        pObjects[i].ObjectType = pFrom->pObjectInfo[i].ObjectType;
        pObjects[i].Look = pFrom->pObjectInfo[i].Look;
        pObjects[i].Decoration = pFrom->pObjectInfo[i].Decoration;
        pTo->pBlendObjects[i] = Offset(&pB[pMatch[i]], &pA[i]);
    }
    memcpy(pTo->pObjectInfo, pObjects, sizeof(OBJECT_POSITION) * n);
    for (h = 0; h < 2 * pTo->Jugglers; h++)
    {
        POS From, To;
        GetHandPositionEx(pFrom, h, FromTime, &From);
        HandPosition(pTo, h, ToTime, &To);
        pTo->BlendHands[h] = Offset(&To, &From);
    }
    pTo->BlendStart = ToTime;
    pTo->BlendSlots = Slots;

    free(pA);
    free(pB);
    free(pMatch);
    free(pTaken);
    free(pObjects);
}

static void ObjectPosition(
    PATTERN_INFO* pPattern, int Obj, float Time, float HandleLen, POS* pPos)
{
    OBJECT_POSITION* pObj = &pPattern->pObjectInfo[Obj];
    THROW_INFO* pThrow;
    int Hands = 2 * pPattern->Jugglers;
    float Now = Time;

    /* Move through the pattern, if required, such that pThrow corresponds to
     * the current throw for this object. */

    while (pPattern->pThrowInfo[pObj->ThrowIndex].TotalTime + pObj->TimeOffset +
        SlotShift(pPattern, pObj->TimeOffset + pPattern->pThrowInfo[pObj->ThrowIndex].TotalTime)
        <= (int) Time)
    {
        int w = pPattern->pThrowInfo[pObj->ThrowIndex].TotalTime;
        pObj->TimeOffset += w;
        pObj->TotalTwist = NormaliseAngle(pObj->TotalTwist +
            GetBallTwistAmount(pPattern, &pPattern->pThrowInfo[pObj->ThrowIndex]));

        pObj->ThrowIndex = pPattern->pThrowInfo[pObj->ThrowIndex].NextThrow;
    }

    pThrow = &pPattern->pThrowInfo[pObj->ThrowIndex];

    if (HeldInMultiplex(pPattern, pThrow))
    {
        float u = (Time - pObj->TimeOffset - SlotShift(pPattern, pObj->TimeOffset)) / pThrow->TotalTime;
        *pPos = pThrow->FromPos;
        HoldInHand(pPattern, pThrow, Now, u, pPos);
        OffsetHandlePosition(pPos, HandleLen, pPos);
    }
    else if (pThrow->TimeInAir == 2 * pPattern->Jugglers || pThrow->TimeInAir == 0)
    {
        *pPos = pThrow->FromPos;
        if (pThrow->TimeInAir != 0)
        {
            /* a held object is in the hand, wherever the hand goes */
            POS HandPos = HandAt(pPattern, pThrow->Slot % Hands, Now);
            pPos->x = HandPos.x;
            pPos->y = HandPos.y;
            pPos->z = HandPos.z;
        }
        OffsetHandlePosition(pPos, HandleLen, pPos);
    }
    else
    {
        float tc = FlightSlots(pPattern, pObj->TimeOffset, pThrow->TimeInAir) - pPattern->CarryTime;
        float BallTwist = GetBallTwistAmount(pPattern, pThrow);
        Time -= pObj->TimeOffset + SlotShift(pPattern, pObj->TimeOffset);
        if (Time < tc)
        {
            /* object in air */
            POS From, To;
            float t, b;

            t = Time / tc;

            OffsetHandlePosition(&pThrow->FromPos, HandleLen, &From);
            OffsetHandlePosition(&pThrow->ToPos, HandleLen, &To);

            b = (To.y - From.y) / tc + pPattern->Alpha * tc;

            pPos->x = (1.0f - t) * From.x + t * To.x;
            pPos->z = (1.0f - t) * From.z + t * To.z;
            if (pThrow->Behind)
            {
                /* forward slowly at first: up behind the back, then over the shoulder */
                float Ahead = (To.x - From.x) * pThrow->ForwardX + (To.z - From.z) * pThrow->ForwardZ;
                float Late = BehindForward(pThrow, t, NULL) - t;
                pPos->x += Late * Ahead * pThrow->ForwardX;
                pPos->z += Late * Ahead * pThrow->ForwardZ;
            }
            if (pThrow->Bounces > 0)
                /* the handle's offset goes along as in a throw */
                pPos->y = BounceY(pPattern, pThrow, pThrow->FromPos.y, Time) +
                    (1.0f - t) * (From.y - pThrow->FromPos.y) + t * (To.y - pThrow->ToPos.y);
            else
                pPos->y = -pPattern->Alpha * Time * Time + b * Time + From.y;

            if (pObj->ObjectType == OBJECT_BALL)
                pPos->Rot = pObj->TotalTwist + t * BallTwist;
            else if (pThrow->Pancake && pObj->ObjectType == OBJECT_RING)
                pPos->Rot = From.Rot + t * NormaliseAngle(To.Rot - From.Rot);
            else
            {
                /* We describe the rotation of a club (or ring) with an
                 * elevation and rotation but don't include a twist.
                 * If we ignore twist for the moment, the orientation at a
                 * rotation of r and an elevation of e can be also be expressed
                 * by rotating the object a further 180 degrees and sort of
                 * mirroring the rotation, e.g.:
                 *    rot = r + 180 and elev = 180 - e
                 * We can easily show that the maths holds, consider the
                 * x, y ,z position of the end of a unit length club.
                 *    y = sin(180 - e) = sin(e)
                 *    x = cos(180 - e) * sin(r + 180) = -cos(e) * - sin(r)
                 *    z = cos(180 - e) * cos(r + 180) = -cos(e) * - cos(r)
                 * When a club is thrown these two potential interpretations
                 * can produce unexpected results.
                 * The approach we adopt is that we try and minimise the amount
                 * of rotation we give a club -- normally this is what happens
                 * when juggling since it's much easier to spin the club.
                 *
                 * When we come to drawing the object the two interpretations
                 * aren't identical, one causes the object to twist a further
                 * 180 about its axis.  We avoid the issue by ensuring our
                 * objects have rotational symmetry of order 2 (e.g. we make
                 * sure clubs have an even number of stripes) this makes the two
                 * interpretations appear identical. */

                float RotAmt = NormaliseAngle(To.Rot - From.Rot);

                if (RotAmt < -90.0f)
                {
                    To.Elev += 180  - 2 * NormaliseAngle(To.Elev);
                    RotAmt += 180.0f;
                }
                else if (RotAmt > 90.0f)
                {
                    To.Elev += 180 - 2 * NormaliseAngle(To.Elev);
                    RotAmt -= 180.0f;
                }

                pPos->Rot = From.Rot + t * RotAmt;
            }

            pPos->Elev = (1.0f - t) * From.Elev + t * To.Elev;
            if (pThrow->Bounces > 0)
                pPos->y += BounceLift(pThrow, pObj->ObjectType, From.Elev, To.Elev, Time, tc);

        }
        else
        {
            THROW_INFO* pNextThrow = &pPattern->pThrowInfo[pThrow->NextThrow];

            if (pPattern->pLocalInfo != NULL)
            {
                /* carried along by a moving juggler */
                JUGGLER_PLACEMENT Place = PlacementAt(pPattern, SlotJuggler(pNextThrow->Slot, pPattern->Jugglers), Now);
                LocalFrames(pPattern);
                *pPos = InterpolateCarry(pPattern, &pPattern->pLocalInfo[pThrow - pPattern->pThrowInfo],
                    &pPattern->pLocalInfo[pNextThrow - pPattern->pThrowInfo], Time - tc);
                PlaceToWorld(&Place, pPos);
            }
            else
                *pPos = InterpolateCarry(pPattern, pThrow, pNextThrow, Time - tc);

            if (pPattern->Throws > pPattern->ThrowLen)
            {
                int Catch = pPattern->pThrowInfo[(pThrow->Slot + pThrow->TimeInAir) % pPattern->ThrowLen].CatchFrom;
                POS Caught = HandCatch(pPattern, Catch >= 0 ? Catch : pObj->ThrowIndex);
                POS Off0, Off1 = BesideHand(pPattern, pNextThrow);
                float Carry = FlightSlots(pPattern, pObj->TimeOffset, pThrow->TotalTime) - tc;
                Off0.x = pThrow->ToPos.x - Caught.x;
                Off0.y = pThrow->ToPos.y - Caught.y;
                Off0.z = pThrow->ToPos.z - Caught.z;
                MoveWithHand(pPattern, pNextThrow->Slot % Hands, Now, &Off0,
                    HeldInMultiplex(pPattern, pNextThrow) ? NULL : &Off1, (Time - tc) / Carry, pPos);
            }

            if (pObj->ObjectType == OBJECT_BALL)
                pPos->Rot = pObj->TotalTwist + BallTwist;

            OffsetHandlePosition(pPos, HandleLen, pPos);
        }
    }
}


/* Alpha is used to represent the acceleration due to gravity (in fact
 * 2 * Alpha is the acceleration).  Alpha is adjusted according to the pattern
 * being juggled.  My preference is to slow down patterns with lots of objects
 * -- they move too fast in realtime.  Also I prefer to see a balance between
 * the size of the figure and the height of objects thrown -- juggling patterns
 * with large numbers of objects under real gravity can mean balls are lobbed
 * severe heights.  Adjusting Alpha achieves both these goals.
 *
 * Basically we pick a height we'd like to see the biggest throw reach and then
 * adjust Alpha to meet this. */

/* How much higher than usual the patterns set up afterwards throw, and how much
 * longer than usual one juggler carries an object */
static float HeightScale = 1.0f;
static float DwellScale = 1.0f;

void SetDwellScale(float Scale)
{
    /* a 1 stays in the air a little */
    DwellScale = Scale < 0.2f ? 0.2f : Scale > 1.6f ? 1.6f : Scale;
}

void SetHeightScale(float Scale)
{
    HeightScale = Scale > 0.0f ? Scale : 1.0f;
}

void SetHeightAndAlpha(PATTERN_INFO* pPattern,
    const int* Site, const EXT_SITE_INFO* pExtInfo, int Len, int Jugglers, int ByFlight)
{
    float H;
    int MaxW = 5;
    int i;

    pPattern->Tempo = 1.0f;

    if (Jugglers > 1)
    {
        /* The same heights as a solo juggler throwing w / J beats; Alpha is
         * per slot, J slots to a beat. */
        float SoloW = 5.0f;
        float Alpha;
        int Hands = 2 * Jugglers, m;
        for (i = 0; i < Len; i++)
        {
            for (m = i; m >= 0; m = ByFlight && pExtInfo != NULL ? pExtInfo[m].NextMember : -1)
            {
                int w = Site != NULL ? Site[i] : pExtInfo[m].Weight;
                if (ByFlight)
                    w += pPattern->HandShift[(i + w) % Hands] - pPattern->HandShift[i % Hands];
                SoloW = max(SoloW, (float) w / Jugglers);
            }
        }

        H = (8.0f * powf(SoloW / 2.0f, 0.8f) + 5.0f) * HeightScale;
        Alpha = (2.0f * H) / powf(SoloW - CARRY_TIME, 2.0f);
        pPattern->Height = Alpha * powf((SoloW - CARRY_TIME) * 0.5f, 2);
        pPattern->Alpha = Alpha / (float) (Jugglers * Jugglers);
        return;
    }

    if (Site != NULL)
    {
        for (i = 0; i < Len; i++)
            MaxW = max(MaxW, Site[i]);
    }
    else
    {
        for (i = 0; i < Len; i++)
            MaxW = max(MaxW, pExtInfo[i].Weight);
    }

    /* H is the ideal max height we'd like our objects to reach.  The formula
     * was developed by trial and error and was simply stolen from Juggle Saver.
     * Alpha is then calculated from the classic displacement formula:
     *   s = 0.5at^2 + ut  (where a = 2 * Alpha)
     * We know u (the velocity) is zero at the peak, and the object should fall
     * H units in half the time of biggest throw weight.
     * Finally we determine the proper height the max throw reaches since this
     * may not be H because capping may be applied (e.g. for max weights less
     * than 5). */

    H = (8.0f * powf(MaxW / 2.0f, 0.8f) + 5.0f) * HeightScale;
    pPattern->Alpha = (2.0f * H) / powf(max(5, MaxW) - CARRY_TIME, 2.0f);
    pPattern->Height = pPattern->Alpha * powf((MaxW - CARRY_TIME) * 0.5f, 2);
}


/* Where positions and spin info is not specified, generate suitable default
 * values. */

int GetDefaultSpins(int Weight)
{
    if (Weight < 3)
        return 0;
    else if (Weight < 4)
        return 1;
    else if (Weight < 7)
        return 2;
    else
        return 3;
}


void GetDefaultFromPosition(unsigned char Side, int Weight, POS* pPos)
{
    if (Weight > 4 && Weight % 2 != 0)
        pPos->x = Side ?  -0.06f : 0.06f;
    else if (Weight == 0 || Weight == 2)
        pPos->x = Side ? 1.6f :  -1.6f;
    else
        pPos->x = Side? 0.24f :  -0.24f;

    pPos->y = (Weight == 2 || Weight == 0) ? -0.25f : 0.0f;

    pPos->Rot = (Weight % 2 == 0 ? -23.5f : 27.0f) * (Side ? -1.0f : 1.0f);

    pPos->Elev = Weight == 1 ? -30.0f : 0.0f;
    pPos->z = 0.0f;
}


void GetDefaultToPosition(unsigned char Side, int Weight, POS* pPos)
{
    if (Weight == 1)
        pPos->x = Side ?  -1.0f : 1.0f;
    else if (Weight % 2 == 0)
        pPos->x = Side ? 2.8f :  -2.8f;
    else
        pPos->x = Side?  -3.1f : 3.1f;

    pPos->y = -0.5f;

    pPos->Rot = (Side ? -35.0f : 35.0f) * (Weight % 2 == 0 ? -1.0f : 1.0f);

    if (Weight < 2)
        pPos->Elev = -30.0f;

    else if (Weight < 4)
        pPos->Elev = 360.0f - 50.0f;
    else if (Weight < 7)
        pPos->Elev = 720.0f - 50.0f;
    else
        pPos->Elev = 360.0f * GetDefaultSpins(Weight) - 50.0f;
    pPos->z = 0.0f;
}


/* Passing defaults, in the thrower's and the catcher's own frame: passes leave
 * from in front of the shoulder and are caught slightly outside it. */

#define PASS_DISTANCE 9.0f       /* between the hand planes of facing jugglers */
#define PASS_CATCH_DAMPING 0.3f  /* share of a pass's horizontal speed the hands follow */
#define PASS_KEEP_RIGHT 0.4f     /* passes keep to the thrower's right, so passes in
                                  * opposite directions along one lane miss */

static int SlotSide(int Slot, int Jugglers)
{
    return (Slot % (2 * Jugglers)) / Jugglers;
}

static int SlotJuggler(int Slot, int Jugglers)
{
    return (Slot % (2 * Jugglers)) % Jugglers;
}

/* Passist's spins: a pass is caught upright, a quarter turn past these. */
int GetDefaultPassSpins(int Weight, int Jugglers)
{
    int Spins = Weight / Jugglers - 2;
    return Spins > 0 ? Spins : 0;
}

static int GetDefaultThrowSpins(int Weight, int Jugglers)
{
    return Weight % Jugglers == 0 ? GetDefaultSpins(Weight / Jugglers)
                                  : GetDefaultPassSpins(Weight, Jugglers);
}

/* Default throw (in the thrower's frame) and catch (in the catcher's frame)
 * positions for the throw at Slot, which stays Flight slots in the air.  With
 * one juggler these are the classic Juggle Saver defaults. */
static void GetDefaultThrowPositions(int Slot, int Weight, int Flight, int Jugglers, POS* pFrom, POS* pTo)
{
    int Side = SlotSide(Slot, Jugglers);

    if (Weight % Jugglers == 0)
    {
        /* A self looks like a solo throw as long as its flight, odd when it
         * crosses: with shifted hands (sync) a crossing 4x throws like a 5
         * from either hand.  Without shifts this is Weight / Jugglers. */
        int Crossing = SlotSide(Slot + Weight, Jugglers) != Side;
        int Solo = Flight / Jugglers;
        if (Solo > 0 && (Solo % 2 == 1) != Crossing)
            Solo++;
        GetDefaultFromPosition(Side, Solo, pFrom);
        GetDefaultToPosition(Side, Solo, pTo);
        return;
    }

    /* A straight pass (right hand to the partner's left, say) flies down the
     * lane on that side and is caught high; a crossing pass goes diagonally
     * through the middle and is caught low.  Tuned so that the passes of the
     * library patterns keep apart in the air (tests/engine/passing_test.cpp). */
    int CatchSide = SlotSide(Slot + Weight, Jugglers);
    int Crossing = CatchSide == Side;

    pFrom->x = (Side ? 1.0f : -1.0f) * (Crossing ? 0.4f : 1.2f);
    pFrom->y = 0.0f;
    pFrom->z = 0.3f;
    pFrom->Rot = 0.0f;
    pFrom->Elev = 0.0f;

    pTo->x = (CatchSide ? 1.0f : -1.0f) * (Crossing ? 0.4f : 1.4f);
    pTo->y = Crossing ? -0.7f : 0.6f;
    pTo->z = 0.3f;
    pTo->Rot = 0.0f;
    pTo->Elev = 360.0f * GetDefaultPassSpins(Flight, Jugglers) + 90.0f;
}

/* Between neighbours on the arc of a feed, from 6 to 8.5 units in steps of
 * 0.5.  A shoulder width (1.9 units) is about 0.4 m, so a unit is about 0.21 m
 * and the widths run from about 1.3 m to 1.8 m. */
#define FEED_SPACING_NARROWEST 6.0f
#define FEED_SPACING_STEP 0.5f
#define METRES_PER_UNIT (0.4f / 1.9f)

/* A JuggleMaster style: for each beat in turn, where the hand catches and then
 * where it throws, in JuggleMaster's units (x outwards from the middle, y up),
 * four numbers a beat.  Rows 0 leaves the throws where JuggleSaver puts them. */
static signed char StyleData[JS_STYLE_MAX_ROWS * 4];
static int StyleRows = 0;

/* A JuggleMaster style unit in JuggleSaver units: across, so that JuggleMaster's
 * Normal catches about where JuggleSaver's own throws do; up, so that a height
 * aimed at JuggleMaster's head (9 units above the hands, its shoulders 6.8)
 * reaches JuggleSaver's (3.1, its shoulders 2.1) */
#define STYLE_UNIT 0.24f
#define STYLE_UNIT_Y 0.34f

void SetJugglingStyle(const signed char* Data, int Rows)
{
    StyleRows = Data == NULL || Rows < 0 ? 0 : Rows > JS_STYLE_MAX_ROWS ? JS_STYLE_MAX_ROWS : Rows;
    if (StyleRows > 0)
        memcpy(StyleData, Data, StyleRows * 4);
}

int GetJugglingStyle(signed char* Data, int MaxRows)
{
    int Rows = StyleRows < MaxRows ? StyleRows : MaxRows;
    if (Rows > 0)
        memcpy(Data, StyleData, Rows * 4);
    return Rows;
}

/* The style row of the throw on Slot: a row a beat for each juggler, and in a
 * sync pattern, as in JuggleMaster, the right hand of each pair (the second
 * throw) takes the first of two rows */
static int StyleBeat(const PATTERN_INFO* pPattern, int Slot)
{
    int Beat = Slot / pPattern->Jugglers, i;
    for (i = 0; i < 2 * pPattern->Jugglers; i++)
        if (pPattern->HandShift[i] != 0)
            return Beat ^ 1;
    return Beat;
}

/* Where the style puts a hand on side Side for the throw on its Beat-th
 * throw: the catch before it (Catch) or the throw itself.  Catches are a
 * little lower, as JuggleSaver's own are. */
static void StylePosition(int Beat, int Catch, int Side, POS* pPos)
{
    const signed char* pRow = &StyleData[(Beat % StyleRows) * 4 + (Catch ? 0 : 2)];
    pPos->x = (Side ? 1.0f : -1.0f) * STYLE_UNIT * pRow[0];
    pPos->y = STYLE_UNIT_Y * pRow[1] - (Catch ? 0.5f : 0.0f);
}

static signed char StyleUnits(float v, float Unit)
{
    float r = floorf(v / Unit + 0.5f);
    return (signed char) (r < -128.0f ? -128.0f : r > 127.0f ? 127.0f : r);
}

int JugglingStyleOf(const char* Site, signed char* Data, int MaxRows)
{
    int Len, Rows = 0, Saved = StyleRows, s, k;
    PASSING_LAYOUT Layout;
    EXT_SITE_INFO* pExt = ParsePatternEx(Site, &Len, &Layout);
    PATTERN_INFO Info;

    if (pExt == NULL)
        return 0;
    if (Layout.Jugglers != 1)
    {
        free(pExt);
        return 0;
    }
    StyleRows = 0;
    InitPatternInfoEx(&Info, NULL, pExt, Len, &Layout);
    StyleRows = Saved;
    free(pExt);

    if (Info.ThrowLen <= MaxRows)
    {
        Rows = Info.ThrowLen;
        for (s = 0; s < Rows; s++)
        {
            /* StylePosition backwards: the throw on s, and the catch of the
             * object that lands on s (none on an empty beat: the throw's) */
            const THROW_INFO* pThrow = &Info.pThrowInfo[s];
            const THROW_INFO* pCatch = NULL;
            float Out = s % 2 ? 1.0f : -1.0f;
            signed char* pRow = &Data[StyleBeat(&Info, s) * 4];
            for (k = 0; k < Rows && pCatch == NULL; k++)
                if (Info.pThrowInfo[k].TimeInAir > 0 && (k + Info.pThrowInfo[k].TimeInAir) % Rows == s)
                    pCatch = &Info.pThrowInfo[k];
            pRow[2] = StyleUnits(Out * pThrow->FromPos.x, STYLE_UNIT);
            pRow[3] = StyleUnits(pThrow->FromPos.y, STYLE_UNIT_Y);
            pRow[0] = pCatch ? StyleUnits(Out * pCatch->ToPos.x, STYLE_UNIT) : pRow[2];
            pRow[1] = pCatch ? StyleUnits(pCatch->ToPos.y + 0.5f, STYLE_UNIT_Y) : pRow[3];
        }
    }
    ReleasePatternInfo(&Info);
    return Rows;
}

static int FeedWidth = FEED_WIDTH_DEFAULT;
#define FeedSpacing (FEED_SPACING_NARROWEST + FEED_SPACING_STEP * FeedWidth)

void SetFeedWidth(int Width)
{
    FeedWidth = Width < 0 ? 0 : Width >= FEED_WIDTHS ? FEED_WIDTHS - 1 : Width;
}

int GetFeedWidth(void)
{
    return FeedWidth;
}

float FeedWidthMetres(int Width)
{
    return (FEED_SPACING_NARROWEST + FEED_SPACING_STEP * Width) * METRES_PER_UNIT;
}

/* How far behind one another jugglers in a file stand: their hands well clear
 * of the back in front of them */
#define FILE_SPACING 6.0f

/* Facing from (x, z) towards (tx, tz) */
static float FacingTowards(float x, float z, float tx, float tz)
{
    return atan2f(tx - x, tz - z) * 180.0f / PI;
}

static void Place(JUGGLER_PLACEMENT* pPlace, float x, float z, float Facing)
{
    pPlace->x = x;
    pPlace->z = z;
    pPlace->Facing = Facing;
}

static void ApplyFormation(PATTERN_INFO* pPattern, const PASSING_LAYOUT* pLayout)
{
    JUGGLER_PLACEMENT* pPlace = pPattern->Placement;
    int J = pPattern->Jugglers;
    int Formation = J == 2 && pLayout->Formation == FORMATION_CIRCLE ? FORMATION_AUTO : pLayout->Formation;
    float cx = 0.0f, cz = 0.0f;
    int j;

    memset(pPattern->Placement, 0, sizeof(pPattern->Placement));
    memset(&pPattern->Track, 0, sizeof(pPattern->Track));
    pPattern->Moves = 0;
    if (J < 2)
        return;
    if (Formation == FORMATION_FEED && J > 2)
    {
        /* the others stand on an arc PASS_DISTANCE from the feeder, each
         * facing the feeder, FeedSpacing apart; the whole feed is turned a
         * little so the default camera does not see the arc end on */
        const float Turn = 35.0f;
        float Step = 2.0f * asinf(FeedSpacing / (2.0f * PASS_DISTANCE)) * 180.0f / PI;
        for (j = 0; j < J; j++)
        {
            int InLine = j < pLayout->Feeder ? j : j - 1;
            float Ang = Step * (InLine - (J - 2) / 2.0f);
            float x = -PASS_DISTANCE / 2.0f, z = 0.0f, Facing = 90.0f;
            if (j != pLayout->Feeder)
            {
                x += PASS_DISTANCE * CosDeg(Ang);
                z = PASS_DISTANCE * SinDeg(Ang);
                Facing = -90.0f - Ang;
            }
            pPlace[j].x = x * CosDeg(Turn) + z * SinDeg(Turn);
            pPlace[j].z = -x * SinDeg(Turn) + z * CosDeg(Turn);
            pPlace[j].Facing = Facing + Turn;
        }
        return;
    }
    switch (Formation)
    {
    case FORMATION_LINE:
        /* 1 and 2 face each other across x, the rest in files behind them */
        for (j = 0; j < J; j++)
        {
            float x = PASS_DISTANCE / 2.0f + (j / 2) * FILE_SPACING;
            Place(&pPlace[j], j % 2 ? x : -x, 0.0f, j % 2 ? -90.0f : 90.0f);
        }
        break;
    case FORMATION_Y:
        /* 1 faces the last two, who stand FeedSpacing apart; the stem runs
         * back from 1 */
        for (j = 0; j < J - 2; j++)
            Place(&pPlace[j], -PASS_DISTANCE / 2.0f - j * FILE_SPACING, 0.0f, 90.0f);
        for (j = J - 2; j < J; j++)
        {
            float z = j == J - 2 ? -FeedSpacing / 2.0f : FeedSpacing / 2.0f;
            float x = sqrtf(PASS_DISTANCE * PASS_DISTANCE - z * z) - PASS_DISTANCE / 2.0f;
            Place(&pPlace[j], x, z, FacingTowards(x, z, pPlace[0].x, 0.0f));
        }
        break;
    case FORMATION_W:
        /* across from each other in turn, neighbours PASS_DISTANCE apart and
         * the ones beside each other FeedSpacing apart; each faces across, the
         * two at the ends their one neighbour */
        {
            float Across = sqrtf(PASS_DISTANCE * PASS_DISTANCE - FeedSpacing * FeedSpacing / 4.0f);
            for (j = 0; j < J; j++)
                Place(&pPlace[j], (j - (J - 1) / 2.0f) * FeedSpacing / 2.0f, j % 2 ? Across / 2.0f : -Across / 2.0f,
                    j % 2 ? 180.0f : 0.0f);
            pPlace[0].Facing = FacingTowards(pPlace[0].x, pPlace[0].z, pPlace[1].x, pPlace[1].z);
            pPlace[J - 1].Facing = FacingTowards(pPlace[J - 1].x, pPlace[J - 1].z, pPlace[J - 2].x, pPlace[J - 2].z);
        }
        break;
    case FORMATION_BACK_TO_BACK:
        /* a ring facing out, backs close together, 1 on the left in profile */
        {
            float R = max(2.5f, ShoulderPos[2] + 1.6f / sinf(PI / J));
            for (j = 0; j < J; j++)
            {
                float Ang = -90.0f + 360.0f * j / J;
                Place(&pPlace[j], R * SinDeg(Ang), R * CosDeg(Ang), Ang);
            }
        }
        break;
    case FORMATION_SIDE_BY_SIDE:
        /* facing the camera, 1 on the left as they see it */
        for (j = 0; j < J; j++)
            Place(&pPlace[j], ((J - 1) / 2.0f - j) * FeedSpacing, 0.0f, 0.0f);
        break;
    default:
        if (J == 2)
        {
            /* face each other across x, so the default camera sees both in profile */
            Place(&pPlace[0], -PASS_DISTANCE / 2.0f, 0.0f, 90.0f);
            Place(&pPlace[1], PASS_DISTANCE / 2.0f, 0.0f, -90.0f);
        }
        else
        {
            /* a circle facing its centre with neighbours PASS_DISTANCE apart;
             * juggler 0 stands at the back facing the camera */
            float R = PASS_DISTANCE / (2.0f * sinf(PI / J));
            for (j = 0; j < J; j++)
            {
                float Ang = 180.0f + 360.0f * j / J;
                Place(&pPlace[j], R * SinDeg(Ang), R * CosDeg(Ang), Ang + 180.0f);
            }
        }
        break;
    }
    if (Formation == FORMATION_BODY || Formation == FORMATION_WEAVE)
    {
        /* the given places, the formation's own for jugglers without any */
        pPattern->Track = pLayout->Track;
        for (j = 0; j < J; j++)
        {
            if (pPattern->Track.Keys[j] == 0)
                continue;
            pPattern->Moves |= pPattern->Track.Keys[j] > 1;
            pPlace[j] = pPattern->Track.Key[j][0].Place;
        }
        return;
    }
    if (Formation == FORMATION_AUTO || Formation == FORMATION_CIRCLE)
        return;
    /* the formation's middle where the camera looks; a Y or W turned as a
     * feed is, so the jugglers do not stand in front of each other */
    for (j = 0; j < J; j++)
    {
        cx += pPlace[j].x / J;
        cz += pPlace[j].z / J;
    }
    for (j = 0; j < J; j++)
    {
        const float Turn = Formation == FORMATION_Y || Formation == FORMATION_W ? 35.0f : 0.0f;
        float x = pPlace[j].x - cx, z = pPlace[j].z - cz;
        pPlace[j].x = x * CosDeg(Turn) + z * SinDeg(Turn);
        pPlace[j].z = -x * SinDeg(Turn) + z * CosDeg(Turn);
        pPlace[j].Facing += Turn;
    }
}

static void PlaceToWorld(const JUGGLER_PLACEMENT* pPlace, POS* pPos)
{
    float s = SinDeg(pPlace->Facing);
    float c = CosDeg(pPlace->Facing);
    float x = pPos->x;
    float z = pPos->z;

    pPos->x = pPlace->x + x * c + z * s;
    pPos->z = pPlace->z - x * s + z * c;
    pPos->Rot += pPlace->Facing;
}

void JugglerToWorld(const PATTERN_INFO* pPattern, int Juggler, POS* pPos)
{
    PlaceToWorld(&pPattern->Placement[Juggler], pPos);
}

static void WorldToPlace(const JUGGLER_PLACEMENT* pPlace, const POS* pWorld, POS* pLocal)
{
    float s = SinDeg(pPlace->Facing);
    float c = CosDeg(pPlace->Facing);
    float dx = pWorld->x - pPlace->x;
    float dz = pWorld->z - pPlace->z;

    *pLocal = *pWorld;
    pLocal->x = dx * c - dz * s;
    pLocal->z = dx * s + dz * c;
    pLocal->Rot = pWorld->Rot - pPlace->Facing;
}

/* A velocity in the frame of a juggler at pPlace */
static void TurnToPlace(const JUGGLER_PLACEMENT* pPlace, const POS* pWorld, POS* pLocal)
{
    float s = SinDeg(pPlace->Facing);
    float c = CosDeg(pPlace->Facing);
    *pLocal = *pWorld;
    pLocal->x = pWorld->x * c - pWorld->z * s;
    pLocal->z = pWorld->x * s + pWorld->z * c;
}

/* Catmull-Rom through p1 and p2 at u (0 to 1), with p0 before and p3 after */
static float Smooth(float p0, float p1, float p2, float p3, float u)
{
    return p1 + 0.5f * u * (p2 - p0 + u * (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3 + u * (3.0f * (p1 - p2) + p3 - p0)));
}

JUGGLER_PLACEMENT PlacementAt(const PATTERN_INFO* pPattern, int Juggler, float Time)
{
    const JUGGLER_TRACK* pTrack = &pPattern->Track;
    int n = pTrack->Keys[Juggler], Period = pTrack->Beats[Juggler], k, i;
    const JUGGLER_KEY* pKey = pTrack->Key[Juggler];
    JUGGLER_PLACEMENT Place;
    float Beat, Times[4], Facing[4];
    const JUGGLER_PLACEMENT* p[4];

    if (!pPattern->Moves || n < 2)
        return pPattern->Placement[Juggler];
    /* the keys either side of the beat, and one more each way */
    Beat = fmodf((Time - pPattern->BeatStart[Juggler]) / pPattern->Jugglers, (float) Period);
    if (Beat < 0.0f)
        Beat += Period;
    for (k = 0; k < n && pKey[k].Beat <= Beat; k++)
        ;
    for (i = 0; i < 4; i++)
    {
        int m = k - 2 + i, Wraps = m < 0 ? -1 : m >= n ? 1 : 0;
        m -= Wraps * n;
        Times[i] = pKey[m].Beat + Wraps * Period;
        p[i] = &pKey[m].Place;
    }
    /* the facing turns the short way from key to key */
    Facing[1] = p[1]->Facing;
    Facing[0] = Facing[1] - NormaliseAngle(p[1]->Facing - p[0]->Facing);
    Facing[2] = Facing[1] + NormaliseAngle(p[2]->Facing - p[1]->Facing);
    Facing[3] = Facing[2] + NormaliseAngle(p[3]->Facing - p[2]->Facing);
    {
        float u = (Beat - Times[1]) / (Times[2] - Times[1]);
        Place.x = Smooth(p[0]->x, p[1]->x, p[2]->x, p[3]->x, u);
        Place.z = Smooth(p[0]->z, p[1]->z, p[2]->z, p[3]->z, u);
        Place.Facing = Smooth(Facing[0], Facing[1], Facing[2], Facing[3], u);
    }
    return Place;
}

void PlaceJugglers(PATTERN_INFO* pPattern, float Time)
{
    int j;
    pPattern->PlacedAt = Time;
    for (j = 0; pPattern->Moves && j < pPattern->Jugglers; j++)
        pPattern->Placement[j] = PlacementAt(pPattern, j, Time);
}

int FormationPlaces(const PATTERN_INFO* pPattern, JUGGLER_PLACEMENT* pPlaces, int Max)
{
    int n = 0, j, k;
    for (j = 0; j < pPattern->Jugglers; j++)
    {
        int Moves = pPattern->Moves && pPattern->Track.Keys[j] > 1;
        float Slots = (float) (pPattern->Track.Beats[j] * pPattern->Jugglers);
        for (k = 0; k < (Moves ? FORMATION_SAMPLES : 1) && n < Max; k++)
            pPlaces[n++] = PlacementAt(pPattern, j, pPattern->BeatStart[j] + Slots * k / FORMATION_SAMPLES);
    }
    return n;
}

void WorldToJuggler(const PATTERN_INFO* pPattern, int Juggler, const POS* pWorld, POS* pLocal)
{
    WorldToPlace(&pPattern->Placement[Juggler], pWorld, pLocal);
}

int JugglerHand(const PATTERN_INFO* pPattern, int Juggler, int Side)
{
    return Juggler + pPattern->Jugglers * Side;
}

/* Overrides the fields of a default position that the pattern gave. */
static void ApplyGivenFields(POS* pPos, const POS* pGiven, unsigned char Fields)
{
    if (Fields & 1) pPos->x = pGiven->x;
    if (Fields & 2) pPos->y = pGiven->y;
    if (Fields & 4) pPos->Rot = pGiven->Rot;
    if (Fields & 8) pPos->Elev = pGiven->Elev;
}

/* Where a ball held while its hand throws the rest of a multiplex is set to
 * start and end, beside the hand on the outside, a ball's width from the hand's
 * own object (where it is drawn is HoldInHand's) */
#define HOLD_ASIDE 0.7f

/* How a throw is set up besides its weight: what the pattern gives for it,
 * and for the throws of a multiplex, an offset towards or away from the
 * juggler (Side) that keeps their flights apart, and the weight of the beat's
 * first throw, whose default release point they all share; how much higher
 * than the default it is thrown and caught (Lift). */
typedef struct
{
    const EXT_SITE_INFO* pExt;
    float Side;
    int FromWeight;
    float Lift;
    int SlotPass;  /* in a multiplex, the weight of a straight pass, else a crossing one, or 0 */
} THROW_SETUP;

/* How much higher a left hand's throw across goes than one its right hand
 * throws across at the same moment, so the two do not meet in the middle;
 * twice that when they are in the air for different times */
#define PASS_LIFT 0.8f

/* How far a pass of the given weight from Slot keeps to the thrower's right,
 * so passes in opposite directions miss: a straight pass PASS_KEEP_RIGHT, a
 * crossing one twice that when the hands are given or it takes whole beats
 * (two at once from opposite corners, "<R3xp 3|L3xp 3>" or "<4p|4p>", would
 * otherwise meet in the middle) and not where a style places it; 0 for a self */
static float PassKeep(const PATTERN_INFO* pPattern, int Slot, int Weight)
{
    int J = pPattern->Jugglers;
    if (Weight == 0 || Weight % J == 0)
        return 0.0f;
    if (SlotSide(Slot, J) != SlotSide(Slot + Weight, J))
        return PASS_KEEP_RIGHT;
    if (pPattern->ByFlight ||
        (FlightSlots(pPattern, Slot, Weight) % J == 0 && pPattern->KeepCrossing && !pPattern->Styled))
        return 2.0f * PASS_KEEP_RIGHT;
    return 0.0f;
}

/* Bounce paths.  Under gravity 2 * Alpha an object leaves height y0 with
 * upward speed v0, falls to BOUNCE_Y and bounces Bounces times, keeping
 * BOUNCE_RESTITUTION of its speed each time, then meets y1 rising (lift,
 * force) or falling after its last peak (the hyper styles).  BounceTime is how
 * long that takes, < 0 if it never meets y1, with the bounce times and the
 * speeds after them in At and Up. */
static float BounceTime(float Alpha, float y0, float v0, float y1, int Bounces, int Falling,
    float* At, float* Up)
{
    float t, v, u, d;
    int k;
    if (y0 < BOUNCE_Y || y1 < BOUNCE_Y)
        return -1.0f;
    t = (v0 + sqrtf(v0 * v0 + 4.0f * Alpha * (y0 - BOUNCE_Y))) / (2.0f * Alpha);
    v = v0 - 2.0f * Alpha * t;
    for (k = 0; k < Bounces; k++)
    {
        At[k] = t;
        Up[k] = -v * BOUNCE_RESTITUTION;
        if (k + 1 < Bounces)
        {
            t += Up[k] / Alpha;
            v = -Up[k];
        }
    }
    u = Up[Bounces - 1];
    d = u * u - 4.0f * Alpha * (y1 - BOUNCE_Y);
    if (d < 0.0f)
        return -1.0f;
    return t + (u + (Falling ? 1.0f : -1.0f) * sqrtf(d)) / (2.0f * Alpha);
}

/* The start speed for a bounce path of time T in the given style: the gentlest
 * one upwards (or a drop) for the lift styles, downwards for the force styles.
 * 0 if there is none. */
static int SolveBounce(float Alpha, float y0, float y1, float T, int Bounces, int Style, float* pV0,
    float* At, float* Up)
{
    const int Steps = 400;
    int Falling = Style == BOUNCE_HYPERLIFT || Style == BOUNCE_HYPERFORCE;
    float Sign = Style == BOUNCE_LIFT || Style == BOUNCE_HYPERLIFT ? 1.0f : -1.0f;
    float Fastest = 4.0f * Alpha * T + 10.0f;
    float PrevV = 0.0f;
    float Prev = BounceTime(Alpha, y0, PrevV, y1, Bounces, Falling, At, Up) - T;
    int PrevOk = Prev > -T;
    int i, k;
    for (i = 1; i <= Steps; i++)
    {
        float v = Sign * Fastest * i / Steps;
        float Took = BounceTime(Alpha, y0, v, y1, Bounces, Falling, At, Up);
        if (Took < 0.0f)
        {
            PrevOk = 0;
            PrevV = v;
            continue;
        }
        if (!PrevOk)
        {
            /* from where it first gets back up to y1: the path that just does */
            float a = PrevV, b = v;
            for (k = 0; k < 30; k++)
            {
                float m = (a + b) / 2.0f;
                if (BounceTime(Alpha, y0, m, y1, Bounces, Falling, At, Up) >= 0.0f)
                    b = m;
                else
                    a = m;
            }
            PrevV = b;
            Prev = BounceTime(Alpha, y0, b, y1, Bounces, Falling, At, Up) - T;
            PrevOk = 1;
        }
        if ((Prev <= 0.0f) != (Took - T <= 0.0f))
        {
            float a = PrevV, b = v;
            float DiffA = Prev;
            for (k = 0; k < 40; k++)
            {
                float m = (a + b) / 2.0f;
                float DiffM = BounceTime(Alpha, y0, m, y1, Bounces, Falling, At, Up) - T;
                if ((DiffM <= 0.0f) == (DiffA <= 0.0f))
                {
                    a = m;
                    DiffA = DiffM;
                }
                else
                    b = m;
            }
            *pV0 = (a + b) / 2.0f;
            BounceTime(Alpha, y0, *pV0, y1, Bounces, Falling, At, Up);
            return 1;
        }
        Prev = Took - T;
        PrevV = v;
    }
    return 0;
}

/* Sets up a bounce throw's path from y0 to y1 in time T (after its plain
 * parabola, which it replaces), as pExt asks.  When the style asked for cannot
 * take that long: its other form thrown the same way (lift and hyperlift, force
 * and hyperforce), then the two thrown the other way, then one bounce fewer;
 * with none left the throw flies as usual. */
static void InitBounce(PATTERN_INFO* pPattern, THROW_INFO* pThrow, const EXT_SITE_INFO* pExt, float y0,
    float y1, float T)
{
    static const int Other[] = {BOUNCE_FORCE, BOUNCE_LIFT, BOUNCE_HYPERFORCE, BOUNCE_HYPERLIFT};
    static const int Form[] = {BOUNCE_HYPERLIFT, BOUNCE_HYPERFORCE, BOUNCE_LIFT, BOUNCE_FORCE};
    float Alpha = pPattern->Alpha;
    int Style, n;
    pThrow->Bounces = 0;
    if (pExt == NULL || (pExt->Flags & HAS_BOUNCE) == 0 || T <= 0.0f)
        return;
    Style = pExt->BounceStyle & 3;
    for (n = min(pExt->Bounces, JS_MAX_BOUNCES); n >= 1; n--)
    {
        int Tries[4] = {Style, Form[Style], Other[Style], Other[Form[Style]]};
        int i;
        for (i = 0; i < 4; i++)
        {
            float v0;
            if (!SolveBounce(Alpha, y0, y1, T, n, Tries[i], &v0, pThrow->BounceAt, pThrow->BounceUp))
                continue;
            pThrow->Bounces = n;
            pThrow->BounceStyle = Tries[i];
            pThrow->FromVelocity.y = v0;
            pThrow->ToVelocity.y = pThrow->BounceUp[n - 1] - 2.0f * Alpha * (T - pThrow->BounceAt[n - 1]);
            pPattern->Bounces = 1;
            return;
        }
    }
    pThrow->Bounces = 0;
}

/* Height of a bounce throw's centre Time slots after it leaves y0 (BounceAt
 * and BounceUp as InitBounce set them) */
static float BounceY(const PATTERN_INFO* pPattern, const THROW_INFO* pThrow, float y0, float Time)
{
    float Alpha = pPattern->Alpha;
    float At0 = pThrow->BounceAt[0];
    int k = pThrow->Bounces - 1;
    if (Time < At0)
    {
        /* the start speed that lands it at BOUNCE_Y at At0 */
        float v0 = (BOUNCE_Y - y0 + Alpha * At0 * At0) / At0;
        return y0 + v0 * Time - Alpha * Time * Time;
    }
    while (k > 0 && Time < pThrow->BounceAt[k])
        k--;
    Time -= pThrow->BounceAt[k];
    return BOUNCE_Y + pThrow->BounceUp[k] * Time - Alpha * Time * Time;
}

/* First-pass setup of throw Index when there are several jugglers: positions
 * from the defaults or the pattern, in the thrower's and catcher's frames,
 * then moved into world space before the velocities are worked out. */
/* How much higher a pass from From to To, t1 slots in the air, must go to
 * clear every juggler's head but Skip0's and Skip1's by a ball and a head's
 * width */
#define HEAD_Y 3.35f
#define HEAD_CLEARANCE 1.0f
static float OverHeads(const PATTERN_INFO* pPattern, const POS* pFrom, const POS* pTo, float Thrown, float t1,
    int Skip0, int Skip1)
{
    const int Steps = 32;
    float Lift = 0.0f, vy = pPattern->Alpha * t1 + (pTo->y - pFrom->y) / t1;
    int j, k;
    for (j = 0; j < pPattern->Jugglers; j++)
    {
        if (j == Skip0 || j == Skip1)
            continue;
        for (k = 1; k < Steps; k++)
        {
            /* the head above the middle of the body, where the juggler is then */
            float t = t1 * k / Steps, u = (float) k / Steps;
            JUGGLER_PLACEMENT Place = PlacementAt(pPattern, j, Thrown + t);
            POS Head;
            memset(&Head, 0, sizeof(Head));
            Head.z = -ShoulderPos[2];
            PlaceToWorld(&Place, &Head);
            float dx = pFrom->x + u * (pTo->x - pFrom->x) - Head.x;
            float dz = pFrom->z + u * (pTo->z - pFrom->z) - Head.z;
            float Across = dx * dx + dz * dz, y, Need;
            if (Across >= HEAD_CLEARANCE * HEAD_CLEARANCE)
                continue;
            y = pFrom->y + vy * t - pPattern->Alpha * t * t;
            Need = HEAD_Y + sqrtf(HEAD_CLEARANCE * HEAD_CLEARANCE - Across);
            Lift = max(Lift, Need - y);
        }
    }
    return Lift;
}

/* Each throw where it leaves in the thrower's frame at the throw, and where
 * it is caught in the catcher's at the catch */
static void LocalFrames(PATTERN_INFO* pPattern)
{
    int J = pPattern->Jugglers, k;
    if (pPattern->pLocalInfo == NULL || pPattern->LocalReady)
        return;
    for (k = 0; k < pPattern->Throws; k++)
    {
        const THROW_INFO* pWorld = &pPattern->pThrowInfo[k];
        THROW_INFO* pLocal = &pPattern->pLocalInfo[k];
        int Slot = pWorld->Slot, w = pWorld->TimeInAir;
        float Thrown = (float) (Slot + SlotShift(pPattern, Slot));
        JUGGLER_PLACEMENT From = PlacementAt(pPattern, SlotJuggler(Slot, J), Thrown);
        JUGGLER_PLACEMENT To = PlacementAt(pPattern, SlotJuggler(Slot + w, J),
            Thrown + FlightSlots(pPattern, Slot, w) - pPattern->CarryTime);
        *pLocal = *pWorld;
        WorldToPlace(&From, &pWorld->FromPos, &pLocal->FromPos);
        TurnToPlace(&From, &pWorld->FromVelocity, &pLocal->FromVelocity);
        WorldToPlace(&To, &pWorld->ToPos, &pLocal->ToPos);
        TurnToPlace(&To, &pWorld->ToVelocity, &pLocal->ToVelocity);
    }
    pPattern->LocalReady = 1;
}

/* Where a throw from behind the back leaves its hand, in the thrower's frame: behind the lower
 * back, Out towards the shoulder it goes over (Side as SlotSide); across and up only where the
 * pattern gives no position (Given as ApplyGivenFields' Fields).  A self goes a little out; a
 * pass, which goes over the shoulder past the head, out behind the shoulder blade.  The object
 * lies across the back, away from the arm that throws it (from ThrowSide), so that a club points
 * out of the body */
#define BEHIND_OUT 0.5f
#define BEHIND_OUT_BOUNCE 0.9f
#define BEHIND_OUT_PASS 1.3f
#define BEHIND_BACK 1.4f
/* From there to in front of the shoulders */
#define BEHIND_PAST (BEHIND_BACK + 0.3f)
/* A pass from behind the back rises behind it for this share of its time in the air, then speeds
 * up forward over this share, and goes on to its catch at a steady speed, as a pass does */
#define BEHIND_PASS_WAIT 0.15f
#define BEHIND_PASS_RAMP 0.2f

static void BehindTheBack(int Side, int ThrowSide, float Out, unsigned char Given, POS* pFrom)
{
    if ((Given & 1) == 0)
        pFrom->x = Side ? Out : -Out;
    if ((Given & 2) == 0)
        pFrom->y = -0.2f;
    if ((Given & 4) == 0)
        pFrom->Rot = ThrowSide ? -90.0f : 90.0f;
    pFrom->z = -ShoulderPos[2] - BEHIND_BACK;
}

/* A throw from behind the back goes forward (ForwardX, ForwardZ) slowly at first (BehindForward,
 * GetObjectPosition), none of it at the throw, so that it rises behind the back.  A self goes
 * forward as the thrower faces, as its time in the air to the power Ease, past the body by just
 * under half way however far it goes.  A Pass goes towards its catch, and on from over the shoulder
 * at a steady speed.  A throw down to bounce past the side flies Straight as any throw does. */
static void BehindVelocities(THROW_INFO* pThrow, int Straight, int Pass, float FacingDeg, float t1)
{
    float dx = pThrow->ToPos.x - pThrow->FromPos.x, dz = pThrow->ToPos.z - pThrow->FromPos.z, Ahead, EndSpeed;
    if (Pass)
        FacingDeg = FacingTowards(pThrow->FromPos.x, pThrow->FromPos.z, pThrow->ToPos.x, pThrow->ToPos.z);
    pThrow->ForwardX = SinDeg(FacingDeg);
    pThrow->ForwardZ = CosDeg(FacingDeg);
    Ahead = dx * pThrow->ForwardX + dz * pThrow->ForwardZ;
    pThrow->Ease = Straight ? 1.0f : Ahead > 0.0f ? max(2.0f, logf(BEHIND_PAST / Ahead) / logf(0.45f)) : 2.0f;
    pThrow->Wait = Pass && !Straight ? BEHIND_PASS_WAIT : 0.0f;
    pThrow->Ramp = Pass && !Straight ? BEHIND_PASS_RAMP : 0.0f;
    BehindForward(pThrow, 1.0f, &EndSpeed);
    pThrow->FromVelocity.x = (dx - Ahead * pThrow->ForwardX) / t1;
    pThrow->FromVelocity.z = (dz - Ahead * pThrow->ForwardZ) / t1;
    pThrow->ToVelocity.x = pThrow->FromVelocity.x + EndSpeed * Ahead * pThrow->ForwardX / t1;
    pThrow->ToVelocity.z = pThrow->FromVelocity.z + EndSpeed * Ahead * pThrow->ForwardZ / t1;
}

static void SetPancakeAngles(const EXT_SITE_INFO* pExt, POS* from, POS* to)
{
    if (!pExt || !(pExt->Flags & HAS_PANCAKE))
        return;
    if (!(pExt->FromFields & 4)) from->Rot = 0;
    if (!(pExt->ToFields & 4)) to->Rot = from->Rot;
    if (!(pExt->FromFields & 8)) from->Elev = 0;
    if (!(pExt->ToFields & 8)) to->Elev = 0;
    to->Elev = 360.0f * pExt->Spins + NormaliseAngle(to->Elev);
}

static int Behind(const EXT_SITE_INFO* pExt)
{
    return pExt != NULL && (pExt->Flags & HAS_BEHIND) != 0;
}

static void InitPassingThrow(PATTERN_INFO* pPattern, int Index, int Weight,
    const THROW_SETUP* pSetup, float Spread)
{
    const EXT_SITE_INFO* pExt = pSetup->pExt;
    THROW_INFO* pThrow = &pPattern->pThrowInfo[Index];
    int Slot = pThrow->Slot;
    int J = pPattern->Jugglers;
    int Thrower = SlotJuggler(Slot, J);
    int Catcher = SlotJuggler(Slot + Weight, J);
    POS From, To, LocalTo;
    float t1, RotAmt, FlightElev;
    int FixedFrom;
    int Flight = FlightSlots(pPattern, Slot, Weight);
    /* where the thrower is at the throw and the catcher at the catch */
    float Thrown = (float) (Slot + SlotShift(pPattern, Slot));
    JUGGLER_PLACEMENT ThrowerPlace = PlacementAt(pPattern, Thrower, Thrown);
    JUGGLER_PLACEMENT CatcherPlace = PlacementAt(pPattern, Catcher, Thrown + Flight - pPattern->CarryTime);

    GetDefaultThrowPositions(Slot, Weight, Flight, J, &From, &To);
    if (pSetup->FromWeight != Weight)
    {
        POS Unused;
        GetDefaultThrowPositions(Slot, pSetup->FromWeight,
            FlightSlots(pPattern, Slot, pSetup->FromWeight), J, &From, &Unused);
    }
    if (pExt != NULL && (pExt->Flags & HAS_FROM_POS) != 0)
        ApplyGivenFields(&From, &pExt->FromPos, pExt->FromFields);
    if (pExt != NULL && (pExt->Flags & HAS_TO_POS) != 0)
        ApplyGivenFields(&To, &pExt->ToPos, pExt->ToFields);
    if (pExt != NULL && (pExt->Flags & HAS_SPINS) != 0)
        To.Elev = 360.0f * pExt->Spins + NormaliseAngle(To.Elev);
    if (StyleRows > 0)
    {
        StylePosition(StyleBeat(pPattern, Slot), 0, SlotSide(Slot, J), &From);
        StylePosition(StyleBeat(pPattern, Slot + Weight), 1, SlotSide(Slot + Weight, J), &To);
    }
    /* a self over the shoulder on the side it is caught, as the thrower sees it, and a pass over
     * the shoulder across from the hand that throws it; the throw leaves from there, as from a
     * position the pattern gives */
    pThrow->Behind = Behind(pExt);
    FixedFrom = pThrow->Behind || (pExt != NULL && (pExt->Flags & HAS_FROM_POS) != 0);
    if (pThrow->Behind)
    {
        POS Seen = To;
        PlaceToWorld(&CatcherPlace, &Seen);
        WorldToPlace(&ThrowerPlace, &Seen, &Seen);
        int Pass = Thrower != Catcher;
        float Out = Pass ? BEHIND_OUT_PASS : (pExt->Flags & HAS_BOUNCE) != 0 ? BEHIND_OUT_BOUNCE : BEHIND_OUT;
        BehindTheBack(Pass ? !SlotSide(Slot, J) : Seen.x > 0.0f, SlotSide(Slot, J), Out,
            (pExt->Flags & HAS_FROM_POS) != 0 ? pExt->FromFields : 0, &From);
    }
    SetPancakeAngles(pExt, &From, &To);
    /* given positions stay; with hands given the throw moves too */
    if (pExt == NULL || (pExt->Flags & HAS_TO_POS) == 0)
        To.x += To.x < 0.0f ? -Spread : Spread;
    /* a multiplex's throws leave the hand as its first does, and not at all
     * where a multiplex leaves the hand together (below) */
    if (Index < pPattern->ThrowLen)
        pThrow->Spread = Spread;
    if (pPattern->ByFlight && !FixedFrom &&
        PassKeep(pPattern, Slot, pSetup->SlotPass) <= PASS_KEEP_RIGHT)
    {
        float FromSpread = pPattern->pThrowInfo[Slot].Spread;
        From.x += From.x < 0.0f ? -FromSpread : FromSpread;
    }
    if (Weight == 2 * J && pSetup->Side != 0.0f && (pExt == NULL || (pExt->Flags & HAS_TO_POS) == 0))
        To.x += SlotSide(Slot, J) ? HOLD_ASIDE : -HOLD_ASIDE;
    if (!FixedFrom)
        From.y += pSetup->Lift;
    if (pExt == NULL || (pExt->Flags & HAS_TO_POS) == 0)
        To.y += pSetup->Lift;

    pThrow->IsPass = Weight % J != 0;

    /* Twist the way the solo rule would, seen from the thrower */
    LocalTo = To;
    PlaceToWorld(&CatcherPlace, &LocalTo);
    WorldToPlace(&ThrowerPlace, &LocalTo, &LocalTo);
    pThrow->TwistSign = From.x > LocalTo.x ? 1.0f : -1.0f;

    PlaceToWorld(&ThrowerPlace, &From);
    PlaceToWorld(&CatcherPlace, &To);

    /* a multiplex's throws keep the same offset in the thrower's frame all
     * the way; a pass goes in front of a self, so they never meet */
    {
        float Facing = ThrowerPlace.Facing;
        float Side = Weight == 2 * J ? 0.0f : pSetup->Side;
        float dx = Side * SinDeg(Facing);
        float dz = Side * CosDeg(Facing);
        if (!FixedFrom)
        {
            From.x += dx;
            From.z += dz;
        }
        if (pExt == NULL || (pExt->Flags & HAS_TO_POS) == 0)
        {
            To.x += dx;
            To.z += dz;
        }
    }
    if (Weight == 2 * J && pSetup->Side != 0.0f && !FixedFrom)
    {
        /* beside where the hand throws the rest, on the outside */
        float Facing = ThrowerPlace.Facing;
        float Out = SlotSide(Slot, J) ? HOLD_ASIDE : -HOLD_ASIDE;
        From = pPattern->pThrowInfo[Slot].FromPos;
        From.x += Out * CosDeg(Facing);
        From.z -= Out * SinDeg(Facing);
    }
    if (pThrow->IsPass || pSetup->SlotPass != 0)
    {
        /* the thrower's right is -x in its own frame.  A multiplex with a
         * crossing pass leaves the hand together, as far right as a straight
         * pass: further, the hand would catch its objects that far from it,
         * and reach further for it.  A straight pass keeps right on its own. */
        float Facing = ThrowerPlace.Facing;
        int Multiplex = Index >= pPattern->ThrowLen || pThrow->NextMember >= 0;
        float Keep = pThrow->IsPass ? PassKeep(pPattern, Slot, Weight) : 0.0f;
        float Together = Multiplex ? PassKeep(pPattern, Slot, pSetup->SlotPass) : 0.0f;
        float Release = Together > PASS_KEEP_RIGHT ? PASS_KEEP_RIGHT : Keep;
        float RightX, RightZ;
        /* a held ball is already beside the hand's object, which has moved */
        if (Weight == 2 * J && pSetup->Side != 0.0f)
            Release = 0.0f;
        /* where the thrower need not face the catcher, to the right of the
         * way the pass goes */
        if (pPattern->Formation >= FORMATION_LINE && Thrower != Catcher)
            Facing = FacingTowards(ThrowerPlace.x, ThrowerPlace.z, CatcherPlace.x, CatcherPlace.z);
        /* positions the pattern gives stay where they are */
        RightX = -CosDeg(Facing) * Release;
        RightZ = SinDeg(Facing) * Release;
        if (!FixedFrom)
        {
            From.x += RightX;
            From.z += RightZ;
        }
        /* a self of the multiplex lands as far right as it leaves, so it
         * flies as it would have */
        if (!pThrow->IsPass)
            Keep = Release;
        RightX = -CosDeg(Facing) * Keep;
        RightZ = SinDeg(Facing) * Keep;
        if (pExt == NULL || (pExt->Flags & HAS_TO_POS) == 0)
        {
            To.x += RightX;
            To.z += RightZ;
        }
    }
    if (pThrow->IsPass && pPattern->Formation >= FORMATION_LINE &&
        (pExt == NULL || (pExt->Flags & (HAS_FROM_POS | HAS_TO_POS | HAS_BOUNCE)) == 0))
    {
        /* past a juggler in the way over their shoulder, to the right of the
         * way it goes, as far as a head's width; over what is left */
        float t1 = Flight - pPattern->CarryTime, Shift = 0.0f, Lift;
        float Way = FacingTowards(From.x, From.z, To.x, To.z);
        float RightX = -CosDeg(Way), RightZ = SinDeg(Way);
        while (Shift < HEAD_CLEARANCE && OverHeads(pPattern, &From, &To, Thrown, t1, Thrower, Catcher) > 0.0f)
        {
            Shift += 0.1f;
            From.x += 0.1f * RightX;
            From.z += 0.1f * RightZ;
            To.x += 0.1f * RightX;
            To.z += 0.1f * RightZ;
        }
        Lift = OverHeads(pPattern, &From, &To, Thrown, t1, -1, -1);
        From.y += Lift;
        To.y += Lift;
    }
    pThrow->FromPos = From;
    pThrow->ToPos = To;
    pPattern->LocalReady = 0;

    if (Weight == 0 || Weight == 2 * J)
        return;

    /* See SetHeightAndAlpha and InitPatternInfo for the parabola */
    t1 = Flight - pPattern->CarryTime;
    pThrow->FromVelocity.y = pPattern->Alpha * t1 + (To.y - From.y) / t1;
    pThrow->ToVelocity.y = pThrow->FromVelocity.y - 2.0f * pPattern->Alpha * t1;
    pThrow->FromVelocity.x = pThrow->ToVelocity.x = (To.x - From.x) / t1;
    pThrow->FromVelocity.z = pThrow->ToVelocity.z = (To.z - From.z) / t1;
    if (pThrow->Behind)
        BehindVelocities(pThrow, (pExt->Flags & HAS_BOUNCE) != 0, Thrower != Catcher, ThrowerPlace.Facing, t1);

    /* Spin rates of the flight GetObjectPosition draws, which turns the club
     * the short way round; a pass ends with the catch absorbing the spin. */
    RotAmt = NormaliseAngle(To.Rot - From.Rot);
    FlightElev = To.Elev;
    if (RotAmt < -90.0f || RotAmt > 90.0f)
    {
        FlightElev += 180.0f - 2.0f * NormaliseAngle(To.Elev);
        RotAmt += RotAmt < 0.0f ? 180.0f : -180.0f;
    }
    pThrow->FromVelocity.Rot = RotAmt / t1;
    pThrow->FromVelocity.Elev = (FlightElev - From.Elev) / t1;
    InitBounce(pPattern, pThrow, pExt, From.y, To.y, t1);

    if (pThrow->IsPass)
    {
        pThrow->FromVelocity.x *= PASS_CATCH_DAMPING;
        pThrow->FromVelocity.z *= PASS_CATCH_DAMPING;
        pThrow->ToVelocity.x *= PASS_CATCH_DAMPING;
        pThrow->ToVelocity.z *= PASS_CATCH_DAMPING;
        pThrow->ToVelocity.Rot = 0.0f;
        pThrow->ToVelocity.Elev = 0.0f;
    }
    else
    {
        pThrow->ToVelocity.Rot = pThrow->FromVelocity.Rot;
        pThrow->ToVelocity.Elev = pThrow->FromVelocity.Elev;
    }

    if (pExt != NULL && (pExt->Flags & HAS_SNATCH) != 0)
    {
        /* the snatch is sideways in the catcher's frame */
        float Facing = CatcherPlace.Facing;
        pThrow->ToVelocity.x = pExt->SnatchX * CosDeg(Facing);
        pThrow->ToVelocity.z = -pExt->SnatchX * SinDeg(Facing);
        pThrow->ToVelocity.y = pExt->SnatchY;
    }
}

/* The closest two objects in flight get over one period of the pattern, and
 * the slots they were thrown from.  Leaves the pattern's animation state as it
 * found it. */
static float ClosestInFlightEx(PATTERN_INFO* pPattern, int* pSlotA, int* pSlotB, float Clearance, float* pShortfall,
    const unsigned char* pFixed);

static float ClosestInFlight(PATTERN_INFO* pPattern, int* pSlotA, int* pSlotB)
{
    return ClosestInFlightEx(pPattern, pSlotA, pSlotB, 0.0f, NULL, NULL);
}

/* Whether two objects at Time are of one multiplex, just thrown together or
 * about to be caught together by one hand, within a carry of the hand */
static int Together(const PATTERN_INFO* pPattern, int a, int b, float Time)
{
    const OBJECT_POSITION* pA = &pPattern->pObjectInfo[a];
    const OBJECT_POSITION* pB = &pPattern->pObjectInfo[b];
    const THROW_INFO* pTA = &pPattern->pThrowInfo[pA->ThrowIndex];
    const THROW_INFO* pTB = &pPattern->pThrowInfo[pB->ThrowIndex];
    float Since = Time - (pA->TimeOffset + SlotShift(pPattern, pA->TimeOffset));
    float Left = FlightSlots(pPattern, pA->TimeOffset, pTA->TimeInAir) - pPattern->CarryTime - Since;
    return (pA->TimeOffset == pB->TimeOffset && pTA->Slot == pTB->Slot && Since < pPattern->CarryTime) ||
        (pA->TimeOffset + pTA->TimeInAir == pB->TimeOffset + pTB->TimeInAir &&
            (pTA->Slot + pTA->TimeInAir) % pPattern->ThrowLen == (pTB->Slot + pTB->TimeInAir) % pPattern->ThrowLen &&
            Left < pPattern->CarryTime);
}

/* ClosestInFlight, also adding up by how much pairs come closer than
 * Clearance over the samples, and leaving out pairs of throws pFixed marks
 * (whose places the pattern gives) */
static float ClosestInFlightEx(PATTERN_INFO* pPattern, int* pSlotA, int* pSlotB, float Clearance, float* pShortfall,
    const unsigned char* pFixed)
{
    const int Steps = 16;
    size_t Size = sizeof(OBJECT_POSITION) * pPattern->Objects;
    OBJECT_POSITION* pSaved = (OBJECT_POSITION*) malloc(Size);
    POS* pPos = (POS*) malloc(sizeof(POS) * pPattern->Objects);
    unsigned char* pAir = (unsigned char*) malloc(pPattern->Objects);
    float Best = 1e9f;
    int k, i, j;

    if (pShortfall != NULL)
        *pShortfall = 0.0f;
    memcpy(pSaved, pPattern->pObjectInfo, Size);
    for (k = 0; k < pPattern->ThrowLen * Steps; k++)
    {
        float Time = PatternStartTime(pPattern) + (float) k / Steps;
        for (i = 0; i < pPattern->Objects; i++)
        {
            const OBJECT_POSITION* pObj = &pPattern->pObjectInfo[i];
            const THROW_INFO* pThrow;
            GetObjectPosition(pPattern, i, Time, 0.0f, &pPos[i]);
            pThrow = &pPattern->pThrowInfo[pObj->ThrowIndex];
            /* not before its first throw, while it waits in the hand */
            float Since = Time - (pObj->TimeOffset + SlotShift(pPattern, pObj->TimeOffset));
            pAir[i] = pThrow->TimeInAir != 0 && pThrow->TimeInAir != 2 * pPattern->Jugglers && Since >= 0.0f &&
                Since < FlightSlots(pPattern, pObj->TimeOffset, pThrow->TimeInAir) - pPattern->CarryTime;
        }
        for (i = 0; i < pPattern->Objects; i++)
        {
            for (j = i + 1; j < pPattern->Objects; j++)
            {
                float dx, dy, dz, d;
                if (!pAir[i] || !pAir[j] || Together(pPattern, i, j, Time))
                    continue;
                dx = pPos[i].x - pPos[j].x;
                dy = pPos[i].y - pPos[j].y;
                dz = pPos[i].z - pPos[j].z;
                d = sqrtf(dx * dx + dy * dy + dz * dz);
                if (pFixed != NULL && pFixed[pPattern->pObjectInfo[i].ThrowIndex] &&
                    pFixed[pPattern->pObjectInfo[j].ThrowIndex])
                    continue;
                if (pShortfall != NULL && d < Clearance)
                    *pShortfall += Clearance - d;
                if (d < Best)
                {
                    Best = d;
                    *pSlotA = pPattern->pObjectInfo[i].ThrowIndex;
                    *pSlotB = pPattern->pObjectInfo[j].ThrowIndex;
                }
            }
        }
    }
    memcpy(pPattern->pObjectInfo, pSaved, Size);
    free(pAir);
    free(pPos);
    free(pSaved);
    return Best;
}

static void CatchAllTogether(PATTERN_INFO* pPattern);

/* How far the hands get from the shoulders over a repeat of the pattern, as
 * the renderers place them; their arms reach HAND_REACH */
#define HAND_REACH (1.9f + 2.3f)
static float HandReach(PATTERN_INFO* pPattern)
{
    const int Steps = 16;
    OBJECT_POSITION Saved[JS_MAX_HANDS];
    float Worst = 0.0f;
    int Hands = 2 * pPattern->Jugglers, k, h;

    memcpy(Saved, pPattern->Hands, sizeof(Saved));
    for (k = 0; k < pPattern->ThrowLen * Steps; k++)
    {
        float Time = PatternStartTime(pPattern) + (float) k / Steps;
        for (h = 0; h < Hands; h++)
        {
            POS Pos, Local;
            float dx, dy, dz;
            JUGGLER_PLACEMENT Place = PlacementAt(pPattern, h % pPattern->Jugglers, Time);
            GetHandPositionEx(pPattern, h, Time, &Pos);
            WorldToPlace(&Place, &Pos, &Local);
            dx = Local.x - (h / pPattern->Jugglers ? 0.95f : -0.95f);
            dy = Local.y - 2.1f;
            dz = Local.z + 1.7f;
            Worst = max(Worst, sqrtf(dx * dx + dy * dy + dz * dz));
        }
    }
    memcpy(pPattern->Hands, Saved, sizeof(Saved));
    return Worst;
}

/* The passes, and the multiplexes that go with them, at their places with no
 * spread */
static void PlacePasses(PATTERN_INFO* pPattern, const THROW_SETUP* pSetup)
{
    int s;
    for (s = 0; s < pPattern->Throws; s++)
    {
        if (pPattern->pThrowInfo[s].IsPass || pSetup[s].SlotPass != 0)
            InitPassingThrow(pPattern, s, pPattern->pThrowInfo[s].TimeInAir, &pSetup[s], 0.0f);
    }
    CatchAllTogether(pPattern);
}

/* The object the hand catches on each beat: the one it goes for if it lands on
 * that beat, otherwise any that does.  With hands given, a catch the pattern
 * gives first; then, with CatchSelf, a self, which comes where the hand would
 * be anyway (as CatchTogether places them) */
static void ChooseCatches(PATTERN_INFO* pPattern)
{
    THROW_INFO* pInfo = pPattern->pThrowInfo;
    int Hold = 2 * pPattern->Jugglers, i, k;
    for (i = 0; i < pPattern->ThrowLen; i++)
    {
        pInfo[i].CatchFrom = -1;
        for (k = 0; k < pPattern->Throws && pInfo[i].TimeInAir != 0; k++)
        {
            int Current = pInfo[i].CatchFrom;
            int Better;
            if (pInfo[k].TimeInAir == 0 || pInfo[k].TimeInAir == Hold ||
                (pInfo[k].Slot + pInfo[k].TimeInAir) % pPattern->ThrowLen != i)
                continue;
            if (Current < 0)
                Better = 1;
            else if (pPattern->ByFlight && pInfo[k].GivenCatch != pInfo[Current].GivenCatch)
                Better = pInfo[k].GivenCatch;
            else if (pPattern->CatchSelf && pInfo[k].IsPass != pInfo[Current].IsPass)
                Better = !pInfo[k].IsPass;
            else
                Better = k == pInfo[i].PrevThrow;
            if (Better)
                pInfo[i].CatchFrom = k;
        }
    }
}

/* Every throw at its place with no spread, and the catches the hands go for */
static void PlaceThrows(PATTERN_INFO* pPattern, const THROW_SETUP* pSetup)
{
    int s;
    for (s = 0; s < pPattern->Throws; s++)
        InitPassingThrow(pPattern, s, pPattern->pThrowInfo[s].TimeInAir, &pSetup[s], 0.0f);
    CatchAllTogether(pPattern);
    ChooseCatches(pPattern);
}

/* Whether a hand catches a pass and a self together somewhere */
static int MixedCatches(const PATTERN_INFO* pPattern)
{
    const THROW_INFO* pInfo = pPattern->pThrowInfo;
    int Hold = 2 * pPattern->Jugglers, i, k;
    for (i = 0; i < pPattern->ThrowLen; i++)
    {
        int Selfs = 0, Passes = 0;
        for (k = 0; k < pPattern->Throws; k++)
        {
            if (pInfo[k].TimeInAir == 0 || pInfo[k].TimeInAir == Hold ||
                (pInfo[k].Slot + pInfo[k].TimeInAir) % pPattern->ThrowLen != i)
                continue;
            Passes += pInfo[k].IsPass;
            Selfs += !pInfo[k].IsPass;
        }
        if (Selfs > 0 && Passes > 0)
            return 1;
    }
    return 0;
}

/* Without hands given, whole-beat crossing passes keep to the right
 * (InitPassingThrow) only where that brings the objects in flight further
 * apart, short of the clearance SeparatePasses aims for, without taking a hand
 * beyond the arm's reach (or further beyond it than it is without) */
static void ChooseKeepCrossing(PATTERN_INFO* pPattern, const THROW_SETUP* pSetup)
{
    const float Enough = 0.68f + 0.05f;
    int J = pPattern->Jugglers, Slots[2], Any = 0, s;
    float With, Without, Reach;

    for (s = 0; s < pPattern->ThrowLen && !pPattern->ByFlight; s++)
    {
        const THROW_INFO* pThrow = &pPattern->pThrowInfo[s];
        Any |= pThrow->IsPass && SlotSide(s, J) == SlotSide(s + pThrow->TimeInAir, J) &&
            FlightSlots(pPattern, s, pThrow->TimeInAir) % J == 0;
    }
    if (!Any)
        return;
    With = min(ClosestInFlight(pPattern, &Slots[0], &Slots[1]), Enough);
    Reach = HandReach(pPattern);
    pPattern->KeepCrossing = 0;
    PlacePasses(pPattern, pSetup);
    Without = min(ClosestInFlight(pPattern, &Slots[0], &Slots[1]), Enough);
    if (With > Without + 1e-4f && Reach <= max(HAND_REACH, HandReach(pPattern)))
    {
        pPattern->KeepCrossing = 1;
        PlacePasses(pPattern, pSetup);
    }
}

/* The throw to move for throw s: s, or where s is caught together with others
 * beside the hand's catch (CatchTogether), that catch, which they all follow */
static int Mover(const PATTERN_INFO* pPattern, int s)
{
    const THROW_INFO* pInfo = pPattern->pThrowInfo;
    int Beat = (pInfo[s].Slot + pInfo[s].TimeInAir) % pPattern->ThrowLen, c = pInfo[Beat].CatchFrom, n = 0, k;
    if (pPattern->Throws == pPattern->ThrowLen || c < 0 || c == s || !pInfo[c].IsPass)
        return s;
    for (k = 0; k < pPattern->Throws; k++)
        n += pInfo[k].TimeInAir != 0 && pInfo[k].TimeInAir != 2 * pPattern->Jugglers &&
            (pInfo[k].Slot + pInfo[k].TimeInAir) % pPattern->ThrowLen == Beat;
    return n > 1 ? c : s;
}

/* Throw s placed with its spread, and the rest of its multiplex with theirs
 * when it is the first (they leave the hand as it does) */
static void MoveThrow(PATTERN_INFO* pPattern, int s, const THROW_SETUP* pSetup, const float* pSpread)
{
    int m;
    InitPassingThrow(pPattern, s, pPattern->pThrowInfo[s].TimeInAir, &pSetup[s], pSpread[s]);
    for (m = s < pPattern->ThrowLen ? pPattern->pThrowInfo[s].NextMember : -1; m >= 0;
         m = pPattern->pThrowInfo[m].NextMember)
        InitPassingThrow(pPattern, m, pPattern->pThrowInfo[m].TimeInAir, &pSetup[m], pSpread[m]);
}

/* Widen the catches of passes that pass too close to another object in flight
 * until every pair of objects in the air stays apart (or we give up). */
static void SeparatePasses(PATTERN_INFO* pPattern, const THROW_SETUP* pSetup)
{
    const float MinDistance = 0.68f;  /* two ball radii */
    const float Margin = 0.05f;
    const float Step = 0.15f;
    const float MaxSpread = 0.3f;  /* further out and the catcher cannot reach */
    const float Enough = 0.6f;  /* the least room library passes keep (passing_test.cpp) */
    size_t Size = sizeof(float) * pPattern->Throws;
    float* pSpread = (float*) calloc(pPattern->Throws, sizeof(float));
    float* pBest = (float*) calloc(pPattern->Throws, sizeof(float));
    unsigned char* pBlocked = (unsigned char*) calloc(pPattern->Throws, 1);
    float Best = -1.0f;
    int Iteration, s;
    /* no move may take a hand beyond the arm's reach (or further beyond it
     * than the pattern already does) */
    float Reach = max(HAND_REACH, HandReach(pPattern));

    for (Iteration = 0; Iteration < 16; Iteration++)
    {
        int Slots[2] = {0, 0};
        int n;
        float d = ClosestInFlight(pPattern, &Slots[0], &Slots[1]);
        Slots[0] = Mover(pPattern, Slots[0]);
        Slots[1] = Mover(pPattern, Slots[1]);
        if (d > Best)
        {
            Best = d;
            memcpy(pBest, pSpread, Size);
        }
        if (d >= MinDistance)
            break;
        for (n = 0; n < 2; n++)
        {
            s = Slots[n];
            if (!pPattern->pThrowInfo[s].IsPass || pSpread[s] >= MaxSpread || pBlocked[s])
                continue;
            pSpread[s] += Step;
            MoveThrow(pPattern, s, pSetup, pSpread);
            CatchAllTogether(pPattern);
            if (HandReach(pPattern) > Reach)
            {
                pSpread[s] -= Step;
                MoveThrow(pPattern, s, pSetup, pSpread);
                pBlocked[s] = 1;
            }
        }
        CatchAllTogether(pPattern);
    }

    /* Nudging can make things worse; keep the best layout found */
    if (memcmp(pBest, pSpread, Size) != 0)
    {
        for (s = 0; s < pPattern->Throws; s++)
        {
            if (pPattern->pThrowInfo[s].IsPass || pSetup[s].SlotPass != 0)
                InitPassingThrow(pPattern, s, pPattern->pThrowInfo[s].TimeInAir, &pSetup[s], pBest[s]);
        }
        CatchAllTogether(pPattern);
    }

    /* Passes in opposite directions can cross on the way (a crossing pass and
     * a straight one): move the two closest ends in or out, up to twice
     * MaxSpread either way (four times when that is not Enough), pair after
     * pair while that helps.  Pairs neither of which can move (selfs, passes the pattern places) are
     * left out, and so are moves that take a hand beyond the arm's reach.  A
     * move that leaves the closest pair as close (another repeat of the same
     * throws) still counts when the rest come less close.  A little over
     * MinDistance, as the samples can miss the closest moment.  Not for
     * patterns so long the search would hold up their start. */
    if (Best < MinDistance + Margin && pPattern->ThrowLen * pPattern->Objects * pPattern->Objects <= 20000)
    {
        unsigned char* pFixed = (unsigned char*) malloc(pPattern->Throws);
        float Shortfall;
        int Slots[2] = {0, 0};
        for (s = 0; s < pPattern->Throws; s++)
        {
            const EXT_SITE_INFO* pExt = pSetup[s].pExt;
            pFixed[s] = !pPattern->pThrowInfo[s].IsPass ||
                (pExt != NULL && (pExt->Flags & HAS_FROM_POS) != 0 && (pExt->Flags & HAS_TO_POS) != 0);
        }
        float Limit;
        int Range = 4;
        Best = ClosestInFlightEx(pPattern, &Slots[0], &Slots[1], MinDistance + Margin, &Shortfall, pFixed);
        /* a pattern already clear enough (as the library's passes must be)
         * does not reach further for a little more room */
        Limit = Best >= Enough ? HandReach(pPattern) : Reach;
        for (Iteration = 0; Best < MinDistance + Margin && Iteration < 16; Iteration++)
        {
            int a, b, Most[2], Improved = 0, Unused[2];
            ClosestInFlightEx(pPattern, &Slots[0], &Slots[1], 0.0f, NULL, pFixed);
            Slots[0] = Mover(pPattern, Slots[0]);
            Slots[1] = Mover(pPattern, Slots[1]);
            memcpy(pSpread, pBest, Size);
            for (s = 0; s < 2; s++)
                Most[s] = pFixed[Slots[s]] ? 0 : Range;
            for (a = -Most[0]; a <= Most[0]; a++)
            {
                for (b = -Most[1]; b <= Most[1]; b++)
                {
                    float d, Short;
                    pSpread[Slots[0]] = a * Step;
                    pSpread[Slots[1]] = b * Step;
                    for (s = 0; s < 2; s++)
                        MoveThrow(pPattern, Slots[s], pSetup, pSpread);
                    CatchAllTogether(pPattern);
                    d = ClosestInFlightEx(pPattern, &Unused[0], &Unused[1], MinDistance + Margin, &Short, pFixed);
                    if ((d > Best + 1e-4f || (d > Best - 1e-4f && Short < Shortfall - 1e-4f)) &&
                        HandReach(pPattern) <= Limit)
                    {
                        Best = d;
                        Shortfall = Short;
                        Improved = 1;
                        memcpy(pBest, pSpread, Size);
                    }
                }
            }
            for (s = 0; s < 2; s++)
                MoveThrow(pPattern, Slots[s], pSetup, pBest);
            CatchAllTogether(pPattern);
            /* short of Enough, twice as far either way */
            if (!Improved && Range == 4 && Best < Enough)
                Range = 8;
            else if (!Improved)
                break;
        }
        free(pFixed);
    }
    free(pBlocked);
    free(pBest);
    free(pSpread);
}

static int Gcd(int a, int b)
{
    while (b != 0)
    {
        int t = a % b;
        a = b;
        b = t;
    }
    return a;
}


/* Update the members of PATTERN_INFO for a given juggling pattern.  The pattern
 * can come from an ordinary siteswap (Site != NULL) or from a Juggle Saver
 * compatible pattern that contains, position and object info etc.
 * We assume that patterns are valid and have at least one object (a site of
 * zeros is invalid).  The ones we generate randomly are safe. */

void InitPatternInfo(PATTERN_INFO* pPattern,
    const int* Site, const EXT_SITE_INFO* pExtInfo, int Len)
{
    PASSING_LAYOUT Layout;
    memset(&Layout, 0, sizeof(Layout));
    Layout.Jugglers = 1;
    InitPatternInfoEx(pPattern, Site, pExtInfo, Len, &Layout);
}

/* First-pass setup of one throw for a single juggler with hands throwing in
 * turn: positions from the defaults or the pattern, then the velocities. */
static void InitSoloThrow(PATTERN_INFO* pPattern, THROW_INFO* pThrow, int w,
    const THROW_SETUP* pSetup)
{
    const EXT_SITE_INFO* pExt = pSetup->pExt;
    int Held = w == 2 && pSetup->Side != 0.0f;
    float Side = Held ? 0.0f : pSetup->Side;
    float Out = Held ? (pThrow->Slot % 2 ? HOLD_ASIDE : -HOLD_ASIDE) : 0.0f;
    float t1;
    int i = pThrow->Slot;

    /* work out where we are throwing this object from and where it's going
     * to land. */

    if (pExt == NULL || (pExt->Flags & HAS_FROM_POS) == 0)
    {
        if (Held)
            pThrow->FromPos = pPattern->pThrowInfo[i].FromPos;
        else
            GetDefaultFromPosition(i % 2, pSetup->FromWeight, &pThrow->FromPos);
        pThrow->FromPos.x += Out;
        pThrow->FromPos.z += Side;
    }
    else
    {
        /* what the pattern leaves out ("@(,,40)") stays as one juggler throws it */
        GetDefaultFromPosition(i % 2, pSetup->FromWeight, &pThrow->FromPos);
        pThrow->FromPos.z = pExt->FromPos.z;
        ApplyGivenFields(&pThrow->FromPos, &pExt->FromPos, pExt->FromFields);
    }

    if (pExt == NULL || (pExt->Flags & HAS_TO_POS) == 0)
    {
        GetDefaultToPosition(i % 2, w, &pThrow->ToPos);
        pThrow->ToPos.x += Out;
        pThrow->ToPos.z += Side;
    }
    else
    {
        GetDefaultToPosition(i % 2, w, &pThrow->ToPos);
        pThrow->ToPos.z = pExt->ToPos.z;
        ApplyGivenFields(&pThrow->ToPos, &pExt->ToPos, pExt->ToFields);
    }

    if (StyleRows > 0)
    {
        StylePosition(i, 0, i % 2, &pThrow->FromPos);
        StylePosition(i + w, 1, (i + w) % 2, &pThrow->ToPos);
        pThrow->FromPos.x += Out;
        pThrow->ToPos.x += Out;
    }
    pThrow->Behind = Behind(pExt);
    if (pThrow->Behind)
        BehindTheBack((i + w) % 2, i % 2, (pExt->Flags & HAS_BOUNCE) != 0 ? BEHIND_OUT_BOUNCE : BEHIND_OUT,
            (pExt->Flags & HAS_FROM_POS) != 0 ? pExt->FromFields : 0, &pThrow->FromPos);

    SetPancakeAngles(pExt, &pThrow->FromPos, &pThrow->ToPos);

    /* calculate the velocity the object is moving at the start and end
     * points -- this information is used to interpolate the hand position
     * and to determine how the object is moved while it's carried to the
     * next throw position.
     *
     * The throw motion is governed by a parabola of the form:
     *   y(t) = a * t ^ 2 + b * t + c
     * Assuming at the start of the throw y(0) = y0; when it's caught
     * y(t1) = y1; and the accelation is -2.0 * alpha the equation can be
     * rewritten as:
     *   y(t) = -alpha * t ^ 2 + (alpha * t1 + (y1 - y0) / t1) * t + y0
     * making the velocity:
     *   y'(t) = -2.0 * alpha * t + (alpha * t1 + (y1 - y0) / t1)
     * To get the y component of velocity first we determine t1, which is
     * the throw weight minus the time spent carrying the object.  Then
     * perform the relevant substitutions into the above.
     * (note: y'(t) = y'(0) - 2.0 * alpha * t)
     *
     * The velocity in the x direction is constant and can be simply
     * obtained from:
     *   x' = (x1 - x0) / t1
     * where x0 and x1 are the start and end x-positions respectively.
     */

    t1 = w - pPattern->CarryTime;

    pThrow->FromVelocity.y = pPattern->Alpha * t1 +
        (pThrow->ToPos.y - pThrow->FromPos.y) / t1;
    pThrow->ToVelocity.y =
        pThrow->FromVelocity.y - 2.0f * pPattern->Alpha * t1;
    pThrow->FromVelocity.x = pThrow->ToVelocity.x =
        (pThrow->ToPos.x - pThrow->FromPos.x) / t1;
    pThrow->FromVelocity.z = pThrow->ToVelocity.z =
        (pThrow->ToPos.z - pThrow->FromPos.z) / t1;
    if (pThrow->Behind)
        BehindVelocities(pThrow, (pExt->Flags & HAS_BOUNCE) != 0, 0, 0.0f, t1);
    pThrow->FromVelocity.Rot = pThrow->ToVelocity.Rot =
        (pThrow->ToPos.Rot - pThrow->FromPos.Rot) / t1;
    pThrow->FromVelocity.Elev = pThrow->ToVelocity.Elev =
        (pThrow->ToPos.Elev - pThrow->FromPos.Elev) / t1;
    InitBounce(pPattern, pThrow, pExt, pThrow->FromPos.y, pThrow->ToPos.y, t1);


    if (pExt != NULL && (pExt->Flags & HAS_SNATCH) != 0)
    {
        pThrow->ToVelocity.x = pExt->SnatchX;
        pThrow->ToVelocity.y = pExt->SnatchY;
    }

    if (pExt != NULL && (pExt->Flags & HAS_SPINS) != 0)
    {
        pThrow->ToPos.Elev = 360.0f * pExt->Spins +
            NormaliseAngle(pThrow->ToPos.Elev);
    }
}

static float SquaredDistance(const POS* a, const POS* b)
{
    float dx = a->x - b->x, dy = a->y - b->y, dz = a->z - b->z;
    return dx * dx + dy * dy + dz * dz;
}

/* Objects caught together are handed to the beat's throws so that the carries are
 * shortest in total, so they don't pass through each other in the hand; with
 * KeepHeld (passing), a ball the hand already holds (a hold of Hold) stays held
 * while the multiplex holds one, rather than changing places with the ball just
 * caught. */
static void PairShortestCarries(THROW_INFO* pInfo, const int* pArrive, int n, int Hold, int KeepHeld)
{
    int Next[JS_MAX_MULTIPLEX], Perm[JS_MAX_MULTIPLEX], Best[JS_MAX_MULTIPLEX];
    float BestCost = -1.0f;
    int k;

    if (n > JS_MAX_MULTIPLEX)
        return;
    for (k = 0; k < n; k++)
    {
        Next[k] = pInfo[pArrive[k]].NextThrow;
        Perm[k] = k;
    }
    do
    {
        float Cost = 0.0f;
        for (k = 0; k < n; k++)
        {
            Cost += SquaredDistance(&pInfo[pArrive[k]].ToPos, &pInfo[Next[Perm[k]]].FromPos);
            if (KeepHeld && (pInfo[pArrive[k]].TimeInAir == Hold) != (pInfo[Next[Perm[k]]].TimeInAir == Hold))
                Cost += 1000.0f;
        }
        if (BestCost < 0.0f || Cost < BestCost - 1e-4f)
        {
            BestCost = Cost;
            memcpy(Best, Perm, sizeof(int) * n);
        }
    } while (std::next_permutation(Perm, Perm + n));
    for (k = 0; k < n; k++)
        pInfo[pArrive[k]].NextThrow = Next[Best[k]];
}

/* A hold on a beat the hand does nothing else on; holds alongside a multiplex's
 * other throws are not, and their object moves with the hand. */
static int LoneHold(const THROW_INFO* pInfo, int k, int Hold)
{
    return pInfo[k].TimeInAir == Hold && pInfo[pInfo[k].Slot].TimeInAir == Hold;
}

/* Objects caught on one beat are caught where the hand catches, the one it goes
 * for (the beat's PrevThrow), each beside it as it will be thrown. */
static void CatchTogether(THROW_INFO* pInfo, int Throws, int InfoLen, int Hold, int Beat, int KeepGiven,
    int CatchSelf)
{
    int Arrive[JS_MAX_MULTIPLEX * JS_MAX_MULTIPLEX];
    int n = 0, Ref = -1, k;
    POS Base;

    if (pInfo[Beat].TimeInAir == 0 || LoneHold(pInfo, Beat, Hold))
        return;
    for (k = 0; k < Throws && n < JS_MAX_MULTIPLEX * JS_MAX_MULTIPLEX; k++)
    {
        if (pInfo[k].TimeInAir == 0 || pInfo[k].TimeInAir == Hold ||
            (pInfo[k].Slot + pInfo[k].TimeInAir) % InfoLen != Beat)
            continue;
        if (k == pInfo[Beat].PrevThrow)
            Ref = k;
        Arrive[n++] = k;
    }
    if (n < 2)
        return;
    if (Ref < 0)
        Ref = Arrive[0];
    /* a self rather than a pass, as ChooseCatches does */
    for (k = 0; CatchSelf && pInfo[Ref].IsPass && k < n; k++)
    {
        if (!pInfo[Arrive[k]].IsPass)
            Ref = Arrive[k];
    }
    /* with hands given, the hand goes for a catch the pattern gives (as
     * CatchFrom does), and the others are caught beside it */
    for (k = 0; KeepGiven && !pInfo[Ref].GivenCatch && k < n; k++)
    {
        if (pInfo[Arrive[k]].GivenCatch)
            Ref = Arrive[k];
    }

    /* where the hand's object is caught, less its place beside it */
    Base = pInfo[Ref].ToPos;
    Base.x -= pInfo[pInfo[Ref].NextThrow].FromPos.x - pInfo[Beat].FromPos.x;
    Base.y -= pInfo[pInfo[Ref].NextThrow].FromPos.y - pInfo[Beat].FromPos.y;
    Base.z -= pInfo[pInfo[Ref].NextThrow].FromPos.z - pInfo[Beat].FromPos.z;
    for (k = 0; k < n; k++)
    {
        THROW_INFO* pThrow = &pInfo[Arrive[k]];
        const POS* pNext = &pInfo[pThrow->NextThrow].FromPos;
        if (Arrive[k] == Ref || (KeepGiven && pThrow->GivenCatch))
            continue;
        pThrow->ToPos.x = Base.x + pNext->x - pInfo[Beat].FromPos.x;
        pThrow->ToPos.y = Base.y + pNext->y - pInfo[Beat].FromPos.y;
        pThrow->ToPos.z = Base.z + pNext->z - pInfo[Beat].FromPos.z;
        pThrow->ToVelocity.x = pInfo[Ref].ToVelocity.x;
        pThrow->ToVelocity.y = pInfo[Ref].ToVelocity.y;
        pThrow->ToVelocity.z = pInfo[Ref].ToVelocity.z;
    }
}

static void CatchAllTogether(PATTERN_INFO* pPattern)
{
    int Beat;
    pPattern->LocalReady = 0;
    for (Beat = 0; pPattern->Throws > pPattern->ThrowLen && Beat < pPattern->ThrowLen; Beat++)
        CatchTogether(pPattern->pThrowInfo, pPattern->Throws, pPattern->ThrowLen, 2 * pPattern->Jugglers, Beat,
            pPattern->ByFlight, pPattern->CatchSelf);
}

/* Whether an object thrown on an earlier beat of the start lands on throw m of beat Beat */
static int CaughtAtStart(const THROW_INFO* pInfo, const int* pPaired, int InfoLen, int Beat, int m)
{
    int j, k;
    for (j = 0; j < Beat; j++)
    {
        for (k = j % InfoLen; k >= 0; k = pInfo[k].NextMember)
        {
            if (pInfo[k].TimeInAir != 0 && j + pInfo[k].TimeInAir == Beat && pPaired[k] == m)
                return 1;
        }
    }
    return 0;
}

float PatternStartTime(const PATTERN_INFO* pPattern)
{
    int Latest = 0, i;
    for (i = 0; i < 2 * pPattern->Jugglers; i++)
        Latest = max(Latest, pPattern->HandShift[i]);
    return Latest == 0 ? 50.0f : max(50.0f, (float) (pPattern->MaxWeight + Latest));
}

/* Offset of the k-th throw of a multiplex: the first (the one the hand
 * follows) stays put, the others alternate in front and behind it, a ball's
 * width apart.  Only a depth offset stays the same all through the flights,
 * so it keeps them apart even where they cross, as a crossing and a self from
 * one hand do. */
static float MultiplexSide(int k)
{
    const float Gap = 0.7f;  /* a ball's width, and a little more */
    return (k % 2 == 1 ? 1.0f : -1.0f) * Gap * (float) ((k + 1) / 2);
}

const float ClubProfile[CLUB_PROFILE_POINTS][2] = {{-1.4f, 0.06f}, {-0.4f, 0.1f}, {0.35f, 0.34f}, {1.1f, 0.17f}};

int ObjectShape(int ObjectType)
{
    return ObjectType == OBJECT_CLUB || ObjectType == OBJECT_FISH ? SHAPE_CLUB
        : ObjectType == OBJECT_RING ? SHAPE_RING : SHAPE_BALL;
}

float BallRadiusFor(int Look)
{
    return Look == LOOK_STAGE ? STAGE_BALL_RADIUS : Look == LOOK_SILICONE ? SILICONE_BALL_RADIUS : BALL_RADIUS;
}

float ObjectReach(int ObjectType, int Look)
{
    float Reach = 0.0f;
    int i;
    switch (ObjectShape(ObjectType))
    {
    case SHAPE_CLUB:
        for (i = 0; i < CLUB_PROFILE_POINTS; i++)
            Reach = max(Reach, sqrtf(ClubProfile[i][0] * ClubProfile[i][0] + ClubProfile[i][1] * ClubProfile[i][1]));
        return Reach;
    case SHAPE_RING:
        return RING_RADIUS;
    default:
        /* drawn with its bottom where a standard ball's is */
        return max(BALL_RADIUS, 2.0f * BallRadiusFor(Look) - BALL_RADIUS);
    }
}

/* How far a bounce throw's object is raised Time slots after it leaves, so
 * that a club or ring meets the floor at each bounce as a ball does: what
 * each bounce needs for the object's turn then, in a straight line from
 * nothing at the throw to nothing at the catch */
static float BounceLift(const THROW_INFO* pThrow, int ObjectType, float FromElev, float ToElev, float Time,
    float tc)
{
    float PrevAt = 0.0f, PrevLift = 0.0f;
    int k, i;

    for (k = 0; k <= pThrow->Bounces; k++)
    {
        float At = k < pThrow->Bounces ? pThrow->BounceAt[k] : tc;
        float Lift = 0.0f;
        if (k < pThrow->Bounces && ObjectShape(ObjectType) != SHAPE_BALL)
        {
            /* the lowest point when the drawn position (HandleLen 1) is at the bounce */
            float t = At / tc, Elev = (1.0f - t) * FromElev + t * ToElev;
            float Low = (1.0f - t) * SinDeg(FromElev) + t * SinDeg(ToElev) - RING_RADIUS;
            if (ObjectShape(ObjectType) == SHAPE_CLUB)
            {
                Low = 1e9f;
                for (i = 0; i < CLUB_PROFILE_POINTS; i++)
                    Low = min(Low, (1.0f - t) * SinDeg(FromElev) + t * SinDeg(ToElev) +
                        ClubProfile[i][0] * SinDeg(Elev) - ClubProfile[i][1] * fabsf(CosDeg(Elev)));
            }
            Lift = max(0.0f, -BALL_RADIUS - Low);
        }
        if (Time <= At)
            return At > PrevAt ? PrevLift + (Lift - PrevLift) * (Time - PrevAt) / (At - PrevAt) : Lift;
        PrevAt = At;
        PrevLift = Lift;
    }
    return 0.0f;
}

static void Reaches(OBJECT_POSITION* pObj, int Shape, float Low, float High)
{
    pObj->Bottom[Shape] = min(pObj->Bottom[Shape], Low);
    pObj->Top[Shape] = max(pObj->Top[Shape], High);
}

/* How high and low each object goes as each shape, following it through
 * ThrowLen slots: a whole number of cycles of the site, the hands and the
 * style, so every throw from every place it is thrown */
static void MeasureObjects(PATTERN_INFO* pPattern)
{
    const int Steps = 16;
    size_t Size = sizeof(OBJECT_POSITION) * pPattern->Objects;
    OBJECT_POSITION* pSaved = (OBJECT_POSITION*) malloc(Size);
    int i, k, s;

    for (i = 0; i < pPattern->Objects; i++)
    {
        for (s = 0; s < SHAPES; s++)
        {
            pPattern->pObjectInfo[i].Top[s] = -1e9f;
            pPattern->pObjectInfo[i].Bottom[s] = 1e9f;
        }
        pPattern->pObjectInfo[i].Near = -1e9f;
        pPattern->pObjectInfo[i].Far = 1e9f;
    }
    memcpy(pSaved, pPattern->pObjectInfo, Size);
    for (k = 0; k < pPattern->ThrowLen * Steps; k++)
    {
        float Time = PatternStartTime(pPattern) + (float) k / Steps;
        for (i = 0; i < pPattern->Objects; i++)
        {
            OBJECT_POSITION* pObj = &pSaved[i];
            POS Centre, Drawn;
            float Up, Across;
            GetObjectPosition(pPattern, i, Time, 0.0f, &Centre);
            Reaches(pObj, SHAPE_BALL, Centre.y - BALL_RADIUS, Centre.y + BALL_RADIUS);
            GetObjectPosition(pPattern, i, Time, 1.0f, &Drawn);
            pObj->Near = max(pObj->Near, max(Centre.z, Drawn.z));
            pObj->Far = min(pObj->Far, min(Centre.z, Drawn.z));
            Reaches(pObj, SHAPE_RING, Drawn.y - RING_RADIUS, Drawn.y + RING_RADIUS);
            Up = SinDeg(Drawn.Elev);
            Across = fabsf(CosDeg(Drawn.Elev));
            for (s = 0; s < CLUB_PROFILE_POINTS; s++)
            {
                float y = Drawn.y + ClubProfile[s][0] * Up, r = ClubProfile[s][1] * Across;
                Reaches(pObj, SHAPE_CLUB, y - r, y + r);
            }
        }
    }
    memcpy(pPattern->pObjectInfo, pSaved, Size);
    free(pSaved);
}

void InitPatternInfoEx(PATTERN_INFO* pPattern,
    const int* Site, const EXT_SITE_INFO* pExtInfo, int Len, const PASSING_LAYOUT* pLayout)
{
    int Jugglers = pLayout->Jugglers;
    /* Repeat the site until it is a whole number of hand cycles (2J slots),
     * so every entry is always thrown by the same hand; for one juggler this
     * doubles odd-length sites so even indices are on one side and odds on
     * the other.  With a style, also a whole number of its rows for every
     * juggler. */
    int Hold = 2 * Jugglers;
    int InfoLen = Len / Gcd(Len, Hold) * Hold;
    int Shifted = 0;
    int Extras = 0, Throws, Next, KeepHolds;
    float BounceStretch = 1.0f;
    int i, k, m;
    THROW_INFO* pInfo;
    THROW_SETUP* pSetup;
    int* pArrive;
    int Objects = 0;

    if (StyleRows > 0)
        InfoLen = InfoLen / Gcd(InfoLen, Jugglers * StyleRows) * Jugglers * StyleRows;

    /* the throws of a multiplex other than the beat's first follow the beats */
    for (i = 0; pExtInfo != NULL && i < Len; i++)
    {
        for (m = pExtInfo[i].NextMember; m >= 0; m = pExtInfo[m].NextMember)
            Extras++;
    }
    Throws = InfoLen + Extras * (InfoLen / Len);
    pInfo = (THROW_INFO*) calloc(Throws, sizeof(THROW_INFO));
    pSetup = (THROW_SETUP*) calloc(Throws, sizeof(THROW_SETUP));

    Next = InfoLen;
    for (i = 0; i < InfoLen; i++)
    {
        int Prev = i;
        pInfo[i].Slot = i;
        pInfo[i].NextMember = -1;
        if (pExtInfo == NULL)
        {
            pSetup[i].FromWeight = Site[i % Len];
            continue;
        }
        pSetup[i].pExt = &pExtInfo[i % Len];
        pSetup[i].FromWeight = pExtInfo[i % Len].Weight;
        for (m = pExtInfo[i % Len].NextMember, k = 1; m >= 0; m = pExtInfo[m].NextMember, k++)
        {
            pInfo[Next].Slot = i;
            pInfo[Next].NextMember = -1;
            pInfo[Prev].NextMember = Next;
            pSetup[Next].pExt = &pExtInfo[m];
            pSetup[Next].Side = MultiplexSide(k);
            pSetup[Next].FromWeight = pSetup[i].FromWeight;
            Prev = Next++;
        }
    }
    /* in passing, a pass of a multiplex goes in front of the hand's object
     * when that is a self, and a self behind it when it is a pass; the rest
     * alternate, a ball's width apart, and each goes on the other side when
     * its own has more already */
    for (i = 0; pExtInfo != NULL && Jugglers > 1 && i < InfoLen; i++)
    {
        int Front = 0, Back = 0, FirstPass = pSetup[i].pExt->Weight % Jugglers != 0;
        for (k = pInfo[i].NextMember; k >= 0; k = pInfo[k].NextMember)
        {
            int Pass = pSetup[k].pExt->Weight % Jugglers != 0;
            int InFront = Pass != FirstPass ? Pass : Front <= Back;
            if (InFront ? Front > Back : Back > Front)
                InFront = !InFront;
            pSetup[k].Side = InFront ? MultiplexSide(1) * (float) ++Front : -MultiplexSide(1) * (float) ++Back;
        }
    }
    for (i = 0; pExtInfo != NULL && i < InfoLen; i++)
    {
        int Pass = 0;
        for (k = i; k >= 0 && pInfo[i].NextMember >= 0; k = pInfo[k].NextMember)
        {
            int w = pSetup[k].pExt->Weight;
            /* a straight pass decides how the multiplex leaves, else a crossing one */
            if (w % Jugglers != 0 && (Pass == 0 || SlotSide(i, Jugglers) != SlotSide(i + w, Jugglers)))
                Pass = w;
        }
        for (k = i; k >= 0 && Pass != 0; k = pInfo[k].NextMember)
            pSetup[k].SlotPass = Pass;
    }

    pPattern->MaxWeight = 0;
    pPattern->ThrowLen = InfoLen;
    pPattern->Throws = Throws;
    pPattern->pThrowInfo = pInfo;
    pPattern->Jugglers = Jugglers;
    pPattern->CarryTime = CARRY_TIME * Jugglers * (Jugglers == 1 ? DwellScale : 1.0f);
    pPattern->Styled = StyleRows > 0;
    if (Jugglers == 1 && pExtInfo && !Extras)
    {
        bool placed = false, special = false;
        for (i = 0; i < Len; i++)
        {
            const EXT_SITE_INFO& e = pExtInfo[i];
            placed |= e.Weight == 2 && (e.Flags & (HAS_FROM_POS | HAS_TO_POS));
            special |= (e.Flags & (HAS_BOUNCE | HAS_BEHIND)) != 0;
        }
        /* Style transitions share a dwell even when only one side has one-beat throws. */
        if (!special && (pPattern->Styled || placed))
            pPattern->CarryTime = min(0.80f * DwellScale, 0.92f);
    }
    pPattern->BlendStart = 0.0f;
    pPattern->BlendSlots = 0.0f;
    pPattern->pBlendObjects = NULL;
    memset(pPattern->BlendHands, 0, sizeof(pPattern->BlendHands));
    pPattern->Bounces = 0;
    pPattern->ByFlight = pLayout->ByFlight;
    pPattern->KeepCrossing = 1;
    pPattern->CatchSelf = 0;
    for (k = 0; k < Throws; k++)
    {
        const EXT_SITE_INFO* e = pSetup[k].pExt;
        pInfo[k].GivenCatch = e && (e->Flags & HAS_TO_POS);
        pInfo[k].Pancake = e && (e->Flags & HAS_PANCAKE);
    }
    memcpy(pPattern->HandShift, pLayout->HandShift, sizeof(pPattern->HandShift));
    /* both hands throwing across at once, as in a sync "(4p,4p)" or "(4x,4x)":
     * a self to the other hand, or a pass to the catcher's hand opposite.  A
     * multiplex goes up together, and stays where the pattern puts it. */
    for (i = 0; pLayout->ByFlight && pExtInfo != NULL && i < InfoLen; i++)
    {
        int Other = i - Jugglers, Across[2] = {0, 0}, Flight = -1, Same = 1, Given = 0, n;
        if (SlotSide(i, Jugglers) == 0 || i + SlotShift(pPattern, i) != Other + SlotShift(pPattern, Other))
            continue;
        for (n = 0; n < 2; n++)
        {
            int s = n == 0 ? i : Other;
            for (m = s % Len; m >= 0; m = pExtInfo[m].NextMember)
            {
                int w = pExtInfo[m].Weight;
                Given |= n == 0 && (pExtInfo[m].Flags & HAS_FROM_POS) != 0;
                if (w == 0 || (w % Jugglers == 0) != (SlotSide(s + w, Jugglers) != SlotSide(s, Jugglers)))
                    continue;
                Across[n] = 1;
                Same &= Flight < 0 || FlightSlots(pPattern, s, w) == Flight;
                Flight = FlightSlots(pPattern, s, w);
            }
        }
        for (k = i; Across[0] && Across[1] && !Given && k >= 0; k = pInfo[k].NextMember)
            pSetup[k].Lift = Same ? PASS_LIFT : 2.0f * PASS_LIFT;
    }
    pPattern->Formation = Jugglers > 1 ? pLayout->Formation : FORMATION_AUTO;
    for (i = 0; i < Hold; i++)
        Shifted |= pLayout->HandShift[i] != 0;
    for (i = 0; i < Jugglers; i++)
        pPattern->BeatStart[i] = (float) (pLayout->Index[i] * Jugglers + i + pLayout->HandShift[i]);
    ApplyFormation(pPattern, pLayout);
    pPattern->pLocalInfo = pPattern->Moves ? (THROW_INFO*) calloc(Throws, sizeof(THROW_INFO)) : NULL;
    pPattern->LocalReady = 0;
    pPattern->PlacedAt = 0.0f;

    SetHeightAndAlpha(pPattern, Site, pExtInfo, Len, Jugglers, pLayout->ByFlight);

    /* First pass through we assign the things we know about for sure just by
     * looking at the throw weight at this position.  This includes TimeInAir;
     * the throw and catch positions; and throw and catch velocities.
     * Other information, like the total time for the throw (i.e. when the
     * object is thrown again) relies on how the rest of the pattern is
     * structured and we defer this task for successive passes and just make
     * guesses at this stage. */

    for (k = 0; k < Throws; k++)
    {
        int w = pExtInfo != NULL ? pSetup[k].pExt->Weight : Site[k % Len];
        i = pInfo[k].Slot;

        pInfo[k].TotalTime = pInfo[k].TimeInAir = w;

        /* several jugglers, or hands that throw together, set up as passing */
        if (Jugglers > 1 || Shifted)
        {
            if (k < InfoLen)
                pInfo[(w + i) % InfoLen].PrevThrow = i;
            InitPassingThrow(pPattern, k, w, &pSetup[k], 0.0f);
        }
        else
        {
            if (k < InfoLen)
                pInfo[(w + i) % InfoLen].PrevThrow = i;
            InitSoloThrow(pPattern, &pInfo[k], w, &pSetup[k]);
        }

        Objects += w;
        if (w > pPattern->MaxWeight)
            pPattern->MaxWeight = w;
    }

    /* A longer beat gives a short multiple bounce time to return to the hand.
     * Gravity in seconds stays fixed: Alpha scales with the square of the beat. */
    for (k = 0; k < Throws; k++)
    {
        const EXT_SITE_INFO* e = pSetup[k].pExt;
        if (!e || !(e->Flags & HAS_BOUNCE) || e->Bounces <= pInfo[k].Bounces ||
            e->Bounces > JS_MAX_BOUNCES) continue;
        const THROW_INFO& th = pInfo[k];
        float T = FlightSlots(pPattern, th.Slot, th.TimeInAir) - pPattern->CarryTime;
        float At[JS_MAX_BOUNCES], Up[JS_MAX_BOUNCES], v;
        for (float scale = BounceStretch; scale <= 8.0f; scale *= 1.06f)
        {
            if (SolveBounce(pPattern->Alpha * scale * scale, th.FromPos.y, th.ToPos.y, T,
                e->Bounces, BOUNCE_LIFT, &v, At, Up))
            {
                BounceStretch = scale;
                break;
            }
        }
    }
    if (BounceStretch > 1.0f)
    {
        pPattern->Alpha *= BounceStretch * BounceStretch;
        pPattern->Height *= BounceStretch * BounceStretch;
        for (k = 0; k < Throws; k++)
        {
            int w = pInfo[k].TimeInAir;
            if (Jugglers > 1 || Shifted)
                InitPassingThrow(pPattern, k, w, &pSetup[k], 0.0f);
            else
                InitSoloThrow(pPattern, &pInfo[k], w, &pSetup[k]);
        }
    }

    Objects /= InfoLen;

    /* Now we work out which throw each object makes next.  The objects that
     * land on a beat together take its throws so that their carries are
     * shortest.  Without multiplexes that is simply the throw on the beat it
     * lands on. */

    pArrive = (int*) malloc(sizeof(int) * Throws);
    for (k = 0; k < Throws; k++)
        pInfo[k].NextThrow = k;
    for (i = 0; i < InfoLen; i++)
    {
        int n = 0;
        for (k = 0; k < Throws; k++)
        {
            if (pInfo[k].TimeInAir != 0 && (pInfo[k].Slot + pInfo[k].TimeInAir) % InfoLen == i)
                pArrive[n++] = k;
        }
        /* longest flight first, stable, so a multiplex's throws keep their order */
        for (k = 1; k < n; k++)
        {
            int a = pArrive[k], j = k - 1;
            while (j >= 0 && pInfo[pArrive[j]].TimeInAir < pInfo[a].TimeInAir)
            {
                pArrive[j + 1] = pArrive[j];
                j--;
            }
            pArrive[j + 1] = a;
        }
        m = pInfo[i].TimeInAir != 0 ? i : -1;
        for (k = 0; k < n; k++)
        {
            pInfo[pArrive[k]].NextThrow = m >= 0 ? m : i;
            if (m >= 0)
                m = pInfo[m].NextMember;
        }
        if (n > 1)
            PairShortestCarries(pInfo, pArrive, n, Hold, Jugglers > 1);
    }
    for (k = 0; k < Throws; k++)
        pArrive[k] = pInfo[k].NextThrow;

    /* Then how long it is before the object is thrown again (ie. the
     * TotalTime) typically this is the same as the time in air, however when
     * we have a throw weight of '2' it's treated as a hold and we increase the
     * total time accordingly.  A JuggleMaster style places each beat, holds
     * too, and a solo site can place a hold (2@(x,y)>(x,y)): then a pattern
     * without multiplexes keeps its holds as throws of their own and the hand
     * goes through their places. */

    KeepHolds = pPattern->Styled;
    for (k = 0; k < Throws && !KeepHolds; k++)
        KeepHolds = Jugglers == 1 && LoneHold(pInfo, k, Hold) && pSetup[k].pExt != NULL &&
            (pSetup[k].pExt->Flags & HAS_FROM_POS) != 0;
    KeepHolds = KeepHolds && Throws == InfoLen;
    pPattern->HoldsMove = KeepHolds;
    for (k = 0; k < Throws && !KeepHolds; k++)
    {
        if (!LoneHold(pInfo, k, Hold))
        {
            int Steps = 0;
            Next = pInfo[k].NextThrow;
            while (LoneHold(pInfo, Next, Hold) && Steps++ < Throws)
            {
                pInfo[k].TotalTime += Hold;
                Next = pInfo[Next].NextThrow;
            }
            pInfo[k].NextThrow = Next;

            /* patch up the Prev index.  We don't bother to see if this
             * is different from before since it's always safe to reassign it.
             * An object held through a multiplex is not caught again. */
            if (pInfo[k].TimeInAir != Hold)
                pInfo[Next].PrevThrow = k;
        }
    }

    CatchAllTogether(pPattern);

    ChooseCatches(pPattern);

    /* then we work our way through again figuring out where the hand goes to
     * catch something as soon as it has thrown the current object. */

    for (i = 0; i < InfoLen; i++)
    {
        if (pInfo[i].TimeInAir != 0 && pInfo[i].TimeInAir != Hold)
        {
            /* what we're trying to calculate is how long the hand that threw
             * the current object has to wait before it throws another.
             * Typically this is two beats later.  However '0' in the site swap
             * represents a gap in a catch, and '2' represents a hold.  We skip
             * over these until we reach the point where a ball is actually
             * thrown. */
            int Wait = Hold;
            while ((pInfo[(i + Wait) % InfoLen].TimeInAir == Hold && !KeepHolds) ||
                pInfo[(i + Wait) % InfoLen].TimeInAir == 0)
            {
                Wait += Hold;
            }
            pInfo[i].NextForHand = Wait;
        }
        else
        {
            /* Be careful to ensure the current weight isn't one we're trying
             * to step over; otherwise we could potentially end up in an
             * infinite loop.  The value we assign may end up being used
             * in patterns with infinite gaps (e.g. 60) or infinite holds
             * (e.g. 62) in both cases, setting a wait of 2 ensures things
             * are well behaved. */
            pInfo[i].NextForHand = Hold;
        }
    }
    for (k = InfoLen; k < Throws; k++)
        pInfo[k].NextForHand = Hold;

    /* Now work out the starting positions for the objects.  To do this we
     * unweave the initial throws so we can pick out the individual threads:
     * each throw that no object thrown since lands on starts an object.
     * pArrive holds the throw each throw's object makes next, holds included. */

    pPattern->Objects = Objects;
    pPattern->pObjectInfo = (OBJECT_POSITION*) calloc(
        Objects, sizeof(OBJECT_POSITION));

    for (i = 0; i < pPattern->MaxWeight; i++)
    {
        for (m = i % InfoLen; m >= 0; m = pInfo[m].NextMember)
        {
            if (pInfo[m].TimeInAir == 0)
                continue;
            if (!CaughtAtStart(pInfo, pArrive, InfoLen, i, m) && Objects > 0)
            {
                Objects--;
                pPattern->pObjectInfo[Objects].TimeOffset = i;
                pPattern->pObjectInfo[Objects].ThrowIndex = m;
                pPattern->pObjectInfo[Objects].TotalTwist = 0.0f;

                if (pSetup[m].pExt != NULL && pSetup[m].pExt->ObjectType != OBJECT_DEFAULT)
                {
                    pPattern->pObjectInfo[Objects].ObjectType = pSetup[m].pExt->ObjectType;
                }
                else if (pPattern->Bounces)
                {
                    /* a bounce pattern bounces balls */
                    pPattern->pObjectInfo[Objects].ObjectType = OBJECT_BALL;
                }
                else
                {
                    pPattern->pObjectInfo[Objects].ObjectType = (1 + rand() % 3);
                }
                pPattern->pObjectInfo[Objects].Look = LOOK_STANDARD;
                pPattern->pObjectInfo[Objects].Decoration = DECORATION_STANDARD;
            }
        }
    }

    for (i = 0; i < Hold; i++)
    {
        pPattern->Hands[i].TimeOffset = pPattern->Hands[i].ThrowIndex = i;
        pPattern->Hands[i].TotalTwist = 0.0f;
        pPattern->Hands[i].ObjectType = OBJECT_DEFAULT;
    }

    if (Jugglers > 1)
    {
        /* a hand catching a pass and a self together goes for the self, and
         * the pass lands beside it, unless going for the pass keeps the
         * objects in flight further apart, or as far apart without the hands
         * reaching as far */
        float Room[2], Reach[2];
        int Mixed = MixedCatches(pPattern), Self;
        for (Self = Mixed; Self >= 0; Self--)
        {
            int Slots[2];
            pPattern->CatchSelf = Self;
            pPattern->KeepCrossing = 1;
            if (Mixed)
                PlaceThrows(pPattern, pSetup);
            ChooseKeepCrossing(pPattern, pSetup);
            SeparatePasses(pPattern, pSetup);
            Room[Self] = min(ClosestInFlight(pPattern, &Slots[0], &Slots[1]), 0.68f + 0.05f);
            Reach[Self] = HandReach(pPattern);
        }
        if (Mixed &&
            (Room[1] > Room[0] + 1e-4f || (Room[1] > Room[0] - 1e-4f && Reach[1] <= max(HAND_REACH, Reach[0]))))
        {
            pPattern->CatchSelf = 1;
            pPattern->KeepCrossing = 1;
            PlaceThrows(pPattern, pSetup);
            ChooseKeepCrossing(pPattern, pSetup);
            SeparatePasses(pPattern, pSetup);
        }
    }

    free(pArrive);
    free(pSetup);

    /* Under the floor gravity shows, so a bounce pattern keeps it: Alpha (per
     * beat squared) goes with HeightScale, and the beats with its root */
    if (pPattern->Bounces)
        pPattern->Tempo = 1.0f / (sqrtf(HeightScale) * BounceStretch);

    pPattern->LocalReady = 0;
    MeasureObjects(pPattern);
}

void ReleasePatternInfo(PATTERN_INFO* pPattern)
{
    free(pPattern->pObjectInfo);
    free(pPattern->pThrowInfo);
    free(pPattern->pLocalInfo);
    pPattern->pLocalInfo = NULL;
    free(pPattern->pBlendObjects);
    pPattern->pBlendObjects = NULL;
}


/*****************************************************************************
 *
 * Sites
 *
 ****************************************************************************/

/* Generate a random site swap.  We assume that MaxWeight >= ObjCount and
 * Len >= MaxWeight. */

int* Generate(int Len, int MaxWeight, int ObjCount)
{
    int* Weight = (int*) calloc(Len, sizeof(int));
    int* Used = (int*) calloc(Len, sizeof(int));
    int* Options = (int*) calloc(MaxWeight + 1, sizeof(int));
    int nOpts;
    int i, j;

    for (i = 0; i < Len; i++)
        Weight[i] = Used[i] = -1;

    /* Pick out a unique the starting position for each object.  -2 is put in
     * the Used array to signify this is a starting position. */

    while (ObjCount > 0)
    {
        nOpts = 0;
        for (j = 0; j < MaxWeight; j++)
        {
            if (Used[j] == -1)
                Options[nOpts++] = j;
        }

        Used[Options[rand() % nOpts]] = -2;
        ObjCount--;
    }

    /* Now work our way through the pattern moving throws into an available
     * landing positions. */
    for (i = 0; i < Len; i++)
    {
        if (Used[i] == -1)
        {
            /* patch up holes in the pattern to zeros */
            Used[i] = 1;
            Weight[i] = 0;
        }
        else
        {
            /* Work out the possible places where a throw can land and pick a
             * weight at random. */
            int w;
            nOpts = 0;

            for (j = 0 ; j <= MaxWeight; j++)
            {
                if (Used[(i + j) % Len] == -1)
                    Options[nOpts++] = j;
            }

            w = Options[rand() % nOpts];
            Weight[i] = w;

            /* For starting throws make position available for a throw to land.
             * Because Len >= MaxWeight these positions will only be filled when
             * a throw wraps around the end of the site swap and therefore we
             * can guarantee the all the object threads will be tied up. */
            if (Used[i] == -2)
                Used[i] = -1;

            Used[(i + w) % Len] = 1;
        }
    }

    free(Options);
    free(Used);
    return Weight;
}


/* Routines to parse the Juggle Saver patterns.  These routines are a bit yucky
 * and make the big assumption that the patterns are well formed.  This is fine
 * as it stands because only 'good' ones are used but if the code is ever
 * extended to read arbitrary patterns (say from a file) then these routines
 * need to be beefed up. */

/* The position text looks something like (x,y,z[,rot[,elev]])
 * where the stuff in square brackets is optional
 *
 * There are two types:
 *  (x,y[,rot[,elev]]) for throw and catch position
 *  (x,y) for snatch
 */
unsigned char ParsePositionText(const char** ppch, POS* pPos, int min, int max,
    unsigned char* pFields)
{
    const char* pch = *ppch;
    unsigned char OK;
    *pFields = 0;
    char szTemp[32];
    char* pOut;
    float* Nums[4];
    int i;
    int counter = 0;

    Nums[0] = &pPos->x;
    Nums[1] = &pPos->y;
    Nums[2] = &pPos->Rot;
    Nums[3] = &pPos->Elev;


    while (*pch == ' ')
        pch++;

    OK = *pch == '(';

    if (OK)
        pch++;

    for (i = 0; OK && i < 4; i++)
    {
        pOut = szTemp;
        while (*pch == ' ')
            pch++;
        while (*pch != ',' && *pch != '\0' && *pch != ')' && *pch != ' ')
        {
            if (pOut == szTemp + sizeof(szTemp) - 1)
                return 0; // a number longer than any position
            *pOut++ = *pch++;
        }
        *pOut = '\0';

        if (szTemp[0] != '\0')
        {
            *Nums[i] = (float) atof(szTemp);
            *pFields |= (unsigned char) (1 << i);
            counter++;
        }

        while (*pch == ' ')
            pch++;

        if (i < 3)
        {
            if (*pch == ',')
                pch++;
            else if (*pch == ')')
                break;
            else
                OK = 0;
        }
    }

    if (OK)
    {
        while (*pch == ' ')
            pch++;
        if (*pch == ')')
            pch++;
        else
            OK = 0;
    }

    *ppch = pch;

    if (counter < min || counter > max) OK = 0;

    return OK;
}

/* helper macros for pattern parsing */
#define IS_VALID_THROW(t) ( ((t) >= '0' && (t) <= '9') || ((t) >= 'a' && (t) <= 'z') || ((t) >= 'A' && (t) <= 'Z') )

/* store the current siteswap being parsed with all style info stripped */
static char* vss = NULL;

char* GetCurrentSite() { return strdup(vss); }

EXT_SITE_INFO* ParsePattern(const char* Site, int* pLen)
{
    PASSING_LAYOUT Layout;
    EXT_SITE_INFO* pInfo = ParsePatternEx(Site, pLen, &Layout);
    int i, Shifted = 0;
    for (i = 0; i < JS_MAX_HANDS; i++)
        Shifted |= Layout.HandShift[i] != 0;
    if (pInfo != NULL && (Layout.Jugglers != 1 || Shifted))
    {
        free(pInfo);
        pInfo = NULL;
        *pLen = 0;
    }
    return pInfo;
}

static EXT_SITE_INFO* ParseSite(const char* Site, int* pLen, int* pJugglers, int Generated);

/* Where ParseSite records the start of each beat it reads, when asked */
static int* pBeatStarts = NULL;
static int BeatStartsMax = 0;

EXT_SITE_INFO* ReadSiteBeats(const char* Site, int* pLen, int* pJugglers, int* pStarts, int Max)
{
    char* pCurrent = vss;  /* the playing site stays current */
    EXT_SITE_INFO* pInfo;
    vss = NULL;
    pBeatStarts = pStarts;
    BeatStartsMax = Max;
    pInfo = ParseSite(Site, pLen, pJugglers, 0);
    pBeatStarts = NULL;
    free(vss);
    vss = pCurrent;
    return pInfo;
}

int SiteBeatStarts(const char* Site, int* pStarts, int Max)
{
    int Len = 0, Jugglers;
    EXT_SITE_INFO* pInfo = ReadSiteBeats(Site, &Len, &Jugglers, pStarts, Max);
    if (pInfo == NULL)
        return -1;
    free(pInfo);
    return Len;
}

int IsOneThrow(const char* Site)
{
    int Len = 0, Jugglers;
    char* pCurrent = vss;  /* the playing site stays current */
    EXT_SITE_INFO* pInfo;
    int OK;
    vss = NULL;
    pInfo = ParseSite(Site, &Len, &Jugglers, 0);
    OK = pInfo != NULL && Len == 1 && Jugglers == 1 && pInfo[0].NextMember < 0;
    free(pInfo);
    free(vss);
    vss = pCurrent;
    return OK;
}

/* Like ParsePattern, but also accepts passing patterns: a site "J<n>:<site>"
 * shared by n jugglers (four-handed siteswap for n = 2), and the notations of
 * js_passing.h (Prechac, synchronous passing, solo sync), which are turned
 * into that form.  pLayout says how the jugglers and hands share the site. */
static EXT_SITE_INFO* ParseThrows(const char* Site, int* pLen, PASSING_LAYOUT* pLayout);

/* The site Times over (multiplexes' other throws after all the beats, as
 * ParseSite has them) */
static EXT_SITE_INFO* RepeatSite(EXT_SITE_INFO* pInfo, int Len, int Times)
{
    int Members = 0, i, c;
    EXT_SITE_INFO* pOut;
    for (i = 0; i < Len; i++)
    {
        int m;
        for (m = pInfo[i].NextMember; m >= 0; m = pInfo[m].NextMember)
            Members++;
    }
    pOut = (EXT_SITE_INFO*) malloc((Len + Members) * Times * sizeof(EXT_SITE_INFO));
    for (c = 0; c < Times; c++)
    {
        for (i = 0; i < Len + Members; i++)
        {
            EXT_SITE_INFO* pTo = &pOut[i < Len ? c * Len + i : Len * Times + c * Members + i - Len];
            *pTo = pInfo[i];
            if (pTo->NextMember >= 0)
                pTo->NextMember = Len * Times + c * Members + pTo->NextMember - Len;
        }
    }
    free(pInfo);
    return pOut;
}

/* The slots the moving jugglers take to come back where they started, 0 when
 * nobody moves */
static int MovesPeriod(const PASSING_LAYOUT* pLayout)
{
    int Period = 0, j;
    for (j = 0; (pLayout->Formation == FORMATION_BODY || pLayout->Formation == FORMATION_WEAVE) &&
                j < pLayout->Jugglers; j++)
    {
        int Slots = pLayout->Track.Beats[j] * pLayout->Jugglers;
        if (pLayout->Track.Keys[j] > 1)
            Period = Period == 0 ? Slots : Period / Gcd(Period, Slots) * Slots;
    }
    return Period;
}

/* The weave's places, the feeder standing at WEAVE_FEEDER facing +x with
 * their right +z: the middle spot, the two outside ones further off, and the
 * ways between them a weaver takes, back round behind the middle to come into
 * it and forward out of it to the side */
#define WEAVE_FEEDER -6.0f
static const float WeaveSpots[4][2] = {{4.0f, 7.0f}, {1.0f, 0.0f}, {4.0f, -7.0f}, {1.0f, 0.0f}};
#define WEAVE_OUT 0.0f   /* out of the middle: forward, and to the side */
#define WEAVE_SIDE 0.6f
#define WEAVE_BACK 8.0f  /* into it: round behind it, from the side */
#define WEAVE_IN 0.4f

/* turned so the default camera looks past the feeder at the weave */
#define WEAVE_TURN 55.0f

static void WeaveKey(JUGGLER_KEY* pKey, float Beat, float x, float z, float Facing)
{
    pKey->Beat = Beat;
    pKey->Place.x = x * CosDeg(WEAVE_TURN) + z * SinDeg(WEAVE_TURN);
    pKey->Place.z = -x * SinDeg(WEAVE_TURN) + z * CosDeg(WEAVE_TURN);
    pKey->Place.Facing = Facing + WEAVE_TURN;
}

/* A weaver facing the feeder */
static void WeaverKey(JUGGLER_KEY* pKey, float Beat, float x, float z)
{
    WeaveKey(pKey, Beat, x, z, FacingTowards(x, z, WEAVE_FEEDER, 0.0f));
}

/* The weavers' tracks: each goes through the spot the feeder passes to,
 * there midway between the pass thrown and caught, and on round to their
 * next; false when the feeder's passes do not go to the three in a way they
 * can weave */
static int MakeWeave(const EXT_SITE_INFO* pInfo, int Len, PASSING_LAYOUT* pLayout)
{
    const int J = 4;
    int Thrown[64], Caught[64], To[64], Passes = 0, Rounds, Slots, s, j, k;
    JUGGLER_TRACK* pTrack = &pLayout->Track;

    if (pLayout->Jugglers != J)
        return 0;
    for (s = 0; s < Len; s += J)
    {
        int w = pInfo[s].Weight, Shift = pLayout->HandShift[s % (2 * J)];
        if (w % J == 0)
            continue;
        if (Passes == 16)
            return 0;
        Thrown[Passes] = s + Shift;
        Caught[Passes] = s + w + pLayout->HandShift[(s + w) % (2 * J)];
        To[Passes++] = (s + w) % J;
    }
    if (Passes == 0)
        return 0;
    /* round until the spots come round too: right, middle, left, middle */
    Rounds = 4 / Gcd(Passes, 4);
    Slots = Rounds * Len;
    memset(pTrack, 0, sizeof(*pTrack));
    pTrack->Keys[0] = 1;
    pTrack->Beats[0] = Slots / J;
    WeaveKey(&pTrack->Key[0][0], 0.0f, WEAVE_FEEDER, 0.0f, 90.0f);
    for (j = 1; j < J; j++)
    {
        int Visits[64], n = 0, i;
        float Start = pLayout->Index[j] * J + j + pLayout->HandShift[j];
        for (k = 0; k < Passes * Rounds; k++)
        {
            if (To[k % Passes] == j)
                Visits[n++] = k;
        }
        if (n == 0 || 2 * n > JS_MAX_KEYS)
            return 0;
        pTrack->Beats[j] = Slots / J;
        for (i = 0; i < n; i++)
        {
            int k0 = Visits[i], k1 = Visits[(i + 1) % n];
            float t0 = Thrown[k0 % Passes] + (k0 / Passes) * Len, c0 = Caught[k0 % Passes] + (k0 / Passes) * Len;
            float t1 = Thrown[k1 % Passes] + (k1 / Passes) * Len + (i + 1 == n ? Slots : 0);
            float c1 = Caught[k1 % Passes] + (k1 / Passes) * Len + (i + 1 == n ? Slots : 0);
            const float* pAt = WeaveSpots[k0 % 4];
            const float* pNext = WeaveSpots[k1 % 4];
            /* at the spot between the pass thrown and caught, never still */
            float At = 0.5f * (t0 + c0), Mid = 0.5f * (At + 0.5f * (t1 + c1));
            JUGGLER_KEY* pKey = &pTrack->Key[j][2 * i];
            if (c0 + J > t1)
                return 0;
            WeaverKey(&pKey[0], At, pAt[0], pAt[1]);
            if (pAt[1] == 0.0f && pNext[1] != 0.0f)
                WeaverKey(&pKey[1], Mid, WEAVE_OUT, WEAVE_SIDE * pNext[1]);
            else
                WeaverKey(&pKey[1], Mid, WEAVE_BACK, WEAVE_IN * pAt[1]);
        }
        /* in the juggler's own beats, in order */
        for (i = 0; i < 2 * n; i++)
        {
            float Beat = fmodf((pTrack->Key[j][i].Beat - Start) / J, (float) pTrack->Beats[j]);
            pTrack->Key[j][i].Beat = Beat < 0.0f ? Beat + pTrack->Beats[j] : Beat;
        }
        std::sort(pTrack->Key[j], pTrack->Key[j] + 2 * n,
            [](const JUGGLER_KEY& a, const JUGGLER_KEY& b) { return a.Beat < b.Beat; });
        pTrack->Keys[j] = 2 * n;
    }
    return 1;
}

/* How long a site with moving jugglers can grow to come round with them */
#define MOVES_MAX_SLOTS 2048

EXT_SITE_INFO* ParsePatternEx(const char* Site, int* pLen, PASSING_LAYOUT* pLayout)
{
    int At = FormationStart(Site), End = At;
    char* pThrows;
    EXT_SITE_INFO* pInfo;

    if (Site[At] == '\0')
        return ParseThrows(Site, pLen, pLayout);
    /* the throws before the formation */
    while (End > 0 && isspace((unsigned char) Site[End - 1]))
        End--;
    pThrows = (char*) malloc(End + 1);
    memcpy(pThrows, Site, End);
    pThrows[End] = '\0';
    pInfo = ParseThrows(pThrows, pLen, pLayout);
    free(pThrows);
    if (pInfo != NULL && ReadFormation(Site + At, pLayout->Jugglers, pLayout) &&
        (pLayout->Formation != FORMATION_WEAVE || MakeWeave(pInfo, *pLen, pLayout)))
    {
        /* the site repeats until the jugglers come round too */
        int Period = MovesPeriod(pLayout), Len = *pLen;
        if (Period == 0)
            return pInfo;
        Len = Len / Gcd(Len, Period) * Period;
        if (Len <= MOVES_MAX_SLOTS)
        {
            pInfo = RepeatSite(pInfo, *pLen, Len / *pLen);
            *pLen = Len;
            return pInfo;
        }
    }
    free(pInfo);
    *pLen = 0;
    pLayout->Jugglers = 1;
    return NULL;
}

static EXT_SITE_INFO* ParseThrows(const char* Site, int* pLen, PASSING_LAYOUT* pLayout)
{
    PASSING_PATTERN* pPassing = (PASSING_PATTERN*) malloc(sizeof(PASSING_PATTERN));
    EXT_SITE_INFO* pInfo;

    memset(pLayout, 0, sizeof(*pLayout));
    pLayout->Feeder = -1;
    if (ParsePassing(Site, pPassing))
    {
        char* pSite = PassingToSite(pPassing, pLayout);
        int Throws = PassingThrows(pPassing), Jugglers, i, m;
        free(pPassing);
        pInfo = pSite != NULL ? ParseSite(pSite, pLen, &Jugglers, 1) : NULL;
        free(pSite);
        /* a suffix that reads as more throws in the site */
        for (i = 0; pInfo != NULL && i < *pLen; i++)
        {
            for (m = i; m >= 0; m = pInfo[m].NextMember)
                Throws--;
        }
        if (pInfo != NULL && Throws != 0)
        {
            free(pInfo);
            pInfo = NULL;
        }
        if (pInfo == NULL)
        {
            if (vss != NULL) free(vss);
            vss = strdup("");
            *pLen = 0;
            pLayout->Jugglers = 1;
            return NULL;
        }
        return pInfo;
    }
    free(pPassing);
    return ParseSite(Site, pLen, &pLayout->Jugglers, 0);
}

int ReadBounce(const char* p, int* pBounces, int* pStyle)
{
    const char* q = p + (*p == '^');
    int n = 0;
    while (q[n] == 'B')
        n++;
    if (n == 0)
        return 0;
    *pBounces = n;
    q += n;
    *pStyle = BOUNCE_LIFT;
    if (*q == 'L' || *q == 'F')
        *pStyle = *q++ == 'L' ? BOUNCE_LIFT : BOUNCE_FORCE;
    else if (*q == 'H' && (q[1] == 'L' || q[1] == 'F'))
    {
        *pStyle = q[1] == 'L' ? BOUNCE_HYPERLIFT : BOUNCE_HYPERFORCE;
        q += 2;
    }
    return (int) (q - p);
}

/* Reads one throw at *ppch for beat Slot: the throw, then its bounce, object,
 * positions, snatch and spins.  The throw character goes to *ppVss.  A bounce
 * comes right after the throw ("4BF", or "4^BF" when prefixed, where 'B' is a
 * throw) or after its object letter as "^B…" ("4c^BF").  A "~" right after the
 * throw or its object letter throws it from behind the back ("3~", "3c~"). */
static unsigned char ParseThrow(const char** ppch, EXT_SITE_INFO* pInfo, int Slot, int J,
    int Prefixed, int Generated, char** ppVss)
{
    const char* pch = *ppch;
    unsigned char OK = 1;

    pInfo->Flags = 0;
    pInfo->FromFields = pInfo->ToFields = 0;
    pInfo->ObjectType = OBJECT_DEFAULT;
    pInfo->NextMember = -1;
    pInfo->Bounces = 0;
    pInfo->BounceStyle = BOUNCE_LIFT;

    /* parse throw */
    if (OK) {
      if (IS_VALID_THROW(*pch) && !(Prefixed && *pch >= 'a' && *pch <= 'z'))
      {
          *(*ppVss)++ = *pch;
          pInfo->Weight = *pch >= 'A' ? *pch + 10 - 'A' : *pch - '0';
      }
      else
      {
          OK = 0;
      }
    }

    /* parse behind the back, bounce and object type */
    if (OK)
    {
        pch++;
        if (*pch == '~')
        {
            pInfo->Flags |= HAS_BEHIND;
            pch++;
        }
        if (*pch == '^' || (*pch == 'B' && !Prefixed))
        {
            int n = ReadBounce(pch, &pInfo->Bounces, &pInfo->BounceStyle);
            if (n == 0)
                OK = 0;
            pInfo->Flags |= HAS_BOUNCE;
            pch += n;
        }
        while (*pch == ' ') pch++;

        if (*pch == 'b')
        {
            pInfo->ObjectType = OBJECT_BALL;
            pch++;
        }
        else if (*pch == 'c' || (*pch == 'C' && !Prefixed))
        {
            pInfo->ObjectType = OBJECT_CLUB;
            pch++;
        }
        else if (*pch == 'r' || (*pch == 'R' && !Prefixed))
        {
            pInfo->ObjectType = OBJECT_RING;
            pch++;
        }
        else if (*pch == 'd' || (*pch == 'D' && !Prefixed))
        {
            pInfo->ObjectType = OBJECT_DEFAULT;
            pch++;
        }
        else
        {
            /* No object found, next item must be either site digit, @, a
             * multiplex bracket or a bounce */
            if (IS_VALID_THROW(*pch) || *pch == '@' || *pch == '[' || *pch == ']' || *pch == '^' || *pch == '~')
                pInfo->ObjectType = OBJECT_DEFAULT;
            else if (*pch != 0)
                OK = 0;
        }
        if (OK && *pch == '!' && pInfo->ObjectType == OBJECT_RING)
        {
            pInfo->Flags |= HAS_PANCAKE;
            pch++;
        }
        if (OK && *pch == '~' && (pInfo->Flags & HAS_BEHIND) == 0)
        {
            pInfo->Flags |= HAS_BEHIND;
            pch++;
        }
        /* thrown up past the shoulder: not a gap or a hold, nor one juggler's 1 */
        if (OK && (pInfo->Flags & HAS_BEHIND) != 0 &&
            (pInfo->Weight == 0 || pInfo->Weight == 2 * J || (J == 1 && pInfo->Weight < 3)))
            OK = 0;
        if (OK && *pch == '^' && (pInfo->Flags & HAS_BOUNCE) == 0)
        {
            int n = ReadBounce(pch, &pInfo->Bounces, &pInfo->BounceStyle);
            if (n == 0)
                OK = 0;
            pInfo->Flags |= HAS_BOUNCE;
            pch += n;
        }
    }

    int HasFromPosition = 0;

    /* Parse from position */
    if (OK)
    {
        while (*pch == ' ') pch++;
        if (*pch == '@')
        {
            HasFromPosition = 1;
            pch++;
            GetDefaultThrowPositions(Slot, pInfo->Weight, pInfo->Weight, J, &pInfo->FromPos, &pInfo->ToPos);
            pInfo->Flags |= HAS_FROM_POS;
            OK = ParsePositionText(&pch, &pInfo->FromPos, 2, 4, &pInfo->FromFields);
        }
    }

    /* Parse to position (must be present if there is a from position) */
    if (OK)
    {
        while (*pch == ' ') pch++;
        if (*pch == '>')
        {
            if (!HasFromPosition)
            {
                OK = 0;
            }
            else
            {
                pch++;
                pInfo->Flags |= HAS_TO_POS;
                OK = ParsePositionText(&pch, &pInfo->ToPos, 2, 4, &pInfo->ToFields);
            }
        }
        else if (HasFromPosition)
        {
            OK = 0;
        }
    }

    /* Parse snatch (optional) */
    if (OK)
    {
        while (*pch == ' ') pch++;
        if (*pch == '/')
        {
            POS Snatch;
            unsigned char Fields;
            pch++;
            pInfo->Flags |= HAS_SNATCH;
            OK = ParsePositionText(&pch, &Snatch, 2, 2, &Fields);
            pInfo->SnatchX = Snatch.x;
            pInfo->SnatchY = Snatch.y;
        }
    }

    /* Parse Spins (optional) */
    if (OK)
    {
        int GivenSpins = 0;
        while (*pch == ' ') pch++;
        if (*pch == '*')
        {
            int Backwards = 0;
            GivenSpins = 1;
            pch++;
            OK = 0;
            pInfo->Spins = 0;
            /* "*-1": a turn the other way */
            if (*pch == '-')
            {
                Backwards = 1;
                pch++;
            }
            while (*pch >= '0' && *pch <= '9')
            {
                OK = 1;
                pInfo->Spins = pInfo->Spins * 10 + *pch - '0';
                pch++;
            }
            if (Backwards)
                pInfo->Spins = -pInfo->Spins;
        }
        else
            pInfo->Spins = GetDefaultThrowSpins(pInfo->Weight, J);

        /* with several jugglers or shifted hands the spins follow the
         * flight, worked out in InitPassingThrow, unless the pattern says */
        if (GivenSpins || (J == 1 && !Generated))
            pInfo->Flags |= HAS_SPINS;
    }

    if (pInfo->Flags & HAS_PANCAKE)
    {
        if (pInfo->Weight <= 2 * J || (pInfo->Flags & HAS_BOUNCE))
            OK = 0;
        if (!(pInfo->Flags & HAS_SPINS))
            pInfo->Spins = 1;
        pInfo->Flags |= HAS_SPINS;
    }
    *ppch = pch;
    return OK;
}

/* Generated: the site was written by PassingToSite, so its throw values are
 * slots rather than what the throws look like. */
/* Whether a throw of the given weight from Slot is a pass to the catcher's
 * hand opposite */
static int CrossingPass(int Weight, int Slot, int J)
{
    return Weight % J != 0 && SlotSide(Slot, J) == SlotSide(Slot + Weight, J);
}

static EXT_SITE_INFO* ParseSite(const char* Site, int* pLen, int* pJugglers, int Generated)
{
    const char* Text = Site;
    if (vss != NULL) free(vss);
    vss = (char*)malloc (strlen(Site)+1 * sizeof(char));
    memset(vss, 0, strlen(Site)+1);
    char* cur_throw = vss;

    /* In a J<n>: site throws are 0-9 and A-Z, and objects only lower case, so
     * B, C, D and R after a throw are throws of 11, 12, 13 and 27 */
    int J = 1, Prefixed = 0;
    if (Site[0] == 'J' && Site[1] >= '0' && Site[1] <= '9')
    {
        const char* p = Site + 1;
        int n = 0;
        while (*p >= '0' && *p <= '9' && n <= JS_MAX_JUGGLERS)
            n = n * 10 + *p++ - '0';
        if (*p == ':')
        {
            if (n < 1 || n > JS_MAX_JUGGLERS)
            {
                *pLen = 0;
                *pJugglers = 1;
                return NULL;
            }
            J = n;
            Prefixed = 1;
            Site = p + 1;
        }
    }
    *pJugglers = J;

    const char* pch = Site;
    int Len = 0, Extras = 0, i;
    EXT_SITE_INFO* pInfo = NULL;
    EXT_SITE_INFO* pExtra = NULL;
    unsigned char OK = 1;

    /* A beat is one throw, or a multiplex "[...]" of up to JS_MAX_MULTIPLEX
     * throws, none of them 0.  The highest throw is the beat's entry; the
     * others go after all the beats. */
    while (OK && *pch != 0)
    {
        EXT_SITE_INFO Group[JS_MAX_MULTIPLEX];
        int Members = 0, Primary = 0, m;

        while (*pch == ' ') pch++;
        if (pBeatStarts != NULL && Len < BeatStartsMax)
            pBeatStarts[Len] = (int) (pch - Text);

        if (*pch == '[')
        {
            *cur_throw++ = *pch++;
            while (OK && *pch != ']')
            {
                while (*pch == ' ') pch++;
                OK = Members < JS_MAX_MULTIPLEX &&
                    ParseThrow(&pch, &Group[Members], Len, J, Prefixed, Generated, &cur_throw) &&
                    Group[Members].Weight != 0;
                Members++;
                while (*pch == ' ') pch++;
            }
            OK = OK && Members > 0;
            if (OK)
                *cur_throw++ = *pch++;
        }
        else
        {
            OK = ParseThrow(&pch, &Group[0], Len, J, Prefixed, Generated, &cur_throw);
            Members = 1;
        }

        if (OK)
        {
            /* the hand follows a crossing pass (with which the multiplex leaves
             * the hand together) unless it has several selfs to stay between,
             * else the highest throw, and a hold only when it throws nothing
             * else */
            int Selfs = 0;
            for (m = 0; m < Members; m++)
                Selfs += Group[m].Weight % J == 0 && Group[m].Weight != 2 * J;
            for (m = 1; m < Members; m++)
            {
                int Held = Group[m].Weight == 2 * J, PrimaryHeld = Group[Primary].Weight == 2 * J;
                int Pass = Selfs < 2 && CrossingPass(Group[m].Weight, Len, J);
                int PrimaryPass = Selfs < 2 && CrossingPass(Group[Primary].Weight, Len, J);
                if (Held != PrimaryHeld ? PrimaryHeld :
                    Pass != PrimaryPass ? Pass : Group[m].Weight > Group[Primary].Weight)
                    Primary = m;
            }
            pInfo = (EXT_SITE_INFO*) realloc(pInfo, (Len + 1) * sizeof(EXT_SITE_INFO));
            pInfo[Len] = Group[Primary];
            if (Members > 1)
            {
                int* pLink = &pInfo[Len].NextMember;
                pExtra = (EXT_SITE_INFO*) realloc(pExtra, (Extras + Members - 1) * sizeof(EXT_SITE_INFO));
                for (m = 0; m < Members; m++)
                {
                    if (m == Primary)
                        continue;
                    *pLink = Extras;
                    pExtra[Extras] = Group[m];
                    pLink = &pExtra[Extras].NextMember;
                    Extras++;
                }
                *pLink = -1;
            }
            Len++;
        }
    }

    /* the other throws of multiplexes follow the beats, linked by index */
    if (OK && Extras > 0)
    {
        pInfo = (EXT_SITE_INFO*) realloc(pInfo, (Len + Extras) * sizeof(EXT_SITE_INFO));
        memcpy(pInfo + Len, pExtra, Extras * sizeof(EXT_SITE_INFO));
        for (i = 0; i < Len + Extras; i++)
        {
            if (pInfo[i].NextMember >= 0)
                pInfo[i].NextMember += Len;
        }
    }
    free(pExtra);

    if (!OK && pInfo != NULL)
    {
        free(pInfo);
        pInfo = NULL;
    }

    *pLen = Len;

    return pInfo;
}

#ifdef __cplusplus
}
#endif
