// MiMITA stylized gameplay shader.
//
// This is not a realistic PBR shader. It is designed for movement readability:
// - ambient keeps dark areas playable
// - directional diffuse separates floor/walls/slopes
// - fresnel edge darkening gives silhouettes and tactile geometry
// - fake AO/cavity darkening makes corners and grazing surfaces easier to read
// - debug modes expose UVs, normals, textures, lighting, and AO directly

#version 330 core

out vec4 FragColor;

in vec2 vUV;
in vec3 vWorldPos;
in vec3 vLocalPos;
in vec3 vNormal;
in vec3 vViewDir;
in vec4 vDebugColor;

uniform sampler2D uTex;

// Optional cosmetic material override. Normal player/world draws leave this
// disabled and keep the original uTex/vUV path.
uniform int   uCosmeticTextureEnabled;
uniform vec2  uCosmeticUvOffset;
uniform vec2  uCosmeticUvScale;
uniform float uCosmeticUvRotation;
uniform float uCosmeticBrightness;
uniform float uCosmeticOpacity;

// Debug color path used by world debug line overlays.
uniform int  uUseColor;
uniform vec4 uColor;

// Per-object tint multiplier applied to textured output.
// Set to (1,1,1) by default; weapons and future items override for color tinting.
uniform vec3 uTint;
uniform float uOpacity;
uniform int uOpacityEnabled;

// Alpha cutoff: fragments with alpha below this are discarded
uniform float uAlphaCutoff;
// Local body-part damage holes. Each entry is xyz local center + radius.
uniform int uHoleCount;
uniform vec4 uHole[4];

// Goal-mouth tint. Enabled only for the arena ball draw: any fragment behind
// the goal plane inside the goal mouth renders near-black so the crossing is
// visible before the score registers. Presentation only.
uniform int uGoalTintEnabled;
uniform float uGoalPlaneX;
uniform float uGoalHalfWidth;
uniform float uGoalHeight;

// Debug mode:
// 0 normal stylized render
// 1 UV checkerboard
// 2 lighting only
// 3 texture only
// 4 fake AO only
// 5 normals as color
uniform int uDebugView;

// Directional light. Think of this as a fixed readable sun, not realism.
uniform vec3 uLightDir;

// Higher = brighter dark areas. Useful for gameplay readability.
uniform float uAmbientStrength;
uniform vec3 uAmbientColor;

// Higher = stronger facing-light surfaces. Lower = flatter PS2-like look.
uniform float uDiffuseStrength;

// Higher = darker silhouettes and grazing-angle surfaces.
uniform float uEdgeDarkness;

// Higher = edge effect expands inward from silhouette.
uniform float uEdgeWidth;

// Higher = darker fake contact/cavity shading.
uniform float uAODarkness;

// Higher = sharper AO contrast. Lower = smoother/softer.
uniform float uAOContrast;

// Higher = stronger texture colors. Useful for stylized readability.
uniform float uTextureContrast;

// Higher = brighter texture before lighting.
uniform float uTextureBrightness;

// Global time (seconds)
uniform float uTime;

// Texbreathe — living texture animation
uniform int uTexBreatheEnabled;
uniform float uTexBreatheTime;

// Shadow mapping
uniform sampler2D uShadowMap;
uniform mat4 uShadowMatrix;
uniform float uShadowDarkness;
uniform float uShadowBias;
uniform float uShadowSoftness;
uniform vec3 uShadowTint;
uniform bool uShadowsEnabled;

// Dynamic point lights (PS2 / Silent Hill style)
uniform int uDynamicLightCount;
uniform vec3 uDynamicLightPos[8];
uniform vec3 uDynamicLightColor[8];
uniform float uDynamicLightRadius[8];
uniform float uDynamicLightIntensity[8];

// Mode-gated distance fog (Zombie Tower). Disabled by default.
uniform int uFogEnabled;
uniform vec3 uFogColor;
uniform float uFogDensity;
uniform float uFogStart;
uniform float uFogEnd;
uniform vec3 uCameraPos;
uniform int uCameraProximityFadeEnabled;
uniform float uCameraProximityFadeStart;
uniform float uCameraProximityFadeEnd;

