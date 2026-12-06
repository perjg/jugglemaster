/* Juggler3D, Copyright (c) 2005-2008 Brian Apps <brian@jugglesaver.co.uk>
 *
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * Copyright (c) Per Johan Groland 2025-2026
 *
 * Permission to use, copy, modify, distribute, and sell this software and its
 * documentation for any purpose is hereby granted without fee, provided that
 * the above copyright notice appear in all copies and that both that copyright
 * notice and this permission notice appear in supporting documentation.  No
 * representations are made about the suitability of this software for any
 * purpose.  It is provided "as is" without express or implied warranty.
 *
 * Changes for jmlib and OpenGL ES compatibility
 * Per Johan Groland, (C) 2008
 */

#include "jugglesaver.h"
#include "render_common.h"

// Rendering paths:
// - When USE_SHADER_RENDERING is defined (WebAssembly/WebGL 2.0 or desktop shaders),
//   use the shader/VBO implementation.
// - Otherwise (desktop OpenGL fixed pipeline), use the classic fixed‑function implementation.

#ifdef __cplusplus
extern "C" {
#endif

/*****************************************************************************
 *
 *  Juggle Saver Patterns
 *
 *****************************************************************************
 *
 * This is a selection of some of the more interesting patterns from taken
 * from the Juggle Saver sites.txt file.  I've only used patterns that I
 * originally created.
 */


/*****************************************************************************
 *
 * Rendering
 *
 *****************************************************************************/

// Camera state variables - shared between legacy and ES paths
static float deltaX = 0.0f;
static float deltaY = 0.0f;
static float extraZoom = 0.0f;
static float cameraHeightAdjustment = 0.0f;

static int adjustCameraHeight = 1;

static const float FOV = 70.0f;
static const float DiffCol[] = {1.0f, 0.0f, 0.0f, 1.0f};
static const float BallRad = 0.34f;

// Shared lighting constants









int InitGLDisplayLists(void);

void InitGLSettings(RENDER_STATE* pState, int WireFrame)
{
    srand((unsigned int)time(NULL));

    memset(pState, 0, sizeof(RENDER_STATE));

    if (WireFrame)
        glPolygonMode(GL_FRONT, GL_LINE);

    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);

    glLightfv(GL_LIGHT0, GL_POSITION, LightPos);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, LightDiff);
    glLightfv(GL_LIGHT0, GL_AMBIENT, LightAmb);

    glEnable(GL_SMOOTH);
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);

    glDepthFunc(GL_LESS);
    glEnable(GL_DEPTH_TEST);

    glCullFace(GL_BACK);
    glEnable(GL_CULL_FACE);

    glShadeModel(GL_SMOOTH);

    pState->DLStart = InitGLDisplayLists();
}

static float resetZoom = 0.0f;

static void FrameCamera(RENDER_STATE* pState, const FRAMED_BOX Boxes[2])
{
    /* Try to work out a sensible place to put the camera so that more or less
     * the whole juggling pattern fits into the screen. We assume that the
     * pattern is height limited (i.e. if we get the height right then the width
     * will be OK).  This is a pretty good assumption given that the screen
     * tends to wider than high, and that a juggling pattern is normally much
     * higher than wide.
     *
     * If I could draw a diagram here then it would be much easier to
     * understand but my ASCII-art skills just aren't up to it.
     *
     * Basically we take bounding boxes for the jugglers and for the objects
     * throughout the pattern (FRAMED_BOX).  We assume that the scene is
     * centred at x=0, this reduces our task to finding the corners of their
     * rectangles in z-y that bound the view.
     *
     * Next we work out the best way to fit this rectangle into the perspective
     * transform.  Based on the angle of elevation (+ve angle looks down) and
     * the FOV we can work out whether it's the near or far corners that are
     * the extreme points.  And then trace back from them to find the eye
     * point.
     *
     */

    float ElevRad = pState->CameraElev * PI / 180.0f;
    float cy, cz;
    float ey, ez;
    float d;
    float a;

    float tz, ty, ta;
    float bz, by, ba;
    const PATTERN_INFO* pPattern = pState->pPattern;

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();

    ElevRad = pState->CameraElev * PI / 180.0f;

    /* ta is the angle from a point on the top of the bounding area to the eye
     * similarly ba is the angle from a point on the bottom. */
    ta = (pState->CameraElev  - (FOV - 10.0f) / 2.0f) * PI / 180.0f;
    ba = (pState->CameraElev  + (FOV - 10.0f) / 2.0f) * PI / 180.0f;

    /* (tz, ty) and (bz, by) are the top and bottom extreme points */
    FramingCorners(Boxes, 2, ta, ba, &tz, &ty, &bz, &by);

    /* Solve of the eye location by using a bit of geometry.
     * We know the eye lies on intersection of two lines.  One comes from the
     * top and other from the bottom. Giving two equations:
     *   ez = tz + a * cos(ta) = bz + b * cos(ba)
     *   ey = ty + a * sin(ta) = by + b * sin(ba)
     * We don't bother to solve for b and use Crammer's rule to get
     *         | bz-tz  -cos(ba) |
     *         | by-ty  -sin(ba) |
     *   a =  ----------------------
     *        | cos(ta)   -cos(ba) |
     *        | sin(ta)   -sin(ba) |
     */
    d = cosf(ba) * sinf(ta) - cosf(ta) * sinf(ba);
    a = (cosf(ba) * (by - ty) - sinf(ba) * (bz - tz)) / d;

    ey = ty + a * sinf(ta);
    ez = tz + a * cosf(ta);

    /* now work back from the eye point to get the lookat location */
    cz = 0.0;
    cy = ey - ez * tanf(ElevRad);
    FitFormationInView(pPattern, FOV, pState->AspectRatio, cy, &ey, &ez);

    // adjust the camera for JuggleMaster; below 0 the camera backs away
    if (extraZoom < 0) ez -= (ez * extraZoom);
    if (extraZoom > 0) {
      ez -= (ez * extraZoom);

      float multiplier = 1.0f;

			if (adjustCameraHeight) {
				if (extraZoom >= 0.29f)
					cameraHeightAdjustment = 1.5f * multiplier;
				else
					cameraHeightAdjustment = 1.0f * multiplier;
			}

			cy -= cameraHeightAdjustment;
    }

    /* use the distance from the eye to the scene centre to get a measure
     * of what the far clipping should be.  We then add on a bit more to be
     * comfortable */
    d = sqrtf(ez * ez + (cy - ey) * (cy - ey));
    gluPerspective(FOV, pState->AspectRatio, 0.1f, d + 20.0f);

    float eye[3] = {0.0f, ey, ez};
    float target[3] = {0.0f, CameraCentre(cy), cz};
    float rise = target[1] - ey;
    SetViewHeight(2.0f * sqrtf(ez * ez + rise * rise) * tanf(FOV * PI / 360.0f));
    PanLookAt(deltaX, deltaY, eye, target);
    gluLookAt(eye[0], eye[1], eye[2], target[0], target[1], target[2], 0.0, 1.0, 0.0);

    glMatrixMode(GL_MODELVIEW);
}

void SetCamera(RENDER_STATE* pState)
{
    FRAMED_BOX Boxes[2];
    JugglersBox(pState->pPattern, &Boxes[0]);
    ObjectsBox(pState->pPattern, &Boxes[1]);
    FrameCamera(pState, Boxes);
}

