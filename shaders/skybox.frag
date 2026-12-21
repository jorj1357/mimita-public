#version 330 core

in vec3 vUVW;

uniform samplerCube uCubeMap;

uniform vec3  uFaceColor[6];
uniform float uFaceAlpha[6];
uniform float uFaceHue[6];
uniform vec2  uFaceStretch[6];
uniform vec2  uFaceUVOffset[6];

uniform float uGlobalHue;
uniform vec2  uGlobalScale;
uniform vec2  uGlobalUVOffset;

out vec4 FragColor;

// Convert RGB to HSV
vec3 rgb2hsv(vec3 col) {
    vec4 K = vec4(0.0, -1.0 / 3.0, 2.0 / 3.0, -1.0);
    vec4 p = mix(vec4(col.bg, K.wz), vec4(col.gb, K.xy), step(col.b, col.g));
    vec4 q = mix(vec4(p.xyw, col.r), vec4(col.r, p.yzx), step(p.x, col.r));
    float d = q.x - min(q.w, q.y);
    float e = 1.0e-10;
    return vec3(abs(q.z + (q.w - q.y) / (6.0 * d + e)), d / (q.x + e), q.x);
}

// Convert HSV to RGB
vec3 hsv2rgb(vec3 col) {
    vec4 K = vec4(1.0, 2.0 / 3.0, 1.0 / 3.0, 3.0);
    vec3 hue = vec3(col.x);
    vec3 p = abs(fract(hue + K.xyz) * 6.0 - K.www);
    vec3 one = vec3(1.0);
    return col.z * mix(one, clamp(p - one, 0.0, 1.0), col.y);
}

// Determine which cubemap face a direction vector hits (for per-face effects)
int faceIndex(vec3 dir) {
    vec3 ad = abs(dir);
    if (ad.x >= ad.y && ad.x >= ad.z) return dir.x >= 0.0 ? 0 : 1; // +X/-X
    if (ad.y >= ad.x && ad.y >= ad.z) return dir.y >= 0.0 ? 2 : 3; // +Y/-Y
    return dir.z >= 0.0 ? 4 : 5; // +Z/-Z
}

// Apply per-face animated stretch to UVW
vec3 faceDirection(vec3 d, int face, vec2 scale, vec2 offset) {
    float major = max(max(abs(d.x), abs(d.y)), abs(d.z));
    vec2 st;
    if (face == 0) st = vec2(-d.z, -d.y);
    else if (face == 1) st = vec2(d.z, -d.y);
    else if (face == 2) st = vec2(d.x, d.z);
    else if (face == 3) st = vec2(d.x, -d.z);
    else if (face == 4) st = vec2(d.x, -d.y);
    else st = vec2(-d.x, -d.y);
    vec2 uv = st / max(major, 0.00001) * 0.5 + 0.5;
    st = fract((uv - 0.5) * scale + 0.5 + offset) * 2.0 - 1.0;
    if (face == 0) return vec3(1.0, -st.y, -st.x);
    if (face == 1) return vec3(-1.0, -st.y, st.x);
    if (face == 2) return vec3(st.x, 1.0, st.y);
    if (face == 3) return vec3(st.x, -1.0, -st.y);
    if (face == 4) return vec3(st.x, -st.y, 1.0);
    return vec3(-st.x, -st.y, -1.0);
}

void main() {
    vec3 dir = normalize(vUVW);
    int fi = faceIndex(dir);
    vec3 stretched = faceDirection(dir, fi,
        uGlobalScale / max(uFaceStretch[fi], vec2(0.01)), uFaceUVOffset[fi] + uGlobalUVOffset);

    vec4 texColor = texture(uCubeMap, stretched);

    // Per-face color tint
    texColor.rgb *= uFaceColor[fi];

    // Per-face hue shift
    vec3 hsv = rgb2hsv(texColor.rgb);
    hsv.x += uFaceHue[fi] + uGlobalHue;
    texColor.rgb = hsv2rgb(hsv);

    // Per-face alpha
    texColor.a *= uFaceAlpha[fi];

    FragColor = texColor;
}