// Presentation-only sightline occlusion for world geometry. It creates local
// holes/screen-door transparency around the camera-to-car/ball sightlines and
// never changes the camera pose or any simulation state.
uniform int uCameraOcclusionEnabled;
uniform int uCameraOcclusionCategoryMask;
uniform float uCameraOcclusionStrength;
uniform float uCameraOcclusionMinOpacity;
uniform float uCameraOcclusionMaxOpacity;
uniform float uCameraOcclusionRadius;
uniform float uCameraOcclusionProximity;
uniform int uCameraOcclusionTargetCount;
uniform vec3 uCameraOcclusionTarget0;
uniform vec3 uCameraOcclusionTarget1;

in vec4 vShadowCoord;

float cameraSegmentDistance(vec3 point, vec3 start, vec3 end)
{
    vec3 delta = end - start;
    float lengthSquared = dot(delta, delta);
    if (lengthSquared <= 1e-8)
        return distance(point, start);
    float t = clamp(dot(point - start, delta) / lengthSquared, 0.0, 1.0);
    return distance(point, start + delta * t);
}

float breatheHash(vec2 p)
{
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453123);
}

vec3 breatheHueShift(vec3 color, float shift)
{
    vec3 p = vec3(0.57735, 0.57735, 0.57735);
    float angle = shift * 6.2832;
    float s = sin(angle);
    float c = cos(angle);
    vec3 u = cross(p, color);
    vec3 v = cross(u, color);
    return color + u * s + v * (1.0 - c);
}

vec2 applyTexbreatheUV(vec2 uv, vec2 seed, float time)
{
    vec2 offset = vec2(
        sin(time * 0.3 + seed.x * 6.28 + breatheHash(seed + 0.5)) * 0.02,
        cos(time * 0.4 + seed.y * 6.28 + breatheHash(seed + 1.7)) * 0.02
    );
    float scale = 1.0 + sin(time * 0.15 + seed.y * 6.28) * 0.03;
    float rotAngle = sin(time * 0.2 + seed.x * 3.14) * 0.04;
    vec2 centered = (uv - 0.5) * scale;
    float cr = cos(rotAngle);
    float sr = sin(rotAngle);
    vec2 rotated = vec2(
        centered.x * cr - centered.y * sr,
        centered.x * sr + centered.y * cr
    );
    return rotated + 0.5 + offset;
}

vec3 applyTexbreatheColor(vec3 color, vec2 seed, float time)
{
    float hueShift = sin(time * 0.25 + seed.x * 6.28) * 0.03;
    float satMul = 1.0 + sin(time * 0.2 + seed.y * 3.14) * 0.05;
    float briMul = 1.0 + sin(time * 0.18 + seed.x * 4.71) * 0.04;
    color = breatheHueShift(color, hueShift);
    color = (color - 0.5) * satMul + 0.5;
    color *= briMul;
    return clamp(color, 0.0, 1.0);
}

vec3 applyTextureTuning(vec3 color)
{
    // Contrast around 0.5 keeps texture art readable without needing PBR.
    color = (color - 0.5) * uTextureContrast + 0.5;
    color *= uTextureBrightness;
    return clamp(color, 0.0, 1.0);
}

float checker(vec2 uv)
{
    // UV debug: if UVs are wrong, this checker stretches, smears, or disappears.
    vec2 c = floor(fract(uv * 12.0) * 2.0);
    return mod(c.x + c.y, 2.0);
}

float sampleShadow(vec3 sc, float bias, float softness)
{
    ivec2 mapSize = textureSize(uShadowMap, 0);
    vec2 texel = 1.0 / vec2(mapSize);
    float radius = softness;
    float s = 0.0;
    for (int x = -1; x <= 1; x++) {
        for (int y = -1; y <= 1; y++) {
            vec2 offset = vec2(x, y) * texel * radius;
            float d = texture(uShadowMap, sc.xy + offset).r;
            s += (sc.z - bias) > d ? 1.0 : 0.0;
        }
    }
    return s / 9.0;
}

