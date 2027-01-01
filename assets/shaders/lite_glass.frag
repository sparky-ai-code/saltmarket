precision mediump float;
in highp vec3 vPos;
in mediump vec3 vNor;
flat in mediump vec4 vTint;
flat in mediump float vKind;
out vec4 o;
void main() {
    highp vec3 to = uEye.xyz - vPos;
    highp float dist = length(to);
    vec3 V = to / dist, N = normalize(vNor);
    if (vTint.a < 0.) {  // where furniture would stand: moving stripes
        highp float s = fract((vPos.x + vPos.y + vPos.z) * 5. - uEye.w * .7);
        o = vec4(sqrt(vTint.rgb * (.55 + .45 * max(N.y, .3)) * (s > .5 ? 1.2 : .8)), .62);
        return;
    }
    vec3 R = reflect(-V, N);
    float g = 1. - abs(dot(N, V)), g2 = g * g;
    float a = .14 + .7 * g2 * g2;
    vec3 c = skyAt(vec3(R.x, abs(R.y), R.z)) * (uEye.z > 0. ? .35 : 1.);
    if (vKind > 1.5) {  // the shop front: from far off its glass hides the inside, which is not drawn there
        c = mix(c, c * .35 + vec3(.34, .29, .22) * uSunCol.w, uShop.w * .85);
        a = mix(a, 1., uShop.w);
    }
    o = vec4(tone(mix(c, uFog.rgb, fogAt(dist))), a);
}
