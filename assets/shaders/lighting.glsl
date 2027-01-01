uniform vec3 uEye, uSunDir, uSunCol, uSkyTop, uSkyLow, uFog;
uniform float uTime, uNight, uShopLight;
uniform float uView;     // metres at which the fog has closed, or 0 for no limit
uniform vec4 uShop;      // width, depth, height, unused
uniform mat4 uSunVP[2];
uniform mat4 uTopVP;
uniform sampler2DArrayShadow uSunMap;
uniform sampler2DShadow uTopMap;
uniform vec4 uLamps[12];  // xyz, brightness
uniform vec4 uBeam, uBeamDir;

float hash(vec2 p) { p = fract(p * vec2(123.34, 456.21)); p += dot(p, p + 45.32); return fract(p.x * p.y); }
float noise(vec2 p) { vec2 i = floor(p), f = fract(p); f = f * f * (3. - 2. * f); return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y); }
float fbm(vec2 p) { float s = 0., a = .5; for (int i = 0; i < 4; i++) { s += a * noise(p); p = p * 2.03 + 17.; a *= .5; } return s; }

vec3 sky(vec3 d, bool stars) {
    float h = max(d.y, 0.);
    vec3 c = mix(uSkyLow, uSkyTop, 1. - exp(-h * 3.2));
    float s = max(dot(d, uSunDir), 0.);
    c += uSunCol * (.05 * raise(s, 6.) + .16 * raise(s, 60.));
    if (stars) {
        c += uSunCol * 6. * ramp(.99955, .9998, s);
        if (d.y > .015) {
            vec2 q = d.xz / (d.y + .12);
            float n = fbm(q * .9 + uTime * .006), m = fbm(q * 2.6 - uTime * .004);
            float k = ramp(.50, .74, n * .78 + m * .26) * ramp(.015, .16, d.y);
            c = mix(c, mix(uSkyLow * 1.05, uSunCol * .30 + uSkyTop * .5, .55), k * .85);
            vec2 sp = d.xz / (d.y + .3) * 110., g = floor(sp); float st = step(.994, hash(g)) * ramp(.24, .05, length(fract(sp) - .5)) * uNight * (1. - k);
            c += st * vec3(.7, .8, 1.) * (.4 + .6 * hash(g + 3.));
        }
    }
    return c;
}

float sunShadow(vec3 p, vec3 n) {
    float ndl = dot(n, uSunDir);
    for (int c = 0; c < 2; c++) {
        vec4 q = uSunVP[c] * vec4(p + n * (c == 0 ? .025 : .09), 1.);
        vec3 s = q.xyz * .5 + .5;
        if (all(greaterThan(s.xy, vec2(.01))) && all(lessThan(s.xy, vec2(.99))) && s.z < 1.) {
            float r = 0.; float px = 1. / 2048.;
            for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) r += texture(uSunMap, vec4(s.xy + vec2(x, y) * px * 1.2, float(c), s.z - (c == 0 ? .0006 : .0012)));
            return r / 9.;
        }
    }
    return 1.;
}
// Soft shadow from the ceiling lights, which grounds shelves and people on the shop floor.
float ceilingShadow(vec3 p, vec3 n) {
    vec3 s = (uTopVP * vec4(p + n * .03, 1.)).xyz * .5 + .5;
    if (any(lessThan(s.xy, vec2(0.))) || any(greaterThan(s.xy, vec2(1.)))) return 1.;  // outside the map is lit
    float r = 0., a = hash(gl_FragCoord.xy) * 6.283;
    for (int i = 0; i < 10; i++) { float t = (float(i) + .5) / 10.; float k = a + float(i) * 2.4; r += texture(uTopMap, vec3(s.xy + vec2(cos(k), sin(k)) * sqrt(t) * .016, s.z - .004)); }
    return r / 10.;
}
float insideShop(vec3 p) {
    vec3 a = ramp(vec3(-.02, -.5, -.02), vec3(.03, -.1, .03), p) * (1. - ramp(vec3(uShop.x + .0, uShop.z, uShop.y + .0), vec3(uShop.x + .08, uShop.z + .1, uShop.y + .08), p));
    return a.x * a.y * a.z;
}
float D(float ndh, float a) { float a2 = a * a, d = ndh * ndh * (a2 - 1.) + 1.; return a2 / (3.1416 * d * d + 1e-5); }

