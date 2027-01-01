// The phone renderer's vertex shader. All light is worked out here, so a pixel costs one texture read.
// Defines: SKIN bends people with their bones; SURFACE hands the position and normal on, for the sea, glass, marks and soft shadows.
layout(location = 0) in highp vec3 aPos;
layout(location = 1) in vec3 aNor;
layout(location = 2) in vec2 aUv;
layout(location = 3) in vec4 aCol;
layout(location = 4) in vec4 aMat;
#ifdef SKIN
layout(location = 5) in uvec4 aBone;
layout(location = 6) in vec4 aWeight;
uniform highp sampler2D uBones;
highp vec4 bone(int i) { return texelFetch(uBones, ivec2(i % DATA_W, i / DATA_W), 0); }
#endif
layout(location = 7) in highp vec4 iR0;
layout(location = 8) in highp vec4 iR1;
layout(location = 9) in highp vec4 iR2;
layout(location = 10) in vec4 iTint;
layout(location = 11) in vec4 iMisc;  // label layer, first bone, glow, 1 when it always stands outdoors or 2 for the shop's own glass

#ifdef SURFACE
out highp vec3 vPos;
out mediump vec3 vNor;
out highp vec2 vUv;
flat out mediump vec4 vTint;
flat out mediump float vKind;
#else
out highp vec3 vTex;   // place in the art, and which sheet
out mediump vec3 vLit;  // surface colour times light
out mediump vec4 vAdd;  // light it gives off or mirrors, and fog
#endif

// Sheets of the art texture after the 40 labels, in the order lite.cpp draws them.
#define WHITE 40.
#define PLASTER 41.
#define TILES 42.
#define STONE 43.
#define WOOD 44.
#define BOARDS 45.
#define GROUT 46.
#define FLAGS 47.
#define COBBLES 48.
#define SLABS 49.
#define STRIPES 50.