void SetCameraExtraZoom(float f)
{
    extraZoom = f;
    resetZoom = f;
    adjustCameraHeight = 1;
    deltaX = 0.0f;
    deltaY = 0.0f;
}

float GetCameraExtraZoom(void)
{
    return extraZoom;
}

void ResizeGL(RENDER_STATE* pState, int w, int h)
{
    glViewport(0, 0, w, h);
    pState->AspectRatio = (float) w / h;
    SetCamera(pState);
}

void Zoom(RENDER_STATE* pState, float zoom) {
    extraZoom += zoom;
    adjustCameraHeight = 0;
    if (extraZoom >= MAX_EXTRA_ZOOM) extraZoom = MAX_EXTRA_ZOOM;
    if (extraZoom <= MIN_EXTRA_ZOOM) extraZoom = MIN_EXTRA_ZOOM;
    SetCamera(pState);
}

void ResetZoom(RENDER_STATE* pState) {
    SetCameraExtraZoom(resetZoom);
    SetCamera(pState);
}

void SetCameraOffset(RENDER_STATE* pState, float deltaX_, float deltaY_) {
    deltaX = deltaX_;
    deltaY = deltaY_;
    SetCamera(pState);
}

void MoveCamera(RENDER_STATE* pState, float deltaX_, float deltaY_) {
    deltaX += deltaX_;
    deltaY += deltaY_;
    SetCamera(pState);
}

/* Determine the angle at the vertex of a triangle given the length of the
 * three sides. */

double CosineRule(double a, double b, double c)
{
    double cosang = (a * a + b * b - c * c) / (2 * a * b);
    /* If lengths don't form a proper triangle return something sensible.
     * This typically happens with patterns where the juggler reaches too
     * far to get hold of an object. */
    if (cosang < -1.0 || cosang > 1.0)
        return 0;
    else
        return 180.0 * acos(cosang) / PI;
}


/* Spheres for the balls are generated by subdividing each triangle face into
 * four smaller triangles.  We start with an octahedron (8 sides) and repeat the
 * process a number of times.  The result is a mesh that can be split into four
 * panels (like beanbags) and is smoother than the normal stacks and slices
 * approach. */

void InterpolateVertex(
    const float* v1, const float* v2, float t, float* result)
{
    result[0] = v1[0] * (1.0f - t) + v2[0] * t;
    result[1] = v1[1] * (1.0f - t) + v2[1] * t;
    result[2] = v1[2] * (1.0f - t) + v2[2] * t;
}

/* Arrays used to store vertices and normals.
 * All glNormal and glVertex calls originally in juggler3d have been
 * rewritten using vertex and normal arrays for OpenGL ES compatibility
 */
float vertex_arr[256];
float normal_arr[256];

void SetGLVertex(const float* v, float rad, int* offset, int* normal_offset)
{
    float Len = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);

    if (Len >= 1.0e-10f)
    {
        //glNormal3f(v[0] / Len, v[1] / Len, v[2] / Len);
        normal_arr[(*normal_offset)++] = v[0] / Len;
        normal_arr[(*normal_offset)++] = v[1] / Len;
        normal_arr[(*normal_offset)++] = v[2] / Len;
        //glVertex3f(rad * v[0] / Len, rad * v[1] / Len, rad * v[2] / Len);
        vertex_arr[(*offset)++] = rad * v[0] / Len;
        vertex_arr[(*offset)++] = rad * v[1] / Len;
        vertex_arr[(*offset)++] = rad * v[2] / Len;
    }
    else
    {
        //glVertex3fv(v);
        vertex_arr[(*offset)++] = v[0];
        vertex_arr[(*offset)++] = v[1];
        vertex_arr[(*offset)++] = v[2];
    }
}


void SphereSegment(
    const float* v1, const float* v2, const float* v3, float r, int Levels)
{
    int i, j;
    int offset = 0;
    int normal_offset = 0;

    for (i = 0; i < Levels; i++)
    {
        float A[3], B[3], C[3], D[3];

        InterpolateVertex(v3, v1, (float) i / Levels, D);
        InterpolateVertex(v3, v1, (float)(i + 1) / Levels, A);
        InterpolateVertex(v3, v2, (float)(i + 1) / Levels, B);
        InterpolateVertex(v3, v2, (float) i / Levels, C);

        //glBegin(GL_TRIANGLE_STRIP);
        offset = 0;
        normal_offset = 0;

        SetGLVertex(B, r, &offset, &normal_offset);
        SetGLVertex(C, r, &offset, &normal_offset);

        for (j = 1; j <= i; j++)
        {
            float v[3];

            InterpolateVertex(B, A, (float) j / (i + 1), v);
            SetGLVertex(v, r, &offset, &normal_offset);

            InterpolateVertex(C, D, (float) j / i, v);
            SetGLVertex(v, r, &offset, &normal_offset);
        }

        SetGLVertex(A, r, &offset, &normal_offset);

        glEnableClientState(GL_VERTEX_ARRAY);
        glEnableClientState(GL_NORMAL_ARRAY);
        glVertexPointer(3, GL_FLOAT , 0, vertex_arr);
        glNormalPointer(GL_FLOAT, 0, normal_arr);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, offset/3);
        //glEnd();
    }
}


/* OK, this function is a bit of misnomer, it only draws half a sphere.  Indeed
 * it draws two panels and allows us to colour this one way,  then draw the
 * same shape again rotated 90 degrees in a different colour.  Resulting in what
 * looks like a four-panel beanbag in two complementary colours. */

void DrawSphere(float rad)
{
    int Levels = 4;
    float v1[3], v2[3], v3[3];

    v1[0] = 1.0f, v1[1] = 0.0f; v1[2] = 0.0f;
    v2[0] = 0.0f, v2[1] = 1.0f; v2[2] = 0.0f;
    v3[0] = 0.0f, v3[1] = 0.0f; v3[2] = 1.0f;
    SphereSegment(v1, v2, v3, rad, Levels);

    v2[1] = -1.0f;
    SphereSegment(v2, v1, v3, rad, Levels);

    v1[0] = v3[2] = -1.0f;
    SphereSegment(v2, v1, v3, rad, Levels);

    v2[1] = 1.0f;
    SphereSegment(v1, v2, v3, rad, Levels);
}

void DrawFullSphere(float rad) {
    glPushMatrix();
        DrawSphere(rad);
        glRotatef(90.0f, 0.0f, 1.0f, 0.0f);
        DrawSphere(rad);
    glPopMatrix();
}

#define CACHE_SIZE	240

/* Draws a cylinder. Based on the sgi reference OpenGL implementation
 * rewritten for OpenGL ES compatibility
 */
