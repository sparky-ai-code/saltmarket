in vec2 uv; uniform sampler2D uDepth; uniform mat4 uProj, uInvProj; out float o;
vec3 at(vec2 t) { vec4 p = uInvProj * vec4(vec3(t, texture(uDepth, t).r) * 2. - 1., 1.); return p.xyz / p.w; }
float hash(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }
void main() {
    if (texture(uDepth, uv).r >= 1.) { o = 1.; return; }
    vec2 px = 1. / vec2(textureSize(uDepth, 0)); vec3 p = at(uv);
    vec3 l = p - at(uv - vec2(px.x, 0)), r = at(uv + vec2(px.x, 0)) - p, b = p - at(uv - vec2(0, px.y)), t = at(uv + vec2(0, px.y)) - p;
    vec3 n = normalize(cross(abs(l.z) < abs(r.z) ? l : r, abs(b.z) < abs(t.z) ? b : t));
    float a = hash(floor(gl_FragCoord.xy)) * 6.283, occ = 0., R = .42; float sr = R * uProj[1][1] * .5 / -p.z; sr = clamp(sr, .004, .16); float asp = uProj[1][1] / uProj[0][0];
    for (int i = 0; i < 12; i++) {
        float f = (float(i) + .5) / 12., k = a + float(i) * 2.4; vec3 q = at(uv + vec2(cos(k) / asp, sin(k)) * f * sr) - p; float d = length(q);
        occ += max(dot(n, q / (d + 1e-4)) - .10, 0.) * smoothstep(R * 1.6, R * .4, d);
    }
    o = clamp(1. - occ / 12. * 2.1, 0., 1.);
}