void main() {
    highp vec3 p = aPos;
    vec3 n = aNor;
#ifdef SKIN
    int base = int(iMisc.y + .5);
    int b0 = base + int(aBone.x) * 3, b1 = base + int(aBone.y) * 3;
    highp vec4 r0 = bone(b0) * aWeight.x + bone(b1) * aWeight.y;
    highp vec4 r1 = bone(b0 + 1) * aWeight.x + bone(b1 + 1) * aWeight.y;
    highp vec4 r2 = bone(b0 + 2) * aWeight.x + bone(b1 + 2) * aWeight.y;
    highp vec4 q = vec4(p, 1.);
    p = vec3(dot(r0, q), dot(r1, q), dot(r2, q));
    n = vec3(dot(r0.xyz, n), dot(r1.xyz, n), dot(r2.xyz, n));
#endif
    highp vec4 local = vec4(p, 1.);
    highp vec3 w = vec3(dot(iR0, local), dot(iR1, local), dot(iR2, local));
    gl_Position = uVP * vec4(w, 1.);

    // normals use the inverse scale of each column
    vec3 X = iR0.xyz, Y = iR1.xyz, Z = iR2.xyz;
    vec3 s = X * X + Y * Y + Z * Z;
    vec3 m = n / max(s, vec3(1e-8));
    vec3 N = unit(vec3(dot(X, m), dot(Y, m), dot(Z, m)));

#ifdef SURFACE
    vPos = w;
    vNor = N;
    vUv = aUv;
    vTint = iTint;
    vKind = iMisc.w;
#else
    int code = int(aCol.a * 255. + .5);
    vec3 alb = raise(aCol.rgb, vec3(2.2));
#ifdef SKIN
    if (code >= 1 && code <= 4) alb *= bone(base + PALETTE + code - 1).rgb;
#endif
    if (code == 5 || code == 20 || code == 32) alb *= iTint.rgb;
    if (code == 32) alb = mix(alb, vec3(.86, .81, .71), .45);

    // which sheet of the art, and where on it
    vec3 A = abs(N);
    highp vec2 flat2 = A.x > .7 ? w.zy : A.y > .7 ? w.xz : w.xy;
    highp vec3 tex = vec3(0., 0., WHITE);
    float more = 1.5;  // patterned sheets hold two thirds of their strength
    vec3 emit = vec3(0.);
    float shop = uSunCol.w, night = uSunDir.w;
    if (code == 10) {
        more = 1.;
        if (iMisc.x < 0.) alb = iTint.rgb;
        else { alb = vec3(1.); tex = vec3(iTint.a > 1.5 ? aUv * iTint.xy : aUv, iMisc.x); }
    }
    else if (code == 20 || code == 31 || code == 33) tex = vec3(flat2 * .25, PLASTER);
    else if (code == 21) {
        // down the slope: height over the steepness
        float steep = max(.25, sqrt(max(0., 1. - N.y * N.y)));
        tex = vec3((A.x > A.z ? w.z : w.x) * .2, w.y / steep * .1625, TILES);
    }
    else if (code == 22) tex = vec3(flat2 * vec2(.2, .1875), STONE);
    else if (code == 23) {
        vec3 a = abs(aNor);
        tex = vec3(a.x > .7 ? aPos.zy : a.y > .7 ? aPos.xz : aPos.xy, WOOD);
    }
    else if (code == 24) tex = vec3(w.xz * vec2(.34375, .275), BOARDS);
    else if (code == 25) tex = vec3(w.xz * .5, GROUT);
    else if (code == 26) tex = vec3(w.xz * .375, FLAGS);
    else if (code == 27) tex = vec3(w.xz * .2875, COBBLES);
    else if (code == 28) tex = vec3(w.xz * vec2(.238, .3125), SLABS);
    else if (code == 32) tex = vec3(aPos.x * 1.55, 0., STRIPES);
    else more = 1.;

    vec3 V = unit(uEye.xyz - w);
    vec3 R = reflect(-V, N);
    float rough = aMat.x, metal = aMat.y, ao = aMat.w;
    if (code == 11) {  // window panes seen from the street
        float own = fract(aMat.z * 7.3 + iTint.r * 3.1 + iTint.b * 5.7);
        emit = mix(uSkyLow.rgb, uSkyTop.rgb, clamp(R.y * 1.6, 0., 1.)) * .42 + vec3(1., .66, .32) * step(.52, own) * smoothstep(.35, .8, night) * (.4 + .8 * own);
        alb = vec3(.02, .035, .045);
    }
    else if (code == 12) emit = alb * (.12 + 3.2 * night);
    else if (code == 13) emit = alb * (.15 + 3.4 * shop);
    else if (code == 14) { emit = mix(alb, vec3(.03, .12, .16), .4) * .8; alb = vec3(.02); }
    else if (code == 34) emit = alb * iTint.a * 2.2;
    if (code < 10 || code == 255) emit += alb * aMat.z * 1.6;
    emit += alb * iMisc.z;

    // the light: sun and sky outdoors, pendants and a glow from the windows indoors
    highp vec3 h = w + N * .1;
    float inside = iMisc.w > .5 ? 0. : step(-.02, h.z) * step(h.z, uShop.y + .05) * step(-.05, h.x) * step(h.x, uShop.x + .05) * step(h.y, uShop.z + .05);
    float deep = max(w.z, 0.);
    float sky = mix(1., .30 * exp(-deep * .28), inside);
    vec3 F0 = mix(vec3(.04), alb, metal);
    float grazing = 1. - max(dot(N, V), 0.);
    float g2 = grazing * grazing;
    vec3 F = F0 + (max(vec3(1. - rough), F0) - F0) * g2 * g2 * grazing;
    vec3 light = uSunCol.rgb * max(dot(N, uSunDir.xyz), 0.) * .955 * mix(1., .5 * exp(-deep * .9), inside);
    light += mix(uSkyLow.rgb * vec3(.62, .58, .52), mix(uSkyLow.rgb, uSkyTop.rgb, .45), N.y * .5 + .5) * sky * ao;
    vec3 shine = mix(uSkyLow.rgb, uSkyTop.rgb, clamp(R.y, 0., 1.)) * sky * (1. - rough * .75) * .8;
    if (inside > 0.) {
        vec3 lamp = vec3(1., .88, .70) * shop;
        vec2 g = fract(w.xz / vec2(2.5, 2.8)) - .5;
        float pool = exp(-dot(g, g) * 3.2) * .55 + .72;
        light += (lamp * (max(N.y, 0.) * .78 * pool + .34 + .20 * (1. - A.y) + max(-N.y, 0.) * .10) + vec3(.035, .045, .07)) * ao;
        shine += lamp * .32 * (1. - rough);
    }
    else if (night > .01) {
        vec3 warm = vec3(0.);
        for (int i = 0; i < int(uFog.w); i++) {
            highp vec3 L = uLamps[i].xyz - w;
            highp float d2 = dot(L, L);
            L *= inversesqrt(d2);
            warm += vec3(1., .72, .42) * (uLamps[i].w * max(dot(N, L), 0.) * smoothstep(-.3, .5, L.y) / (1. + d2 * .55));
        }
        // the shop glows onto the pavement
        float across = smoothstep(-1.5, 1.5, w.x) * (1. - smoothstep(uShop.x - 1.5, uShop.x + 1.5, w.x));
        warm += vec3(1., .80, .55) * (shop * across * exp(min(w.z, 0.) * .42) * (.35 + .65 * max(N.y, 0.)) * .8 * step(w.y, 3.2));
        light += warm * night;
        if (uBeam.w > 0.) {
            highp vec3 L = w - uBeam.xyz;
            highp float d = max(length(L), .01);
            L /= d;
            light += vec3(1., .93, .78) * (smoothstep(.80, .97, dot(L, uBeamDir.xyz)) * uBeam.w * max(dot(N, -L), .15) / (1. + d * d * .05));
        }
    }
    vTex = tex;
    vLit = alb * (1. - metal * .6) * more * light;
    vAdd = vec4(emit + F * shine * ao, fogAt(length(uEye.xyz - w)));
#endif
}