void DrawCylinder(bool outside, float baseRadius, float topRadius, float height, GLint slices, GLint stacks)
{
    GLint i,j;
    GLfloat sinCache[CACHE_SIZE];
    GLfloat cosCache[CACHE_SIZE];
    GLfloat sinCache2[CACHE_SIZE];
    GLfloat cosCache2[CACHE_SIZE];
    GLfloat angle;
    GLfloat zLow, zHigh;
    GLfloat length;
    GLfloat deltaRadius;
    GLfloat zNormal;
    GLfloat xyNormalRatio;
    GLfloat radiusLow, radiusHigh;

    if (slices >= CACHE_SIZE) slices = CACHE_SIZE-1;

    if (slices < 2 || stacks < 1 || baseRadius < 0.0 || topRadius < 0.0 || height < 0.0) {
        return;
    }

    // Compute length (needed for normal calculations)
    deltaRadius = baseRadius - topRadius;
    length = sqrt(deltaRadius*deltaRadius + height*height);
    if (length == 0.0) {
        return;
    }

    zNormal = deltaRadius / length;
    xyNormalRatio = height / length;

    for (i = 0; i < slices; i++) {
        angle = 2 * PI * i / slices;
        if (outside) {
            sinCache2[i] = xyNormalRatio * sin(angle);
            cosCache2[i] = xyNormalRatio * cos(angle);
        }
        else {
            sinCache2[i] = -xyNormalRatio * sin(angle);
            cosCache2[i] = -xyNormalRatio * cos(angle);
        }
        sinCache[i] = sin(angle);
        cosCache[i] = cos(angle);
    }


    sinCache[slices] = sinCache[0];
    cosCache[slices] = cosCache[0];
    sinCache2[slices] = sinCache2[0];
    cosCache2[slices] = cosCache2[0];

    for (j = 0; j < stacks; j++) {
        zLow = j * height / stacks;
        zHigh = (j + 1) * height / stacks;
        radiusLow = baseRadius - deltaRadius * ((float) j / stacks);
        radiusHigh = baseRadius - deltaRadius * ((float) (j + 1) / stacks);

        int offset = 0;
        int normal_offset = 0;

        for (i = 0; i <= slices; i++) {
            normal_arr[normal_offset++] = sinCache2[i];
            normal_arr[normal_offset++] = cosCache2[i];
            normal_arr[normal_offset++] = zNormal;
            normal_arr[normal_offset++] = sinCache2[i];
            normal_arr[normal_offset++] = cosCache2[i];
            normal_arr[normal_offset++] = zNormal;

            if (outside) {
                vertex_arr[offset++] = radiusLow * sinCache[i];
                vertex_arr[offset++] = radiusLow * cosCache[i];
                vertex_arr[offset++] = zLow;
                vertex_arr[offset++] = radiusHigh * sinCache[i];
                vertex_arr[offset++] = radiusHigh * cosCache[i];
                vertex_arr[offset++] = zHigh;
            }
            else {
                vertex_arr[offset++] = radiusHigh * sinCache[i];
                vertex_arr[offset++] = radiusHigh * cosCache[i];
                vertex_arr[offset++] = zHigh;
                vertex_arr[offset++] = radiusLow * sinCache[i];
                vertex_arr[offset++] = radiusLow * cosCache[i];
                vertex_arr[offset++] = zLow;
            }
        }
        glEnableClientState(GL_VERTEX_ARRAY);
        glVertexPointer(3, GL_FLOAT , 0, vertex_arr);
        glEnableClientState(GL_NORMAL_ARRAY);
        glNormalPointer(GL_FLOAT, 0, normal_arr);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, offset/3);
    }
}

void DrawDisk(bool outside, GLfloat innerRadius, GLfloat outerRadius, GLint slices, GLint loops);

/* Draws a cylinder from -> to
 *
 * Based on example at:
 * http://home.neo.rr.com/jparris/OpenGL%20-%20draw%20cylinder%20between%202%20pts.htm
 */
void DrawCylinderAt(POS from, float from_rad, POS to, float to_rad, bool has_disk)
{
	float r2d = 180.0f / PI;

	// orientation vector
	float vx = to.x - from.x;
	float vy = to.y - from.y;
	float vz = to.z - from.z;

	float length = sqrt(vx*vx + vy*vy + vz*vz);

	// rotation vector
	float rx = -vy*vz;
	float ry = +vx*vz;
	float ax = 0.0;

	float zero = 1.0e-3;
	// along z there is no rotation vector: turn about x
	if (fabs(rx) + fabs(ry) < zero * length * length) { rx = 1.0f; ry = 0.0f; }
	if (fabs(vz) < zero)
	{
		ax = r2d*acos(vx / length);	// rotation angle in x-y plane
		if ( vx <= 0.0 ) ax = -ax;
	}
	else
	{
		ax = r2d*acos(vz / length);	// rotation angle
		if ( vz <= 0.0 ) ax = -ax;
	}

	glPushMatrix();
		glTranslatef(from.x, from.y, from.z);

		if (fabs(vz) < zero)
		{
			glRotatef(90.0, 0, 1, 0.0);    // Rotate & align with x axis
			glRotatef(ax, -1.0, 0.0, 0.0); // Rotate to point 2 in x-y plane
		}
		else
		{
			glRotatef(ax, rx, ry, 0.0); // Rotate about rotation vector
		}

    DrawCylinder(true, from_rad, to_rad, length, 18, 1);

    if (has_disk)
    {
      glRotatef(180.0f, 1.0f, 0.0f, 0.0f);
      DrawDisk(true, 0, from_rad, 18, 1);
    }

	glPopMatrix();
}

/* Draws a disk. Based on the sgi reference OpenGL implementation
 * rewritten for OpenGL ES compatibility
 */
void DrawPartialDisk(bool outside, GLfloat innerRadius,
		   GLfloat outerRadius, GLint slices, GLint loops,
		   GLfloat startAngle, GLfloat sweepAngle)
{
    GLint i,j;
    GLfloat sinCache[CACHE_SIZE];
    GLfloat cosCache[CACHE_SIZE];
    GLfloat angle;
    GLfloat deltaRadius;
    GLfloat radiusLow, radiusHigh;
    GLfloat angleOffset;
    GLint finish;

    if (slices >= CACHE_SIZE) slices = CACHE_SIZE-1;
    if (slices < 2 || loops < 1 || outerRadius <= 0.0 || innerRadius < 0.0 || innerRadius > outerRadius) {
      return;
    }

    if (sweepAngle < -360.0) sweepAngle = 360.0;
    if (sweepAngle > 360.0) sweepAngle = 360.0;
    if (sweepAngle < 0) {
        startAngle += sweepAngle;
        sweepAngle = -sweepAngle;
    }

    // Compute length (needed for normal calculations)
    deltaRadius = outerRadius - innerRadius;

    // Cache is the vertex locations cache

    angleOffset = startAngle / 180.0 * PI;
    for (i = 0; i <= slices; i++) {
        angle = angleOffset + ((PI * sweepAngle) / 180.0) * i / slices;
        sinCache[i] = sin(angle);
        cosCache[i] = cos(angle);
    }

    if (sweepAngle == 360.0) {
        sinCache[slices] = sinCache[0];
        cosCache[slices] = cosCache[0];
    }

    int normal_offset = 0;
    int offset = 0;


    if (innerRadius == 0.0) {
        finish = loops - 1;
        offset = 0;

        vertex_arr[offset++] = 0.0;
        vertex_arr[offset++] = 0.0;
        vertex_arr[offset++] = 0.0;
        normal_arr[normal_offset++] = 0.0f;
        normal_arr[normal_offset++] = 0.0f;
        normal_arr[normal_offset++] = outside ? 1.0f : -1.0f;

        radiusLow = outerRadius - deltaRadius * ((float) (loops-1) / loops);

        if (outside) {
            for (i = slices; i >= 0; i--) {
                vertex_arr[offset++] = radiusLow * sinCache[i];
                vertex_arr[offset++] = radiusLow * cosCache[i];
                vertex_arr[offset++] = 0.0;
                normal_arr[normal_offset++] = 0.0f;
                normal_arr[normal_offset++] = 0.0f;
                normal_arr[normal_offset++] = 1.0f;
            }
        }
        else {
            for (i = 0; i <= slices; i++) {
                vertex_arr[offset++] = radiusLow * sinCache[i];
                vertex_arr[offset++] = radiusLow * cosCache[i];
                vertex_arr[offset++] = 0.0;
                normal_arr[normal_offset++] = 0.0f;
                normal_arr[normal_offset++] = 0.0f;
                normal_arr[normal_offset++] = -1.0f;
            }
        }

        glEnableClientState(GL_VERTEX_ARRAY);
        glEnableClientState(GL_NORMAL_ARRAY);
        glVertexPointer(3, GL_FLOAT , 0, vertex_arr);
        glNormalPointer(GL_FLOAT, 0, normal_arr);
        glDrawArrays(GL_TRIANGLE_FAN, 0, offset/3);
    }
    else {
        finish = loops;
    }

    for (j = 0; j < finish; j++) {
        radiusLow = outerRadius - deltaRadius * ((float) j / loops);
        radiusHigh = outerRadius - deltaRadius * ((float) (j + 1) / loops);

        offset = 0;

        for (i = 0; i <= slices; i++) {
            if (outside) {
                vertex_arr[offset++] = radiusLow * sinCache[i];
                vertex_arr[offset++] = radiusLow * cosCache[i];
                vertex_arr[offset++] = 0.0f;
                vertex_arr[offset++] = radiusHigh * sinCache[i];
                vertex_arr[offset++] = radiusHigh * cosCache[i];
                vertex_arr[offset++] = 0.0f;
            }
            else {
                vertex_arr[offset++] = radiusHigh * sinCache[i];
                vertex_arr[offset++] = radiusHigh * cosCache[i];
                vertex_arr[offset++] = 0.0f;
                vertex_arr[offset++] = radiusLow * sinCache[i];
                vertex_arr[offset++] = radiusLow * cosCache[i];
                vertex_arr[offset++] = 0.0f;
            }
        }

        glEnableClientState(GL_VERTEX_ARRAY);
        glVertexPointer(3, GL_FLOAT , 0, vertex_arr);
        glDisableClientState(GL_NORMAL_ARRAY);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, offset/3);
    }
}

