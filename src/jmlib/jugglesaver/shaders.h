/*
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * Copyright (c) Per Johan Groland 2025-2026
 *
 * JuggleMaster is  free software; you can redistribute  it and/or modify
 * it under the  terms of the GNU General  Public License as published
 * by the Free  Software Foundation; either version 2  of the License,
 * or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT  ANY  WARRANTY;  without   even  the  implied  warranty  of
 * MERCHANTABILITY or  FITNESS FOR A PARTICULAR PURPOSE.   See the GNU
 * General Public License for more details.
 */

#ifndef SHADERS_H
#define SHADERS_H

#ifdef USE_OPENGL_ES
// ============================================================================
// GLSL ES 3.00 (WebGL 2.0 / native OpenGL ES 3.0)
// ============================================================================

// Basic flat color shader (for 2D rendering and simple objects)
static const char* flatColorVertexShader = R"(#version 300 es
precision highp float;

in vec3 aPosition;
uniform mat4 uMVPMatrix;

void main() {
    gl_Position = uMVPMatrix * vec4(aPosition, 1.0);
}
)";

static const char* flatColorFragmentShader = R"(#version 300 es
precision highp float;

uniform vec4 uColor;
out vec4 fragColor;

void main() {
    fragColor = uColor;
}
)";

// Phong lighting shader (for 3D rendering with lighting)
static const char* phongVertexShader = R"(#version 300 es
precision highp float;

in vec3 aPosition;
in vec3 aNormal;

uniform mat4 uMVPMatrix;

uniform mat4 uModelViewMatrix;
uniform mat4 uNormalMatrix;

out vec3 vNormal;
out vec3 vFragPos;
out vec3 vLocalPos;

void main() {
    gl_Position = uMVPMatrix * vec4(aPosition, 1.0);
    vFragPos = vec3(uModelViewMatrix * vec4(aPosition, 1.0));
    vNormal = mat3(uNormalMatrix) * aNormal;
    vLocalPos = aPosition;
}
)";

static const char* phongFragmentShader = R"(#version 300 es
precision highp float;

in vec3 vNormal;
in vec3 vFragPos;
in vec3 vLocalPos;

uniform vec4 uColor;
uniform vec3 uLightPos;
uniform vec3 uViewPos;
uniform vec3 uLightColor;
uniform float uAmbient;
uniform float uSpecularStrength;
uniform float uShininess;
// 0: lit, 1: a shadow on the floor, 2: the floor
uniform float uShadow;
uniform vec3 uFloorColor;
uniform vec3 uRimColor;
uniform mat4 uViewInverse;
// Lit by the main light this much, and by this much more from all around; an emissive
// surface (1) shows its colour as it is
uniform vec3 uLightScale;
uniform vec3 uFill;
uniform float uEmissive;
// Glitter (1): flakes fixed on the surface, each tilted its own way, flashing as one catches the light
uniform float uGlitter;
// A shadow's share of the floor's colour
uniform float uShadowTone;
// Glowing objects light what is near them: positions in view space
uniform int uGlowCount;
uniform vec3 uGlowPos[16];
uniform vec3 uGlowColor[16];
)"
#include "stage_glsl.h"
R"(

vec3 glowLight(vec3 norm) {
    vec3 light = vec3(0.0);
    for (int i = 0; i < 16; i++) {
        if (i >= uGlowCount) break;
        vec3 toGlow = uGlowPos[i] - vFragPos;
        float d2 = dot(toGlow, toGlow);
        light += uGlowColor[i] * max(dot(norm, toGlow * inversesqrt(d2 + 1e-4)), 0.0) / (1.0 + 0.2 * d2);
    }
    return light;
}

out vec4 fragColor;

