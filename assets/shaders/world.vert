layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNor;
layout(location = 2) in vec2 aUv;
layout(location = 3) in vec4 aCol;
layout(location = 4) in vec4 aMat;
layout(location = 5) in uvec4 aBone;
layout(location = 6) in vec4 aWeight;
// Buffers read as textures: works on every OpenGL 3.3 driver.
struct Inst { vec4 r0, r1, r2; vec4 tint; vec4 misc; };  // misc: label layer, bone base, glow, unused
uniform samplerBuffer uInsts;
uniform samplerBuffer uBones;  // per person: 13 bones x 3 rows, then shirt, trousers, skin, hair
uniform usamplerBuffer uIds;
uniform int uFirst;
vec4 bone(int i) { return texelFetch(uBones, i); }
uniform mat4 uVP;
invariant gl_Position;  // depth and colour passes must land on the same pixels
#ifndef DEPTH_ONLY
out vec3 vPos; out vec3 vNor; out vec3 vLocal; out vec2 vUv; out vec4 vCol; out vec4 vMat;
flat out vec4 vTint; flat out float vLayer; flat out float vGlow; flat out int vCode;
#endif
vec3 lin(vec3 c) { return raise(c, vec3(2.2)); }
void main() {
    int id = int(texelFetch(uIds, uFirst + gl_InstanceID).r) * 5;
    Inst I = Inst(texelFetch(uInsts, id), texelFetch(uInsts, id + 1), texelFetch(uInsts, id + 2), texelFetch(uInsts, id + 3), texelFetch(uInsts, id + 4));
    vec3 p = aPos, n = aNor;
    int base = int(I.misc.y);
    if (base >= 0) {
        vec4 r0 = vec4(0), r1 = vec4(0), r2 = vec4(0);
        for (int k = 0; k < 2; k++) { int b = base + int(aBone[k]) * 3; float w = aWeight[k]; r0 += bone(b) * w; r1 += bone(b + 1) * w; r2 += bone(b + 2) * w; }
        vec4 q = vec4(p, 1); p = vec3(dot(r0, q), dot(r1, q), dot(r2, q)); n = vec3(dot(r0.xyz, n), dot(r1.xyz, n), dot(r2.xyz, n));
    }
    vec4 q = vec4(p, 1);
    vec3 w = vec3(dot(I.r0, q), dot(I.r1, q), dot(I.r2, q));
    gl_Position = uVP * vec4(w, 1);
#ifndef DEPTH_ONLY
    vec3 X = I.r0.xyz, Y = I.r1.xyz, Z = I.r2.xyz;  // rows; normals use the inverse scale per column
    vec3 s = vec3(dot(vec3(X.x, Y.x, Z.x), vec3(X.x, Y.x, Z.x)), dot(vec3(X.y, Y.y, Z.y), vec3(X.y, Y.y, Z.y)), dot(vec3(X.z, Y.z, Z.z), vec3(X.z, Y.z, Z.z)));
    vec3 m = n / max(s, vec3(1e-8));
    vNor = unit(vec3(dot(X, m), dot(Y, m), dot(Z, m)));
    vPos = w; vLocal = aPos; vUv = aUv; vMat = aMat; vLayer = I.misc.x; vGlow = I.misc.z; vTint = I.tint;
    int code = int(aCol.a * 255.0 + .5); vCode = code;
    vec3 c = lin(aCol.rgb);
    if (code >= 1 && code <= 4 && base >= 0) c *= bone(base + PALETTE + code - 1).rgb;
    else if (code == 5 || code == 20 || code == 32) c *= I.tint.rgb;
    vCol = vec4(c, 1);
#endif
}