void DrawDisk(bool outside, GLfloat innerRadius, GLfloat outerRadius, GLint slices, GLint loops)
{
    DrawPartialDisk(outside, innerRadius, outerRadius, slices, loops, 0.0, 360.0);
}

void DrawRing(void)
{
    const int Facets = 22;
    const float w = 0.1f;
    glRotatef(90.0f, 0.0f, 1.0f, 0.0f);
    glTranslatef(0.0f, 0.0f, -w / 2.0f);

    DrawCylinder(true, 1.0f, 1.0f, w, Facets, 1);
    DrawCylinder(false, 0.7f, 0.7f, w, Facets, 1);

    glTranslatef(0.0f, 0.0f, w);
    DrawDisk(true, 0.7, 1.0f, Facets, 1);

    glRotatef(180.0f, 0.0f, 1.0f, 0.0f);
    glTranslatef(0.0f, 0.0f, w);
    DrawDisk(true, 0.7, 1.0f, Facets, 1);
}


/* The club follows a 'circus club' design i.e. it has stripes running down the
 * body.  The club is draw such that the one stripe uses the current material
 * and the second stripe the standard silver colour. */
void DrawClub(void)
{
    const float r[4] = {0.06f, 0.1f, 0.34f, 0.34f / 2.0f};
    const float z[4] = {-0.4f, 0.6f, 1.35f, 2.1f};
    float na[4];
    const int n = 18;
    int i, j;

    na[0] = (float) atan((r[1] - r[0]) / (z[1] - z[0]));
    na[1] = (float) atan((r[2] - r[1]) / (z[2] - z[1]));
    na[2] = (float) atan((r[3] - r[1]) / (z[3] - z[1]));
    na[3] = (float) atan((r[3] - r[2]) / (z[3] - z[2]));

    int offset = 0;
    int normal_offset = 0;

    for (i = 0; i < n; i += 2)
    {
        float a1 = i * PI * 2.0f / n;
        float a2 = (i + 1) * PI * 2.0f / n;

        //glBegin(GL_TRIANGLE_STRIP);
            for (j = 1; j < 4; j++)
            {
                //glNormal3f(cosf(na[j]) * cosf(a1), cosf(na[j]) * sinf(a1), sinf(na[j]));
                normal_arr[normal_offset++] = cosf(na[j]) * cosf(a1);
                normal_arr[normal_offset++] = cosf(na[j]) * sinf(a1);
                normal_arr[normal_offset++] = sinf(na[j]);

                //glVertex3f(r[j] * cosf(a1), r[j] * sinf(a1), z[j]);
                vertex_arr[offset++] = r[j] * cosf(a1);
                vertex_arr[offset++] = r[j] * sinf(a1);
                vertex_arr[offset++] = z[j];

                //glNormal3f(cosf(na[j]) * cosf(a2), cosf(na[j]) * sinf(a2), sinf(na[j]));
                normal_arr[normal_offset++] = cosf(na[j]) * cosf(a2);
                normal_arr[normal_offset++] = cosf(na[j]) * sinf(a2);
                normal_arr[normal_offset++] = sinf(na[j]);

                //glVertex3f(r[j] * cosf(a2), r[j] * sinf(a2), z[j]);
                vertex_arr[offset++] = r[j] * cosf(a2);
                vertex_arr[offset++] = r[j] * sinf(a2);
                vertex_arr[offset++] = z[j];
            }
        //glEnd();
        glEnableClientState(GL_VERTEX_ARRAY);
        glEnableClientState(GL_NORMAL_ARRAY);
        glVertexPointer(3, GL_FLOAT , 0, vertex_arr);
        glNormalPointer(GL_FLOAT, 0, normal_arr);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, offset/3);
    }

    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE, HandleCol);

    offset = 0;
    normal_offset = 0;

    for (i = 1; i < n; i += 2)
    {
        float a1 = i * PI * 2.0f / n;
        float a2 = (i + 1) * PI * 2.0f / n;

        //glBegin(GL_TRIANGLE_STRIP);
            for (j = 1; j < 4; j++)
            {
                //glNormal3f(cosf(na[j]) * cosf(a1), cosf(na[j]) * sinf(a1),    sinf(na[j]));
                normal_arr[normal_offset++] = cosf(na[j]) * cosf(a1);
                normal_arr[normal_offset++] = cosf(na[j]) * sinf(a1);
                normal_arr[normal_offset++] = sinf(na[j]);

                //glVertex3f(r[j] * cosf(a1), r[j] * sinf(a1), z[j]);
                vertex_arr[offset++] = r[j] * cosf(a1);
                vertex_arr[offset++] = r[j] * sinf(a1);
                vertex_arr[offset++] = z[j];

                //glNormal3f(cosf(na[j]) * cosf(a2), cosf(na[j]) * sinf(a2), sinf(na[j]));
                normal_arr[normal_offset++] = cosf(na[j]) * cosf(a2);
                normal_arr[normal_offset++] = cosf(na[j]) * sinf(a2);
                normal_arr[normal_offset++] = sinf(na[j]);

                //glVertex3f(r[j] * cosf(a2), r[j] * sinf(a2), z[j]);
                vertex_arr[offset++] = r[j] * cosf(a2);
                vertex_arr[offset++] = r[j] * sinf(a2);
                vertex_arr[offset++] = z[j];
            }
        //glEnd();
        glEnableClientState(GL_VERTEX_ARRAY);
        glEnableClientState(GL_NORMAL_ARRAY);
        glVertexPointer(3, GL_FLOAT , 0, vertex_arr);
        glNormalPointer(GL_FLOAT, 0, normal_arr);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, offset/3);
    }

    glTranslatef(0.0f, 0.0f, z[0]);
    DrawCylinder(true, r[0], r[1], z[1] - z[0], n, 1);

    glTranslatef(0.0f, 0.0f, z[3] - z[0]);
    DrawDisk(true, 0.0, r[3], n, 1);
    glRotatef(180.0f, 0.0f, 1.0f, 0.0f);
    glTranslatef(0.0f, 0.0f, z[3] - z[0]);
    DrawDisk(true, 0.0, r[0], n, 1);
}