vec4 floorAt() {
    vec2 xz = (uViewInverse * vec4(vFragPos, 1.0)).xz;
    if (uSet > 0.5) {
        // nothing falls past the front edge of a theatre's stage
        if (uSet > 3.5 && uSet < 4.5 && xz.y > uRoom.z) discard;
        if (uShowGround < 0.5) {
            vec3 ray = normalize((uViewInverse * vec4(vFragPos, 0.0)).xyz);
            return vec4(bareGround(ray.y), 1.0);
        }
        return vec4(setGround(xz, length(fwidth(xz)) + 1e-4), 1.0);
    }
    if (uSpot.z <= 0.0) return vec4(uFloorColor, 1.0);
    float r = length(xz - uSpot.xy) / uSpot.z;
    float light = 1.0 - smoothstep(0.0, 1.0, r);
    vec3 color = uFloorColor * (0.4 + 1.2 * light) * uLightScale + 0.5 * glowLight(normalize(vNormal));
    return vec4(color, 1.0 - smoothstep(0.6, 1.6, r));
}

void main() {
    if (uShadow > 0.5) {
        vec4 floorColor = floorAt();
        fragColor = uShadow > 1.5 ? floorColor : vec4(floorColor.rgb * uShadowTone, floorColor.a);
        return;
    }
    vec3 ambient = uAmbient * uLightColor;
    vec3 norm = normalize(vNormal);
    vec3 lightDir = normalize(uLightPos - vFragPos);
    float diff = max(dot(norm, lightDir), 0.0);
    vec3 diffuse = diff * uLightColor;
    vec3 viewDir = normalize(uViewPos - vFragPos);
    vec3 reflectDir = reflect(-lightDir, norm);
    float spec = pow(max(dot(viewDir, reflectDir), 0.0), uShininess);
    vec3 specular = uSpecularStrength * spec * uLightColor;
    float rim = pow(1.0 - max(dot(norm, normalize(-vFragPos)), 0.0), 3.0);
    vec3 result = ((ambient + diffuse + specular) * uLightScale + uFill + glowLight(norm)) * uColor.rgb + rim * uRimColor;
    if (uGlitter > 0.0) {
        vec3 cell = floor(vLocalPos * 30.0);
        vec3 tilt = fract(sin(vec3(dot(cell, vec3(127.1, 311.7, 74.7)), dot(cell, vec3(269.5, 183.3, 246.1)),
                                   dot(cell, vec3(113.5, 271.9, 124.6)))) * 43758.5453) - 0.5;
        float glint = pow(max(dot(viewDir, reflect(-lightDir, normalize(norm + 1.2 * tilt))), 0.0), 40.0);
        result += uGlitter * uLightScale * glint * 1.5 * mix(uColor.rgb, vec3(1.0), 0.6);
    }
    // Lit from inside: brightest, nearly white, where the shell faces the camera
    float facing = max(dot(norm, normalize(-vFragPos)), 0.0);
    vec3 glow = uColor.rgb * (0.6 + 0.4 * facing) + vec3(0.5) * pow(facing, 6.0);
    result = mix(result, glow, uEmissive);
    fragColor = vec4(result, uColor.a);
}
)";

// Simple 2D line shader (for pattern trails)
static const char* lineVertexShader = R"(#version 300 es
precision highp float;

in vec2 aPosition;
uniform mat4 uMVPMatrix;

void main() {
    gl_Position = uMVPMatrix * vec4(aPosition, 0.0, 1.0);
}
)";

static const char* lineFragmentShader = R"(#version 300 es
precision highp float;

uniform vec4 uColor;
out vec4 fragColor;

void main() {
    fragColor = uColor;
}
)";

// The backdrop behind everything: a gradient over the direction the camera looks,
// from the ground below the horizon up to the sky
static const char* backdropVertexShader = R"(#version 300 es
precision highp float;

in vec2 aPosition;
uniform mat4 uInvViewProj;
out vec4 vNear;
out vec4 vFar;
out vec2 vScreen;

void main() {
    gl_Position = vec4(aPosition, 0.0, 1.0);
    vNear = uInvViewProj * vec4(aPosition, -1.0, 1.0);
    vFar = uInvViewProj * vec4(aPosition, 1.0, 1.0);
    vScreen = aPosition;
}
)";

static const char* backdropFragmentShader = R"(#version 300 es
precision highp float;

in vec4 vNear;
in vec4 vFar;
in vec2 vScreen;
uniform vec3 uSky;
uniform vec3 uHorizon;
uniform vec3 uGround;
)"
#include "stage_glsl.h"
R"(
out vec4 fragColor;

