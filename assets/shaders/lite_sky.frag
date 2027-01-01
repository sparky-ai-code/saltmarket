precision mediump float;
in highp vec3 vDir;
uniform mediump sampler2DArray uArt;
out vec4 o;
void main() {
    highp vec3 d = normalize(vDir);
    vec3 c = skyAt(d);
    highp float s = max(dot(d, uSunDir.xyz), 0.);
    float s2 = s * s, s8 = s2 * s2 * s2 * s2;
    highp float disc = smoothstep(.9991, .9997, s);
    c += uSunCol.rgb * (.05 * s8 + .16 * s8 * s8 * s8 * s8 * s8 * s8 * s8 + 5. * disc);
    if (d.y > .0) {
        highp vec2 q = d.xz / (d.y + .12);
        highp float t = uEye.w;
        float n = texture(uArt, vec3(q * .11 + t * .0007, 51.)).r * .75 + texture(uArt, vec3(q * .33 - t * .0005, 51.)).g * .28;
        float k = smoothstep(.49, .72, n) * smoothstep(.015, .16, d.y);
        c = mix(c, mix(uSkyLow.rgb * 1.05, uSunCol.rgb * .30 + uSkyTop.rgb * .5, .55), k * .85);
        if (uSunDir.w > .05) {
            highp vec2 sp = d.xz / (d.y + .3) * 110.;
            highp vec2 g = floor(sp);
            highp float h = fract(sin(dot(g, vec2(12.9898, 78.233))) * 43758.5453);
            c += vec3(.7, .8, 1.) * (step(.994, h) * (1. - smoothstep(.05, .24, length(fract(sp) - .5))) * uSunDir.w * (1. - k) * .8);
        }
    }
    o = vec4(tone(mix(uFog.rgb, c, smoothstep(-.005, .10, d.y))), 1.);
}