/* A RoundedBoxMesh shape */
static void DrawRounded(const float* Data, const unsigned short* Indices)
{
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_NORMAL_ARRAY);
    glVertexPointer(3, GL_FLOAT, sizeof(float) * 6, Data);
    glNormalPointer(GL_FLOAT, sizeof(float) * 6, Data + 3);
    glDrawElements(GL_TRIANGLES, ROUNDED_INDICES, GL_UNSIGNED_SHORT, Indices);
}

/* The torso (TorsoMesh) of a juggler whose hips are at the origin */
static void DrawTorsoSlab(void)
{
    static float Data[ROUNDED_VERTICES * 6];
    static unsigned short Indices[ROUNDED_INDICES];
    static bool Built = false;
    if (!Built)
    {
        TorsoMesh(ShoulderPos[1] + 1.0f, Data, Indices);
        Built = true;
    }
    DrawRounded(Data, Indices);
}

/* A foot (FootMesh) round the origin */
static void DrawFoot(void)
{
    static float Data[ROUNDED_VERTICES * 6];
    static unsigned short Indices[ROUNDED_INDICES];
    static bool Built = false;
    if (!Built)
    {
        FootMesh(Data, Indices);
        Built = true;
    }
    DrawRounded(Data, Indices);
}

void DrawTorso()
{
    glPushMatrix();
        glTranslatef(ShoulderPos[0], ShoulderPos[1], -ShoulderPos[2]);
        glRotatef(-90.0f, 0.0f, 1.0f, 0.0f);
        DrawCylinder(true, 0.3, 0.3, ShoulderPos[0] * 2, 18, 1);
    glPopMatrix();

}

/* The torso of a juggler whose hips are at the origin: the slab on legs, else a
 * thin cylinder */
static void DrawTorsoBelowShoulders(int Legs)
{
    if (Legs)
    {
        DrawTorsoSlab();
        return;
    }
    glPushMatrix();
        glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
        DrawCylinder(true, 0.3, 0.3, ShoulderPos[1] + 1.0f, 18, 1);
        glRotatef(180.0f, 1.0f, 0.0f, 0.0f);
        DrawDisk(true, 0.0, 0.3, 18, 1);
    glPopMatrix();
}

static void DrawLegs(float x, float HipY, float BodyZ);

/* The torso of a JuggleSaver juggler (in its own frame) and its legs */
static void DrawBody(int Legs)
{
    glPushMatrix();
        glTranslatef(0.0f, -1.0f, -ShoulderPos[2]);
        DrawTorsoBelowShoulders(Legs);
    glPopMatrix();
    if (Legs)
        DrawLegs(0.0f, -1.0f, -ShoulderPos[2]);
}

void DrawHead()
{
    /* draw the head */
    glPushMatrix();
        glTranslatef(0.0f, ShoulderPos[1] + 1.0f, -ShoulderPos[2]);
        glRotatef(-30.0f, 1.0f, 0.0f, 0.0f);
        DrawCylinder(true, 0.5, 0.5, 0.3, 15, 1);

        glPushMatrix();
            glRotatef(180.0f, 1.0f, 0.0f, 0.0f);
            glRotatef(180.0f, 0.0f, 0.0f, 1.0f);
            DrawDisk(true, 0.0, 0.5, 15, 1);
        glPopMatrix();

        glTranslatef(0.0f, 0.0f, .3f);
        DrawDisk(true, 0.0, 0.5, 15, 1);
    glPopMatrix();
}

void DrawUpperArm()
{
    glPushMatrix();
        DrawSphere(0.3f);
        glRotatef(90.0f, 0.0f, 1.0f, 0.0f);
        DrawSphere(0.3f);
    glPopMatrix();

    DrawCylinder(true, 0.3, 0.3, UArmLen, 12, 1);

    glTranslatef(0.0f, 0.0f, UArmLen);

    glPushMatrix();
        DrawSphere(0.3f);
        glRotatef(90.0f, 0.0f, 1.0f, 0.0f);
        DrawSphere(0.3f);
    glPopMatrix();
}

void DrawForearm()
{
    DrawCylinder(true, 0.3, 0.3 / 2.0f, LArmLen, 12, 1);
    glTranslatef(0.0f, 0.0f, LArmLen);
    DrawDisk(true, 0, 0.3 / 2.0f, 18, 1);
}

/* Drawing the arm requires connecting the upper and fore arm between the
 * shoulder and hand position.  Thinking about things kinematically by treating
 * the shoulder and elbow as ball joints then, provided the arm can stretch far
 * enough, there's a infnite number of ways to position the elbow.  Basically
 * it's possible to fix and hand and shoulder and then rotate the elbow a full
 * 360 degrees.  Clearly human anatomy isn't like this and picking a natural
 * elbow position can be complex.  We chicken out and assume that poking the
 * elbow out by 20 degrees from the lowest position gives a reasonably looking
 * orientation. */

void DrawArm(RENDER_STATE* pState, float TimePos, int Juggler, int Left)
{
    POS Pos;
    float x, y, dz, len, len2, ang, ang2;
    PATTERN_INFO* pPattern = pState->pPattern;

    GetHandPositionEx(pPattern, JugglerHand(pPattern, Juggler, Left), TimePos, &Pos);
    if (pPattern->Jugglers > 1)
        WorldToJuggler(pPattern, Juggler, &Pos, &Pos);

    x = Pos.x + (Left ? -ShoulderPos[0] : ShoulderPos[0]);
    y = Pos.y - ShoulderPos[1];
    dz = ShoulderPos[2] + Pos.z;


    len = sqrtf(x * x + y * y + dz * dz);
    len2 = sqrtf(x * x + dz * dz);

    ang = (float) CosineRule(UArmLen, len, LArmLen);
    ang2 = (float) CosineRule(UArmLen, LArmLen, len);

    if (ang == 0.0 && ang2 == 0)
        ang2 = 180.0;


    glPushMatrix();
        glTranslatef(Left ? ShoulderPos[0] : -ShoulderPos[0], ShoulderPos[1],
            -ShoulderPos[2]);
        glRotatef((float)(180.0f * asin(x / len2) / 3.14f), 0.0f, 1.0f, 0.0f);
        glRotatef((float)(-180.f * asin(y / len) / 3.14), 1.0f, 0.0f, 0.0f);
        glRotatef(Left ? 20.0f : -20.0f, 0.0f, 0.0f, 1.0f);
        glRotatef((float) ang, 1.0f, 0.0f, 0.0f);
        glCallList(DL_UPPERARM + pState->DLStart);

        glRotatef((float)(ang2 - 180.0), 1.0f, 0.0f, 0.f);
        glCallList(DL_FOREARM + pState->DLStart);

    glPopMatrix();
}