void main() {
    vec3 from = vNear.xyz / vNear.w;
    vec3 along = normalize(vFar.xyz / vFar.w - from);
    if (uSet > 0.5) {
        fragColor = vec4(setBackdrop(from, along) * (1.0 - setVignette() * dot(vScreen, vScreen)), 1.0);
        return;
    }
    float y = along.y;
    vec3 color = y > 0.0 ? mix(uHorizon, uSky, smoothstep(0.0, 0.6, y))
                         : mix(uHorizon, uGround, smoothstep(0.0, 0.2, -y));
    fragColor = vec4(color * (1.0 - 0.2 * dot(vScreen, vScreen)), 1.0);
}
)";

// The glow around a glowing object: a disc facing the camera at uCenter (view space),
// added onto what is behind it
static const char* haloVertexShader = R"(#version 300 es
precision highp float;

in vec2 aPosition;
uniform mat4 uProj;
uniform vec3 uCenter;
uniform float uSize;
out vec2 vCorner;

void main() {
    gl_Position = uProj * vec4(uCenter + vec3(aPosition * uSize, 0.0), 1.0);
    vCorner = aPosition;
}
)";

static const char* haloFragmentShader = R"(#version 300 es
precision highp float;

in vec2 vCorner;
uniform vec4 uColor;
out vec4 fragColor;

void main() {
    float r = length(vCorner);
    fragColor = vec4(uColor.rgb, uColor.a * exp(-4.0 * r * r) * (1.0 - smoothstep(0.7, 1.0, r)));
}
)";

// A dot of a flight's dotted line: a round disc facing the camera, on the halo's quad
static const char* dotFragmentShader = R"(#version 300 es
precision highp float;

in vec2 vCorner;
uniform vec4 uColor;
out vec4 fragColor;

void main() {
    fragColor = vec4(uColor.rgb, uColor.a * (1.0 - smoothstep(0.75, 1.0, length(vCorner))));
}
)";

// A motion trail: a ribbon in view space that fades out along aAlpha
static const char* trailVertexShader = R"(#version 300 es
precision highp float;

in vec3 aPosition;
in float aAlpha;
uniform mat4 uProj;
out float vAlpha;

void main() {
    gl_Position = uProj * vec4(aPosition, 1.0);
    vAlpha = aAlpha;
}
)";

static const char* trailFragmentShader = R"(#version 300 es
precision highp float;

in float vAlpha;
uniform vec3 uColor;
out vec4 fragColor;

void main() {
    fragColor = vec4(uColor, vAlpha);
}
)";

#else
// ============================================================================
// GLSL 1.20 (OpenGL 2.1) for desktop builds with wxWidgets
// ============================================================================

// Basic flat color shader (for 2D rendering and simple objects)
static const char* flatColorVertexShader = R"(#version 120

attribute vec3 aPosition;

uniform mat4 uMVPMatrix;

void main() {
    gl_Position = uMVPMatrix * vec4(aPosition, 1.0);
}
)";

static const char* flatColorFragmentShader = R"(#version 120

uniform vec4 uColor;

void main() {
    gl_FragColor = uColor;
}
)";

// Phong lighting shader (for 3D rendering with lighting)
static const char* phongVertexShader = R"(#version 120

attribute vec3 aPosition;
attribute vec3 aNormal;

uniform mat4 uMVPMatrix;
uniform mat4 uModelViewMatrix;
uniform mat4 uNormalMatrix;

varying vec3 vNormal;
varying vec3 vFragPos;
varying vec3 vLocalPos;

void main() {
    gl_Position = uMVPMatrix * vec4(aPosition, 1.0);
    vFragPos = vec3(uModelViewMatrix * vec4(aPosition, 1.0));
    vNormal = mat3(uNormalMatrix) * aNormal;
    vLocalPos = aPosition;
}
)";

static const char* phongFragmentShader = R"(#version 120

varying vec3 vNormal;
varying vec3 vFragPos;
varying vec3 vLocalPos;