void main()
{
    // Punch localized holes through body layers. Other props leave uHoleCount
    // at zero, so the loop is skipped.
    for (int i = 0; i < uHoleCount; ++i) {
        vec3 holeCenter = uHole[i].xyz;
        float holeRadius = uHole[i].w;
        if (holeRadius > 0.0001 && distance(vLocalPos, holeCenter) < holeRadius)
            discard;
    }
    if (uUseColor == 1) {
        FragColor = uColor;
        return;
    }
    if (uUseColor == 2) {
        FragColor = vDebugColor;
        return;
    }

    vec3 N = normalize(vNormal);
    vec3 V = normalize(vViewDir);
    vec3 L = normalize(-uLightDir);

    // Texture sampling:
    // UVs address a 2D image. Mipmaps selected by OpenGL reduce shimmer at distance.
    // The C++ texture loader controls filtering/wrapping; this shader just samples.
    vec2 sampleUV = vUV;
    if (uCosmeticTextureEnabled != 0) {
        vec2 centered = (vUV - vec2(0.5)) /
                        max(uCosmeticUvScale, vec2(0.0001));
        float angle = radians(uCosmeticUvRotation);
        float c = cos(angle);
        float s = sin(angle);
        centered = vec2(
            centered.x * c - centered.y * s,
            centered.x * s + centered.y * c);
        sampleUV = centered + vec2(0.5) + uCosmeticUvOffset;
    }
    vec2 breatheSeed = vWorldPos.xy * 0.1;
    if (uTexBreatheEnabled != 0)
        sampleUV = applyTexbreatheUV(vUV, breatheSeed, uTexBreatheTime);
    vec4 texel = texture(uTex, sampleUV);
    if (uUseColor == 3) {
        FragColor = vec4(texel.rgb * vDebugColor.rgb, texel.a * vDebugColor.a);
        return;
    }
    if (uCosmeticTextureEnabled != 0) {
        texel.rgb *= uCosmeticBrightness;
        texel.a *= uCosmeticOpacity;
    }
    vec3 texColor = applyTextureTuning(texel.rgb) * uTint;
    if (uTexBreatheEnabled != 0)
        texColor = applyTexbreatheColor(texColor, breatheSeed, uTexBreatheTime);

    // Dot product lighting:
    // dot(N, L)=1 means the surface faces the light.
    // dot(N, L)=0 means it is perpendicular and should be darker.
    float ndotl = max(dot(N, L), 0.0);
    float diffuse = ndotl * uDiffuseStrength;

    // Fresnel/edge term:
    // dot(N,V) is low near silhouettes/grazing angles. Darkening those areas makes
    // object outlines easier to read during fast motion.
    float fresnel = pow(1.0 - max(dot(N, V), 0.0), max(uEdgeWidth, 0.001));
    float edgeShade = 1.0 - fresnel * uEdgeDarkness;

    // Fake AO:
    // Cheap global approximation. Up-facing/open surfaces stay brighter, side/down
    // surfaces get a small cavity-like darkening. This is not physically correct;
    // it is here to separate surfaces and make the world more tactile.
    float upward = clamp(N.z * 0.5 + 0.5, 0.0, 1.0);
    float fakeAO = pow(1.0 - upward, max(uAOContrast, 0.001)) * uAODarkness;
    float aoShade = 1.0 - fakeAO;

    vec3 light = uAmbientColor * uAmbientStrength + vec3(diffuse);

    // Dynamic point lights — PS2 / Silent Hill style
    vec3 dynamicContrib = vec3(0.0);
    for (int i = 0; i < uDynamicLightCount; i++) {
        vec3 toLight = uDynamicLightPos[i] - vWorldPos;
        float dist = length(toLight);
        if (dist >= uDynamicLightRadius[i]) continue;
        float atten = clamp(1.0 - dist / uDynamicLightRadius[i], 0.0, 1.0);
        atten = atten * atten;
        vec3 Lp = normalize(toLight);
        float nl = max(dot(N, Lp), 0.0);
        dynamicContrib += uDynamicLightColor[i] * uDynamicLightIntensity[i] * atten * (nl + 0.15);
    }

    vec3 lit = texColor * light * edgeShade * aoShade + dynamicContrib * texColor;

    // Goal crossing: the part of the ball already past the goal plane and
    // inside the mouth is near-black (1/255) so the crossing is obvious.
    if (uGoalTintEnabled != 0 &&
        abs(vWorldPos.x) > uGoalPlaneX &&
        abs(vWorldPos.y) <= uGoalHalfWidth &&
        vWorldPos.z <= uGoalHeight) {
        lit = vec3(1.0 / 255.0);
    }

    if (uFogEnabled != 0) {
        float fogDistance = length(vWorldPos - uCameraPos);
        float fogAmount = uFogEnd > uFogStart
            ? smoothstep(uFogStart, uFogEnd, fogDistance)
            : 1.0 - exp(-max(uFogDensity, 0.0) * fogDistance);
        lit = mix(lit, uFogColor, clamp(fogAmount, 0.0, 1.0));
    }

    // Shadow
    float shadow = 0.0;
    if (uShadowsEnabled) {
        vec3 sc = vShadowCoord.xyz / vShadowCoord.w;
        if (sc.x >= 0.0 && sc.x <= 1.0 && sc.y >= 0.0 && sc.y <= 1.0 && sc.z <= 1.0) {
            shadow = sampleShadow(sc, uShadowBias, uShadowSoftness);
        }
        float shadowFactor = 1.0 - shadow * uShadowDarkness;
        lit = lit * shadowFactor + uShadowTint * shadow * uShadowDarkness;
    }

    // Alpha cutoff: discard transparent fragments when enabled
    if (uAlphaCutoff > 0.0f && texel.a < uAlphaCutoff)
        discard;

    if (uDebugView == 1) {
        float c = checker(vUV);
        FragColor = vec4(mix(vec3(0.05, 0.15, 0.25), vec3(1.0, 0.8, 0.15), c), 1.0);
    } else if (uDebugView == 2) {
        FragColor = vec4(vec3(light * edgeShade) + dynamicContrib, 1.0);
    } else if (uDebugView == 3) {
        FragColor = vec4(texColor, 1.0);
    } else if (uDebugView == 4) {
        FragColor = vec4(vec3(aoShade), 1.0);
    } else if (uDebugView == 5) {
        FragColor = vec4(N * 0.5 + 0.5, 1.0);
    } else {
        float proximityAlpha = 1.0;
        if (uCameraProximityFadeEnabled != 0) {
            float cameraDistance = length(vWorldPos - uCameraPos);
            proximityAlpha = clamp(
                (cameraDistance - uCameraProximityFadeStart) /
                    (uCameraProximityFadeEnd - uCameraProximityFadeStart),
                0.0, 1.0);
        }
        if (uCameraOcclusionEnabled != 0) {
            vec3 occlusionNormal = normalize(vNormal);
            int categoryBit = occlusionNormal.z > 0.65 ? 1
                : (occlusionNormal.z < -0.65 ? 4 : 2);
            if ((uCameraOcclusionCategoryMask & categoryBit) != 0) {
                float sightDistance = 1.0e9;
                if (uCameraOcclusionTargetCount > 0)
                    sightDistance = min(sightDistance, cameraSegmentDistance(
                        vWorldPos, uCameraPos, uCameraOcclusionTarget0));
                if (uCameraOcclusionTargetCount > 1)
                    sightDistance = min(sightDistance, cameraSegmentDistance(
                        vWorldPos, uCameraPos, uCameraOcclusionTarget1));
                float obstruction = 0.0;
                if (uCameraOcclusionRadius > 0.001) {
                    obstruction = 1.0 - smoothstep(
                        uCameraOcclusionRadius * 0.30,
                        uCameraOcclusionRadius, sightDistance);
                }
                float proximity = 0.0;
                if (uCameraOcclusionProximity > 0.001) {
                    proximity = 1.0 - smoothstep(
                        uCameraOcclusionProximity * 0.35,
                        uCameraOcclusionProximity,
                        distance(vWorldPos, uCameraPos));
                }
                float amount = max(obstruction, proximity) *
                               uCameraOcclusionStrength;
                float occlusionAlpha = mix(uCameraOcclusionMaxOpacity,
                                           uCameraOcclusionMinOpacity, amount);
                // Screen-door transparency keeps the world depth-write path
                // intact except at discarded samples, so the car and ball
                // (drawn after the world) remain visible through the opening.
                float noise = fract(52.9829189 * fract(dot(
                    gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
                if (occlusionAlpha <= 0.002 || noise > occlusionAlpha)
                    discard;
            }
        }
        float finalAlpha = texel.a * proximityAlpha;
        if (uOpacityEnabled != 0)
            finalAlpha *= uOpacity;
        if (finalAlpha <= 0.0)
            discard;
        FragColor = vec4(lit, finalAlpha);
    }
}