/* A disc lying on the floor at (x, y, z), turned by Facing about y: radius rx
 * across and rz in depth, unlit */
static void DrawFloorDisc(float x, float y, float z, float Facing, float rx, float rz)
{
    glPushMatrix();
        glTranslatef(x, y, z);
        glRotatef(Facing, 0.0f, 1.0f, 0.0f);
        glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
        glScalef(rx, rz, 1.0f);
        DrawDisk(true, 0.0f, 1.0f, 24, 1);
    glPopMatrix();
}

static void DrawFloor(void)
{
    glDisable(GL_LIGHTING);
    glColor4fv(FloorCol);
    DrawFloorDisc(0.0f, FLOOR_Y, 0.0f, 0.0f, FLOOR_RADIUS, FLOOR_RADIUS);
    glEnable(GL_LIGHTING);
}

/* Shadows are blended over the floor without hiding each other */
static void BeginShadows(void)
{
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(-1.0f, -2.0f);
}

static void EndShadows(void)
{
    glDisable(GL_POLYGON_OFFSET_FILL);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
}

static void DrawObjectShadow(const POS* pPos)
{
    float r, a;
    ShadowOf(OBJECT_SHADOW_RADIUS, pPos->y - FLOOR_Y, &r, &a);
    glColor4f(0.0f, 0.0f, 0.0f, a);
    DrawFloorDisc(pPos->x, FLOOR_Y, pPos->z, 0.0f, r, r);
}

static void DrawBodyShadow(float x, float z, float Facing)
{
    glColor4f(0.0f, 0.0f, 0.0f, BODY_SHADOW_ALPHA);
    DrawFloorDisc(x, FLOOR_Y, z, Facing, BODY_SHADOW_RADIUS, BODY_SHADOW_DEPTH);
}

/* Legs and hips of a juggler whose torso ends at (x, HipY, BodyZ), drawn in
 * the current frame */
/* The juggler whose legs DrawLegs draws, for their steps (NULL pattern: none) */
static const PATTERN_INFO* pStepping = NULL;
static int Stepping = 0;

static void DrawLegs(float x, float HipY, float BodyZ)
{
    POS hips[2];
    for (int Left = 0; Left < 2; Left++)
    {
        POS pts[LEG_POINTS];
        float Step[3];
        FootStep(pStepping, Stepping, Left, Step);
        LegPoints(x, HipY, BodyZ, Left, Step, pts);
        hips[Left] = pts[0];
        for (int k = 0; k < LEG_POINTS - 1; k++)
        {
            glPushMatrix();
                glTranslatef(pts[k].x, pts[k].y, pts[k].z);
                DrawFullSphere(LegRadius[k]);
            glPopMatrix();
            if (k + 2 < LEG_POINTS)
            {
                POS p1 = pts[k], p2 = pts[k + 1];
                float r1 = LegRadius[k], r2 = LegRadius[k + 1];
                TangentCone(&p1, &r1, &p2, &r2);
                DrawCylinderAt(p1, r1, p2, r2, false);
            }
        }
        glPushMatrix();
            glTranslatef(pts[3].x, pts[3].y, pts[3].z);
            DrawFoot();
        glPopMatrix();
    }
    DrawCylinderAt(hips[0], LegRadius[0], hips[1], LegRadius[0], false);
}

/* In total 6 display lists are used.  There are created based on the DL_
 * constants defined earlier.  The function returns the index of the first
 * display list, all others can be calculated based on an offset from there. */

int InitGLDisplayLists(void)
{
    int s = glGenLists(6);

    glNewList(s + DL_BALL, GL_COMPILE);
      DrawSphere(BallRad);
    glEndList();

    glNewList(s + DL_CLUB, GL_COMPILE);
      DrawClub();
    glEndList();

    glNewList(s + DL_RING, GL_COMPILE);
      DrawRing();
    glEndList();

    glNewList(s + DL_TORSO, GL_COMPILE);
      DrawTorso();
      DrawHead();
    glEndList();

    glNewList(s + DL_UPPERARM, GL_COMPILE);
      DrawUpperArm();
    glEndList();

    glNewList(s + DL_FOREARM, GL_COMPILE);
      DrawForearm();
    glEndList();

    //gluDeleteQuadric(pQuad);
    return s;
}

void DrawGLScene(RENDER_STATE* pState)
{
    float Time = pState->Time;
    int i;

    PATTERN_INFO* pPattern = pState->pPattern;

    if (pPattern != NULL)
        PlaceJugglers(pPattern, Time);
    glClear(GL_DEPTH_BUFFER_BIT | GL_COLOR_BUFFER_BIT);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glTranslatef(5.0f * sinf(pState->TranslateAngle), 0.0f, 0.0f);

    gltrackball_rotate (pState->trackball);

    glRotatef(pState->SpinAngle, 0.0f, 1.0f, 0.0f);
    glTranslatef(0.0, 0.0, -1.0f);

    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE, DiffCol);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, SpecCol);
    glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, 60.0f);

    if (ShowsFloor(pPattern))
        DrawFloor();

    for (i = 0; i < pPattern->Objects; i++)
    {
        POS ObjPos;

        glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE, ObjectColour(i));
        glPushMatrix();

        switch (pPattern->pObjectInfo[i].ObjectType)
        {
            case OBJECT_CLUB:
                GetObjectPosition(pPattern, i, Time, 1.0f, &ObjPos);
                glTranslatef(ObjPos.x, ObjPos.y, ObjPos.z);
                glRotatef(ObjPos.Rot, 0.0f, 1.0f, 0.0f);
                glRotatef(ObjPos.Elev, -1.0f, 0.0f, 0.0f);
                glTranslatef(0.0f, 0.0f, -1.0f);
                glCallList(DL_CLUB + pState->DLStart);
                break;

            case OBJECT_RING:
                GetObjectPosition(pPattern, i, Time, 1.0f, &ObjPos);
                glTranslatef(ObjPos.x, ObjPos.y, ObjPos.z);
                glRotatef(ObjPos.Rot, 0.0f, 1.0f, 0.0f);
                glRotatef(ObjPos.Elev, -1.0f, 0.0f, 0.0f);
                glCallList(DL_RING + pState->DLStart);
                break;

            default:
                GetObjectPosition(pPattern, i, Time, 0.0f, &ObjPos);
                glTranslatef(ObjPos.x, ObjPos.y, ObjPos.z);
                glRotatef(ObjPos.Rot, 0.6963f, 0.6963f, 0.1742f);
                glCallList(DL_BALL + pState->DLStart);
                glRotatef(90.0f, 0.0f, 1.0f, 0.0f);
                glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE,
                    ObjectAltColour(i));
                glCallList(DL_BALL + pState->DLStart);
                break;
        }

        glPopMatrix();
    }

    /* Each juggler is drawn in its own frame (the world frame for one juggler) */
    for (i = 0; i < pPattern->Jugglers; i++)
    {
        glPushMatrix();
        if (pPattern->Jugglers > 1)
        {
            glTranslatef(pPattern->Placement[i].x, 0.0f, pPattern->Placement[i].z);
            glRotatef(pPattern->Placement[i].Facing, 0.0f, 1.0f, 0.0f);
        }
        glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE,
            JugglerBodyColour(pPattern->Jugglers, i));
        glCallList(DL_TORSO + pState->DLStart);
        pStepping = pPattern;
        Stepping = i;
        DrawBody(ShowsLegs(pPattern));
        DrawArm(pState, Time, i, 1);
        DrawArm(pState, Time, i, 0);
        glPopMatrix();
    }

    if (ShowsShadows(pPattern))
    {
        BeginShadows();
        for (i = 0; i < pPattern->Objects; i++)
        {
            POS ObjPos;
            int Type = pPattern->pObjectInfo[i].ObjectType;
            GetObjectPosition(pPattern, i, Time,
                Type == OBJECT_CLUB || Type == OBJECT_RING || Type == OBJECT_FISH ? 1.0f : 0.0f, &ObjPos);
            DrawObjectShadow(&ObjPos);
        }
        for (i = 0; i < pPattern->Jugglers; i++)
        {
            POS body;
            float Facing = 0.0f;
            memset(&body, 0, sizeof(body));
            body.z = -ShoulderPos[2];
            if (pPattern->Jugglers > 1)
            {
                JugglerToWorld(pPattern, i, &body);
                Facing = pPattern->Placement[i].Facing;
            }
            DrawBodyShadow(body.x, body.z, Facing);
        }
        EndShadows();
    }
}