uniform vec4 uColor;
uniform vec3 uLightPos;
uniform vec3 uViewPos;
uniform vec3 uLightColor;
uniform float uAmbient;
uniform float uSpecularStrength;
uniform float uShininess;
// 0: lit, 1: a shadow on the floor, 2: the floor
uniform float uShadow;
uniform vec3 uFloorColor;
uniform vec3 uRimColor;
uniform mat4 uViewInverse;
// Lit by the main light this much, and by this much more from all around; an emissive
// surface (1) shows its colour as it is
uniform vec3 uLightScale;
uniform vec3 uFill;
uniform float uEmissive;
// Glitter (1): flakes fixed on the surface, each tilted its own way, flashing as one catches the light
uniform float uGlitter;
// A shadow's share of the floor's colour
uniform float uShadowTone;
// Glowing objects light what is near them: positions in view space
uniform int uGlowCount;
uniform vec3 uGlowPos[16];
uniform vec3 uGlowColor[16];
)"
#include "stage_glsl.h"
R"(

vec3 glowLight(vec3 norm) {
    vec3 light = vec3(0.0);
    for (int i = 0; i < 16; i++) {
        if (i >= uGlowCount) break;
        vec3 toGlow = uGlowPos[i] - vFragPos;
        float d2 = dot(toGlow, toGlow);
        light += uGlowColor[i] * max(dot(norm, toGlow * inversesqrt(d2 + 1e-4)), 0.0) / (1.0 + 0.2 * d2);
    }
    return light;
}

vec4 floorAt() {
    vec2 xz = (uViewInverse * vec4(vFragPos, 1.0)).xz;
    if (uSet > 0.5) {
        // nothing falls past the front edge of a theatre's stage
        if (uSet > 3.5 && uSet < 4.5 && xz.y > uRoom.z) discard;
        if (uShowGround < 0.5) {
            vec3 ray = normalize((uViewInverse * vec4(vFragPos, 0.0)).xyz);
            return vec4(bareGround(ray.y), 1.0);
        }
        return vec4(setGround(xz, length(fwidth(xz)) + 1e-4), 1.0);
    }
    if (uSpot.z <= 0.0) return vec4(uFloorColor, 1.0);
    float r = length(xz - uSpot.xy) / uSpot.z;
    float light = 1.0 - smoothstep(0.0, 1.0, r);
    vec3 color = uFloorColor * (0.4 + 1.2 * light) * uLightScale + 0.5 * glowLight(normalize(vNormal));
    return vec4(color, 1.0 - smoothstep(0.6, 1.6, r));
}

void main() {
    if (uShadow > 0.5) {
        vec4 floorColor = floorAt();
        gl_FragColor = uShadow > 1.5 ? floorColor : vec4(floorColor.rgb * uShadowTone, floorColor.a);
        return;
    }
    vec3 ambient = uAmbient * uLightColor;
    vec3 norm = normalize(vNormal);
    vec3 lightDir = normalize(uLightPos - vFragPos);
    float diff = max(dot(norm, lightDir), 0.0);
    vec3 diffuse = diff * uLightColor;
    vec3 viewDir = normalize(uViewPos - vFragPos);
    vec3 reflectDir = reflect(-lightDir, norm);
    float spec = pow(max(dot(viewDir, reflectDir), 0.0), uShininess);
    vec3 specular = uSpecularStrength * spec * uLightColor;
    float rim = pow(1.0 - max(dot(norm, normalize(-vFragPos)), 0.0), 3.0);
    vec3 result = ((ambient + diffuse + specular) * uLightScale + uFill + glowLight(norm)) * uColor.rgb + rim * uRimColor;
    if (uGlitter > 0.0) {
        vec3 cell = floor(vLocalPos * 30.0);
        vec3 tilt = fract(sin(vec3(dot(cell, vec3(127.1, 311.7, 74.7)), dot(cell, vec3(269.5, 183.3, 246.1)),
                                   dot(cell, vec3(113.5, 271.9, 124.6)))) * 43758.5453) - 0.5;
        float glint = pow(max(dot(viewDir, reflect(-lightDir, normalize(norm + 1.2 * tilt))), 0.0), 40.0);
        result += uGlitter * uLightScale * glint * 1.5 * mix(uColor.rgb, vec3(1.0), 0.6);
    }
    // Lit from inside: brightest, nearly white, where the shell faces the camera
    float facing = max(dot(norm, normalize(-vFragPos)), 0.0);
    vec3 glow = uColor.rgb * (0.6 + 0.4 * facing) + vec3(0.5) * pow(facing, 6.0);
    result = mix(result, glow, uEmissive);
    gl_FragColor = vec4(result, uColor.a);
}
)";

