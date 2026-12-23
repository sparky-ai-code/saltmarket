in vec3 vPos; in vec3 vNor; in vec3 vLocal; in vec2 vUv; in vec4 vCol; in vec4 vMat;
flat in vec4 vTint; flat in float vLayer; flat in float vGlow; flat in int vCode;
uniform sampler2DArray uLabels;
uniform float uAlpha;
out vec4 oCol;

float edge(float x, float w) { float f = abs(fract(x - .5) - .5); float a = fwidth(x) * 1.2; return (1. - smoothstep(w - a, w + a, f)) * clamp(1.4 - fwidth(x) * 1.6, 0., 1.); }
float px(vec2 p) { return clamp(1. - max(fwidth(p.x), fwidth(p.y)) * .7, 0., 1.); }  // fades fine detail before it shimmers

void main() {
    vec3 N = normalize(vNor), alb = vCol.rgb, emit = vec3(0); float rough = vMat.x, metal = vMat.y, ao = vMat.w;
    vec3 P = vPos; int c = vCode;
    vec2 flat2 = abs(N.x) > .7 ? P.zy : abs(N.y) > .7 ? P.xz : P.xy;
    if (c == 10) { alb = pow(texture(uLabels, vec3(vUv, vLayer)).rgb, vec3(2.2)); if (vLayer < 0.) alb = vTint.rgb; }
    else if (c == 11) {  // window panes seen from outside
        vec3 R = reflect(normalize(P - uEye), N); float own = fract(vMat.z * 7.3 + vTint.r * 3.1 + vTint.b * 5.7);
        float lit = step(.52, own) * smoothstep(.35, .8, uNight);
        alb = vec3(.02, .035, .045); rough = .15; emit = sky(R, false) * .42 + vec3(1., .66, .32) * lit * (.4 + .8 * own);
    }
    else if (c == 12) emit = alb * (.12 + 3.2 * uNight);
    else if (c == 13) emit = alb * (.15 + 3.4 * uShopLight);
    else if (c == 14) {  // little screens
        vec2 g = vLocal.xy * vec2(26., 30.); float row = floor(g.y), w = hash(vec2(row, 2.)); float bar = step(.25, fract(g.y)) * step(.2, fract(g.x * .11)) * step(fract(g.x * .11), .3 + w * .6);
        emit = mix(alb, vec3(.03, .12, .16), bar * .75) * .8; alb = vec3(.02); rough = .1;
    }
    else if (c == 20) { float n = fbm(flat2 * 1.7), f = fbm(flat2 * 11.); alb *= .88 + .16 * n + .07 * f * px(flat2 * 11.); alb = mix(alb, alb * vec3(.80, .76, .70), smoothstep(1.6, .0, P.y) * .55 * n * 1.6); }
    else if (c == 21) { vec2 q = vec2(abs(N.x) > abs(N.z) ? P.z : P.x, length(vec2(P.y, abs(N.x) > abs(N.z) ? P.x : P.z)) ) * vec2(3.2, 2.6); vec2 id = vec2(floor(q.x), floor(q.y)); float k = px(q); alb *= mix(1., .74 + .42 * hash(id), k); float r = fract(q.y); alb *= mix(1., .62 + .38 * smoothstep(0., .22, r), k); float x = fract(q.x) - .5; N = normalize(N + (abs(N.x) > abs(N.z) ? vec3(0, 0, 1) : vec3(1, 0, 0)) * x * 1.1 * k); }
    else if (c == 22) { vec2 q = flat2 * vec2(1.6, 3.0); q.x += .5 * mod(floor(q.y), 2.); float k = px(q); alb *= mix(1., .82 + .3 * hash(floor(q)), k); alb *= 1. - .42 * max(edge(q.x, .025), edge(q.y, .045)); alb *= .9 + .2 * noise(flat2 * 9.); }
    else if (c == 23) { vec3 l = vLocal; float along = fract(l.x * .9 + l.z * .7) + l.y * .3; float n = noise(vec2((l.x + l.z) * 46., l.y * 5.)) * .5 + noise(vec2(l.y * 46., (l.x + l.z) * 4.)) * .5; alb *= mix(1., .84 + .32 * n, px(flat2 * 40.) * .9) * (.97 + .06 * along); }
    else if (c == 24) {  // floorboards
        vec2 q = P.xz * vec2(5.5, .55); q.y += hash(vec2(floor(q.x), 1.)) * 7.; vec2 id = floor(q); float g = noise(vec2(P.x * 90., P.z * 3.5) + hash(id) * 40.);
        alb *= (.80 + .30 * hash(id)) * mix(1., .86 + .24 * g, px(P.xz * 60.)); alb *= 1. - .6 * max(edge(q.x, .022), edge(q.y, .004)); rough = .38 + .15 * g;
    }
    else if (c == 25) { vec2 q = P.xz * 2.; vec2 id = floor(q); float k = mod(id.x + id.y, 2.); alb = mix(alb, mix(vec3(.80, .76, .67), vec3(.86, .83, .76), step(.6, alb.r)) , k * .85); alb *= .95 + .07 * hash(id); alb *= 1. - .35 * max(edge(q.x, .012), edge(q.y, .012)); rough = .22; }
    else if (c == 26) { vec2 q = P.xz * 3.; q.x += .5 * mod(floor(q.y), 2.); vec2 id = floor(q); alb *= .82 + .32 * hash(id); alb *= .94 + .1 * noise(P.xz * 20.); alb = mix(alb, vec3(.55, .47, .38), max(edge(q.x, .03), edge(q.y, .03)) * .7); rough = .55; }
    else if (c == 27) {  // cobbles
        vec2 q = P.xz * 4.6; q.x += .5 * mod(floor(q.y), 2.) + .12 * noise(P.xz * 3.); vec2 f = fract(q) - .5, id = floor(q); float k = px(P.xz * 5.2), d = length(max(abs(f) - .26, 0.)); float s = smoothstep(.20, .10, d);
        alb *= mix(.86, .62 + .50 * hash(id), k); alb *= mix(1., .38 + .62 * s, k); alb *= .85 + .3 * fbm(P.xz * .35); N = normalize(N + vec3(f.x, 0, f.y) * k * .55 * s); rough = .62 + .25 * hash(id);
    }
    else if (c == 28) { vec2 q = P.xz / vec2(1.05, .8); q.x += .5 * mod(floor(q.y), 2.); vec2 id = floor(q); alb *= .84 + .24 * hash(id); alb *= .84 + .3 * fbm(P.xz * 1.9); alb *= 1. - .55 * max(edge(q.x, .012), edge(q.y, .016)) * px(P.xz); rough = .8; }
    else if (c == 31) { alb *= .72 + .5 * fbm(P.xz * .22) + .2 * noise(P.xz * 1.7); }
    else if (c == 32) { alb = mix(alb, vec3(.86, .81, .71), step(.5, fract(vLocal.x * 1.55))); }
    else if (c == 33) { vec2 q = flat2 * 2.; alb *= .96 + .06 * fbm(flat2 * 2.4); if (P.y < 1.0 && abs(N.y) < .5) { alb *= .80; alb *= 1. - .3 * edge(flat2.x * 5., .025); } alb *= 1. - .35 * smoothstep(.03, .0, abs(P.y - 1.0)); }
    else if (c == 34) emit = alb * vTint.a * 2.2;
    else if (c == 30) {  // the sea
        vec2 q = P.xz; float t = uTime, dist = length(P - uEye), k = exp(-dist * .012); vec3 n = vec3(0, 1, 0);
        for (int i = 0; i < 4; i++) { float a = float(i) * 1.9 + .6, f = .55 * pow(1.9, float(i)); vec2 d = vec2(cos(a), sin(a)); float h = dot(q, d) * f + t * (.8 + .35 * float(i)) + noise(q * f * .4) * 3.; n.xz += d * cos(h) * .085 * mix(.45, 1., k) / (1. + dist * .004 * f); }
        n.xz += (vec2(noise(q * 3. + t * .7), noise(q * 3. - t * .6 + 7.)) - .5) * .22 * k; N = normalize(n);
        vec3 V = normalize(uEye - P), R = reflect(-V, N); R.y = abs(R.y); float f = .03 + .97 * pow(1. - max(dot(N, V), 0.), 5.);
        vec3 deep = mix(vec3(.012, .085, .115), vec3(.03, .24, .26), exp(-max(-15.7 - P.z, 0.) * .05)) * (.15 + dot(uSkyLow, vec3(.75)));
        vec3 col = mix(deep, sky(R, false), f * .85) + uSunCol * pow(max(dot(R, uSunDir), 0.), 260.) * 1.6 * step(0., uSunDir.y);
        float foam = smoothstep(.55, .8, noise(q * 1.6 + t * .25) + exp((P.z + 15.7) * 1.3) * .55); col = mix(col, vec3(.85) * uSkyLow, foam * .5 * exp((P.z + 15.7) * .5));
        for (int i = 0; i < 12; i++) if (uLamps[i].w > 0.) { vec3 L = uLamps[i].xyz - P; float d = length(L); col += vec3(1., .72, .42) * uNight * uLamps[i].w * pow(max(dot(R, L / d), 0.), 60.) * .5; }
        oCol = vec4(fogged(col, P), 1); return;
    }
    vec3 col = shade(P, N, alb, rough, metal, ao);
    col += alb * vMat.z * 1.6 * step(float(c), 9.) + (c == 255 ? alb * vMat.z * 1.6 : vec3(0)) + emit + alb * vGlow;
    if (uAlpha < 1.) {  // glass and placement ghosts
        if (vTint.a < 0.) { float s = .5 + .5 * step(.5, fract((P.x + P.y + P.z) * 5. - uTime * .7)); oCol = vec4(vTint.rgb * (.55 + .45 * max(N.y, .3)) * (.8 + .4 * s), .62); return; }
        vec3 V = normalize(uEye - P), R = reflect(-V, N); float f = .04 + .7 * pow(1. - abs(dot(N, V)), 4.);
        vec3 r = sky(vec3(R.x, abs(R.y), R.z), false) * (insideShop(uEye) > .5 ? .35 : 1.);
        oCol = vec4(fogged(r + vCol.rgb * .04, P), clamp(uAlpha + f, 0., .85)); return;
    }
    oCol = vec4(fogged(col, P), 1);
}