int RandInRange(int Min, int Max)
{
    return Min + rand() % (1 + Max - Min);
}


void SetPattern(RENDER_STATE* pState, char* pattern) {
    if (pState->pPattern != NULL)
        ReleasePatternInfo(pState->pPattern);

    pState->pPattern = (PATTERN_INFO*) malloc(sizeof(PATTERN_INFO));

    int ExtSiteLen;
    PASSING_LAYOUT Layout;
    EXT_SITE_INFO* pExtInfo = ParsePatternEx(pattern, &ExtSiteLen, &Layout);
    InitPatternInfoEx(pState->pPattern, NULL, pExtInfo, ExtSiteLen, &Layout);

    /*
    // Post-process: ensure deterministic object types for any OBJECT_DEFAULT
    // Derive from the originating throw's explicit type if present; otherwise
    // fall back to a deterministic choice based on the pattern string.
    if (pState->pPattern && pExtInfo) {
        auto chooseFromPattern = [&](const char* s) {
            // Prefer clubs > rings > balls if present, else balls
            bool hasC=false, hasR=false, hasB=false;
            for (const char* p=s; *p; ++p) {
                if (*p=='c' || *p=='C') hasC=true; else if (*p=='r'||*p=='R') hasR=true; else if (*p=='b'||*p=='B') hasB=true;
            }
            if (hasC) return OBJECT_CLUB; if (hasR) return OBJECT_RING; if (hasB) return OBJECT_BALL; return OBJECT_BALL;
        };
        int fallbackType = chooseFromPattern(pattern);
        for (int i=0; i<pState->pPattern->Objects; ++i) {
            int t = pState->pPattern->pObjectInfo[i].ObjectType;
            int idx = pState->pPattern->pObjectInfo[i].ThrowIndex % ExtSiteLen;
            int tt = pExtInfo[idx].ObjectType;
            if (tt != OBJECT_DEFAULT) pState->pPattern->pObjectInfo[i].ObjectType = tt;
            else if (t == OBJECT_DEFAULT) pState->pPattern->pObjectInfo[i].ObjectType = fallbackType;
        }
    }
    */

    free(pExtInfo);

    pState->CameraElev = 0.0f;
    pState->TranslateAngle = 0.0f;
    pState->SpinAngle = 0.0f;
    pState->Time = PatternStartTime(pState->pPattern);
    SetCamera(pState);
}

void UpdatePattern(
    RENDER_STATE* pState, int MinBalls, int MaxBalls,
    int MinHeightInc, int MaxHeightInc)
{
    if (pState->pPattern != NULL)
        ReleasePatternInfo(pState->pPattern);

    pState->pPattern = (PATTERN_INFO*) malloc(sizeof(PATTERN_INFO));

    if ((rand() % 3) == 1)
    {
        int ExtSiteLen;
        int n = rand() % (PatternTextCount);
        EXT_SITE_INFO* pExtInfo = ParsePattern(PatternText[n], &ExtSiteLen);
        InitPatternInfo(pState->pPattern, NULL, pExtInfo, ExtSiteLen);
        free(pExtInfo);
    }
    else
    {
        int* pRand;
        int ballcount, maxweight;
        const int RandPatternLen = 1500;

        ballcount = RandInRange(MinBalls, MaxBalls);
        maxweight = ballcount  + RandInRange(MinHeightInc, MaxHeightInc);

        pRand = Generate(RandPatternLen, maxweight, ballcount);
        InitPatternInfo(pState->pPattern, pRand, NULL, RandPatternLen);
        free(pRand);
    }

    pState->CameraElev = 50.0f - rand() % 90;
    pState->TranslateAngle = (float)(rand() % 360);
    pState->SpinAngle = (float)(rand() % 360);
    pState->Time = PatternStartTime(pState->pPattern);
    SetCamera(pState);
}

#ifdef __cplusplus
}
#endif

void JMDrawArm(JUGGLEMASTER_RENDER_STATE* pState, int Left)
{
    POS Pos;
    float x, y, len, len2, ang, ang2;

    if (Left) Pos = pState->leftHand;
    else Pos = pState->rightHand;
    //GetHandPosition(pState->pPattern, Left, TimePos, &Pos);

    x = Pos.x + (Left ? -ShoulderPos[0] : ShoulderPos[0]);
    y = Pos.y - ShoulderPos[1];

    //x = -1.0;
    //y = 10.0;

    len = sqrtf(x * x + y * y + ShoulderPos[2] * ShoulderPos[2]);
    len2 = sqrtf(x * x + ShoulderPos[2] * ShoulderPos[2]);

    ang = (float) CosineRule(UArmLen, len, LArmLen);
    ang2 = (float) CosineRule(UArmLen, LArmLen, len);

    if (ang == 0.0 && ang2 == 0)
        ang2 = 180.0;


    glPushMatrix();
        glTranslatef(Left ? ShoulderPos[0] : -ShoulderPos[0], ShoulderPos[1],
            -ShoulderPos[2]);
        glRotatef((float)(180.0f * asin(x / len2) / 3.14f), 0.0f, 1.0f, 0.0f);
        glRotatef((float)(-180.f * asin(y / len) / 3.14), 1.0f, 0.0f, 0.0f);
        glRotatef(Left ? 20.0f : -20.0f, 0.0f, 0.0f, 1.0f);
        glRotatef((float) ang, 1.0f, 0.0f, 0.0f);
        glCallList(DL_UPPERARM + pState->DLStart);

        glRotatef((float)(ang2 - 180.0), 1.0f, 0.0f, 0.f);
        glCallList(DL_FOREARM + pState->DLStart);
    glPopMatrix();
}

/* Draw JuggleSaver Juggler figure (for JuggleMaster pattern) */
void JMDrawJSJuggler(JUGGLEMASTER_RENDER_STATE* pState)
{
    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE, BodyCol);
    glCallList(DL_TORSO + pState->DLStart);
    pStepping = NULL;
    DrawBody(ShowsLegs(NULL));
    JMDrawArm(pState, 1);
    JMDrawArm(pState, 0);
}

