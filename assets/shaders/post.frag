in vec2 uv; uniform sampler2D uTex, uAo, uBloom, uMask; uniform float uExposure, uFade, uSat; uniform vec2 uPx; out vec4 o;
vec3 tone(vec3 x) { x *= .72; return clamp((x * (2.51 * x + .03)) / (x * (2.43 * x + .59) + .14), 0., 1.); }
vec3 at(vec2 t) { return tame(texture(uTex, t).rgb); }
float lum(vec3 c) { return dot(c, vec3(.3, .59, .11)); }
void main() {
    vec3 c = at(uv) * mix(1., texture(uAo, uv).r, .85) + tame(texture(uBloom, uv).rgb) * .16;
    c = tone(c * uExposure); c = raise(c, vec3(1. / 2.2));
    float g = lum(c); c = mix(vec3(g), c, uSat); c = mix(c, c * c * (3. - 2. * c), .22);
    c = mix(c * vec3(.96, 1., 1.05), c * vec3(1.035, 1.0, .95), ramp(.1, .8, g));
    float m = texture(uMask, uv).r, e = 0.; for (int i = 0; i < 12; i++) { float a = float(i) * .5236; e = max(e, texture(uMask, uv + vec2(cos(a), sin(a)) * uPx * 2.6).r); }
    c = mix(c, vec3(1., .80, .36), max(e - m, 0.)); c += m * vec3(.05, .035, .0);
    vec2 v = uv - .5; c *= 1. - dot(v, v) * .30;
    c += (fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453) - .5) / 255.;
    o = vec4(c * uFade, 1);
}