// Simple 2D line shader (for pattern trails)
static const char* lineVertexShader = R"(#version 120

attribute vec2 aPosition;

uniform mat4 uMVPMatrix;

void main() {
    gl_Position = uMVPMatrix * vec4(aPosition, 0.0, 1.0);
}
)";

static const char* lineFragmentShader = R"(#version 120

uniform vec4 uColor;

void main() {
    gl_FragColor = uColor;
}
)";

// The backdrop behind everything: a gradient over the direction the camera looks,
// from the ground below the horizon up to the sky
static const char* backdropVertexShader = R"(#version 120

attribute vec2 aPosition;
uniform mat4 uInvViewProj;
varying vec4 vNear;
varying vec4 vFar;
varying vec2 vScreen;

void main() {
    gl_Position = vec4(aPosition, 0.0, 1.0);
    vNear = uInvViewProj * vec4(aPosition, -1.0, 1.0);
    vFar = uInvViewProj * vec4(aPosition, 1.0, 1.0);
    vScreen = aPosition;
}
)";

static const char* backdropFragmentShader = R"(#version 120

varying vec4 vNear;
varying vec4 vFar;
varying vec2 vScreen;
uniform vec3 uSky;
uniform vec3 uHorizon;
uniform vec3 uGround;
)"
#include "stage_glsl.h"
R"(
void main() {
    vec3 from = vNear.xyz / vNear.w;
    vec3 along = normalize(vFar.xyz / vFar.w - from);
    if (uSet > 0.5) {
        gl_FragColor = vec4(setBackdrop(from, along) * (1.0 - setVignette() * dot(vScreen, vScreen)), 1.0);
        return;
    }
    float y = along.y;
    vec3 color = y > 0.0 ? mix(uHorizon, uSky, smoothstep(0.0, 0.6, y))
                         : mix(uHorizon, uGround, smoothstep(0.0, 0.2, -y));
    gl_FragColor = vec4(color * (1.0 - 0.2 * dot(vScreen, vScreen)), 1.0);
}
)";

// The glow around a glowing object: a disc facing the camera at uCenter (view space),
// added onto what is behind it
static const char* haloVertexShader = R"(#version 120

attribute vec2 aPosition;
uniform mat4 uProj;
uniform vec3 uCenter;
uniform float uSize;
varying vec2 vCorner;

void main() {
    gl_Position = uProj * vec4(uCenter + vec3(aPosition * uSize, 0.0), 1.0);
    vCorner = aPosition;
}
)";

static const char* haloFragmentShader = R"(#version 120

varying vec2 vCorner;
uniform vec4 uColor;

void main() {
    float r = length(vCorner);
    gl_FragColor = vec4(uColor.rgb, uColor.a * exp(-4.0 * r * r) * (1.0 - smoothstep(0.7, 1.0, r)));
}
)";

// A dot of a flight's dotted line: a round disc facing the camera, on the halo's quad
static const char* dotFragmentShader = R"(#version 120

varying vec2 vCorner;
uniform vec4 uColor;

void main() {
    gl_FragColor = vec4(uColor.rgb, uColor.a * (1.0 - smoothstep(0.75, 1.0, length(vCorner))));
}
)";

// A motion trail: a ribbon in view space that fades out along aAlpha
static const char* trailVertexShader = R"(#version 120

attribute vec3 aPosition;
attribute float aAlpha;
uniform mat4 uProj;
varying float vAlpha;

void main() {
    gl_Position = uProj * vec4(aPosition, 1.0);
    vAlpha = aAlpha;
}
)";

static const char* trailFragmentShader = R"(#version 120

varying float vAlpha;
uniform vec3 uColor;

void main() {
    gl_FragColor = vec4(uColor, vAlpha);
}
)";

#endif // USE_OPENGL_ES

#endif // SHADERS_H