/* Draw JuggleMaster Juggler figure (for JuggleMaster patterns only) */
void JMDrawJMJuggler(JUGGLEMASTER_RENDER_STATE* pState)
{
    POS from, to;

    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE, BodyCol);

    // right arm
    for (int i=0; i < 3; i++) {
        from.x = pState->juggler.rx[i];
        from.y = pState->juggler.ry[i];
        from.z = pState->juggler.z[i];

        to.x = pState->juggler.rx[i+1];
        to.y = pState->juggler.ry[i+1];
        to.z = pState->juggler.z[i+1];

        if (i == 4)
          to.y += 0.15f;

        if (i > 0) { // draw spheres for the joints
            glPushMatrix();
                glTranslatef(from.x, from.y, from.z);
                DrawFullSphere(pState->juggler.rad[i]);
            glPopMatrix();
        }

        /*
        glBegin(GL_LINE_STRIP);
            //glColor3f(1.0f,1.0f,1.0f);
            glVertex3f(from.x, from.y, from.z);
            glVertex3f(to.x, to.y, to.z);
        glEnd();
        */

        DrawCylinderAt(from, pState->juggler.rad[i], to, pState->juggler.rad[i+1], i == 0);
    }

    // left arm
    for (int i=0; i < 3; i++) {
        from.x = pState->juggler.lx[i];
        from.y = pState->juggler.ly[i];
        from.z = pState->juggler.z[i];

        to.x = pState->juggler.lx[i+1];
        to.y = pState->juggler.ly[i+1];
        to.z = pState->juggler.z[i+1];

        if (i == 4)
          to.y += 0.15f;

        if (i > 0) { // draw spheres for the joints
            glPushMatrix();
                glTranslatef(from.x, from.y, from.z);
                DrawFullSphere(pState->juggler.rad[i]);
            glPopMatrix();
        }

        DrawCylinderAt(from, pState->juggler.rad[i], to, pState->juggler.rad[i+1], i == 0);
    }

    // complete the body
    from.x = pState->juggler.lx[3];
    from.y = pState->juggler.ly[3];
    from.z = pState->juggler.z[3];

    to.x = pState->juggler.rx[3];
    to.y = pState->juggler.ry[3];
    to.z = pState->juggler.z[3];

    POS mid;
    mid.x = (from.x + to.x) / 2.0f;
    mid.y = pState->juggler.ly[4];
    mid.z = pState->juggler.z[4];

    glPushMatrix();
        glTranslatef(from.x, from.y, from.z);
        DrawFullSphere(pState->juggler.rad[3]);
    glPopMatrix();

    DrawCylinderAt(from, 0.3f, mid, 0.3f, false);

    glPushMatrix();
        glTranslatef(mid.x, mid.y, mid.z);
        DrawFullSphere(pState->juggler.rad[3]);
    glPopMatrix();

    DrawCylinderAt(mid, 0.3f, to, 0.3f, false);

    glPushMatrix();
        glTranslatef(to.x, to.y, to.z);
        DrawFullSphere(pState->juggler.rad[3]);
    glPopMatrix();

    // Torso, on legs
    float height = ShoulderPos[1] + 1.0f;
    if (ShowsLegs(NULL))
        DrawLegs(mid.x, mid.y - height, mid.z);
    glPushMatrix();
        glTranslatef(mid.x, mid.y-height, mid.z);
        DrawTorsoBelowShoulders(ShowsLegs(NULL));
    glPopMatrix();

    /* draw the head */
    glPushMatrix();
        glTranslatef(pState->juggler.hx, pState->juggler.hy, pState->juggler.hz);
        glRotatef(-30.0f, 1.0f, 0.0f, 0.0f);
        DrawCylinder(true, pState->juggler.hr, pState->juggler.hr, 0.3f, 15, 1);

        glPushMatrix();
            glRotatef(180.0f, 1.0f, 0.0f, 0.0f);
            glRotatef(180.0f, 0.0f, 0.0f, 1.0f);
            DrawDisk(true, 0.0f, pState->juggler.hr, 15, 1);
        glPopMatrix();

        glTranslatef(0.0f, 0.0f, 0.3f);
        DrawDisk(true, 0.0f, pState->juggler.hr, 15, 1);
    glPopMatrix();

}

// Render a JuggleMaster state using JuggleSaver
void JMDrawGLScene(JUGGLEMASTER_RENDER_STATE* pState, RENDER_STATE* jsState)
{
    int i;

    glClear(GL_DEPTH_BUFFER_BIT | GL_COLOR_BUFFER_BIT);

    /* the camera frames what the JuggleMaster objects reach, with the
     * JuggleSaver state's view */
    {
        FRAMED_BOX Boxes[2];
        JugglersBox(NULL, &Boxes[0]);
        Boxes[1] = pState->Objects;
        FrameCamera(jsState, Boxes);
    }

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glTranslatef(5.0f * sinf(pState->TranslateAngle), 0.0f, 0.0f);

    gltrackball_rotate (pState->trackball);

    glRotatef(pState->SpinAngle, 0.0f, 1.0f, 0.0f);
    glTranslatef(0.0, 0.0, -1.0f);

    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE, DiffCol);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, SpecCol);
    glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, 60.0f);

    if (ShowsFloor(NULL))
        DrawFloor();

    for (i = 0; i < pState->objectCount; i++)
    {
        //POS ObjPos;

        glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE, ObjectColour(i));
        glPushMatrix();

        switch (pState->objectTypes[i])
        {
            case OBJECT_CLUB:
                glTranslatef(pState->objects[i].x, pState->objects[i].y, pState->objects[i].z);
                glRotatef(pState->objects[i].Rot, 0.0f, 1.0f, 0.0f);
                glRotatef(pState->objects[i].Elev, -1.0f, 0.0f, 0.0f);
                glTranslatef(0.0f, 0.0f, -1.0f);
                glCallList(DL_CLUB + pState->DLStart);
                break;

            case OBJECT_RING:
                glTranslatef(pState->objects[i].x, pState->objects[i].y, pState->objects[i].z);
                glRotatef(pState->objects[i].Rot, 0.0f, 1.0f, 0.0f);
                glRotatef(pState->objects[i].Elev, -1.0f, 0.0f, 0.0f);
                glCallList(DL_RING + pState->DLStart);
                break;

            default:
                glTranslatef(pState->objects[i].x, pState->objects[i].y, pState->objects[i].z);
                glRotatef(pState->objects[i].Rot, 0.6963f, 0.6963f, 0.1742f);
                glCallList(DL_BALL + pState->DLStart);
                glRotatef(90.0f, 0.0f, 1.0f, 0.0f);
                glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE,
                    ObjectAltColour(i));
                glCallList(DL_BALL + pState->DLStart);
                break;
        }

        glPopMatrix();
    }

    if (pState->UseJMJuggler)
        JMDrawJMJuggler(pState);
    else
        JMDrawJSJuggler(pState);

    if (ShowsShadows(NULL))
    {
        BeginShadows();
        for (i = 0; i < pState->objectCount; i++)
            DrawObjectShadow(&pState->objects[i]);
        if (pState->UseJMJuggler)
            DrawBodyShadow((pState->juggler.lx[3] + pState->juggler.rx[3]) / 2.0f, pState->juggler.z[4], 0.0f);
        else
            DrawBodyShadow(0.0f, -ShoulderPos[2], 0.0f);
        EndShadows();
    }
}