vec3 shade(vec3 pos, vec3 N, vec3 albedo, float rough, float metal, float ao) {
    vec3 V = unit(uEye - pos), R = reflect(-V, N);
    float ndv = max(dot(N, V), .001), inside = insideShop(pos + N * .05), a = max(rough * rough, .02);
    vec3 F0 = mix(vec3(.04), albedo, metal), diff = albedo * (1. - metal);
    vec3 F = F0 + (max(vec3(1. - rough), F0) - F0) * raise(1. - ndv, 5.);
    vec3 col = vec3(0);
    float ndl = max(dot(N, uSunDir), 0.);
    if (ndl > 0.) {
        float sh = sunShadow(pos, N);
        vec3 H = unit(uSunDir + V); float ndh = max(dot(N, H), 0.);
        col += uSunCol * ndl * sh * (diff / 3.1416 * 3. + F0 * D(ndh, a) * .25);
    }
    // open sky, fading as you walk away from the windows
    float door = inside * (1. - exp(-max(pos.z, 0.) * .28));
    float skyAmt = mix(1., .30 * (1. - door), inside);
    vec3 amb = mix(uSkyLow * vec3(.62, .58, .52), mix(uSkyLow, uSkyTop, .45), N.y * .5 + .5);
    col += diff * amb * skyAmt * ao;
    col += F * mix(uSkyLow, uSkyTop, clamp(R.y, 0., 1.)) * skyAmt * ao * (1. - rough * .75) * .8;
    if (inside > 0.) {
        float cs = mix(1., ceilingShadow(pos, N), .72);
        vec3 lamp = vec3(1., .88, .70) * uShopLight;
        float down = max(N.y, 0.) * cs, wrap = .34 + .20 * (1. - abs(N.y)) + max(-N.y, 0.) * .10;
        // light pools under the pendant grid
        vec2 g = fract(pos.xz / vec2(2.5, 2.8)) - .5; float pool = exp(-dot(g, g) * 3.2) * .55 + .72;
        col += inside * diff * lamp * (down * .82 * pool + wrap * mix(.75, 1., cs)) * ao;
        col += inside * diff * vec3(.035, .045, .07) * ao;  // never pitch black
        // mirror-ish glints of the pendants on glossy things
        if (R.y > .05) { vec3 h = pos + R * ((uShop.z - .55 - pos.y) / R.y); vec2 q = (fract(h.xz / vec2(2.5, 2.8)) - .5) * vec2(2.5, 2.8);
            float w = .10 + rough * 1.4; float s = exp(-dot(q, q) / (w * w)) * .035 / (w * w); col += inside * F * lamp * s * ao * step(0., h.x) * step(h.x, uShop.x) * step(0., h.z) * step(h.z, uShop.y); }
        col += inside * F * lamp * (.20 * (1. - rough)) * ao;
    } 
    if (uNight > .01) {
        for (int i = 0; i < 12; i++) if (uLamps[i].w > 0.) { vec3 L = uLamps[i].xyz - pos; float d2 = dot(L, L); L /= sqrt(d2); col += (1. - inside) * diff * vec3(1., .72, .42) * uLamps[i].w * max(dot(N, L), 0.) * ramp(-.3, .5, L.y) / (1. + d2 * .55) * uNight; }
        // the shop glows onto the pavement
        float sx = ramp(-1.5, 1.5, pos.x) * (1. - ramp(uShop.x - 1.5, uShop.x + 1.5, pos.x));
        col += (1. - inside) * step(pos.z, .1) * diff * vec3(1., .80, .55) * uShopLight * uNight * sx * exp(min(pos.z, 0.) * .42) * (.35 + .65 * max(N.y, 0.)) * .8 * step(pos.y, 3.2);
        if (uBeam.w > 0.) { vec3 L = pos - uBeam.xyz; float d = length(L); L /= d; float cone = ramp(.80, .97, dot(L, uBeamDir.xyz)); col += diff * vec3(1., .93, .78) * cone * uBeam.w * max(dot(N, -L), .15) / (1. + d * d * .05); }
    }
    return col;
}
vec3 fogged(vec3 c, vec3 pos) {
    float d = length(pos - uEye), f = (1. - exp(-raise(d * .0052, 1.5))) * .9;
    if (uView > 0.) f = max(f, ramp(uView * .55, uView * .95, d));
    return mix(c, uFog, f);
}
