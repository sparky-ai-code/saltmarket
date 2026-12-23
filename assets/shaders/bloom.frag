in vec2 uv; uniform sampler2D uTex; uniform vec2 uPx; uniform float uMode; out vec4 o;
vec3 s(float x, float y) { return tame(texture(uTex, uv + vec2(x, y) * uPx).rgb); }
void main() {
    if (uMode < 1.5) { vec3 c = (s(-1., -1.) + s(1., -1.) + s(-1., 1.) + s(1., 1.)) * .25; if (uMode < .5) { c = min(c, vec3(12.)); float l = max(c.r, max(c.g, c.b)); c *= max(l - 1.05, 0.) / max(l, 1e-4); } o = vec4(c, 1); }
    else o = vec4((s(-1., -1.) + s(1., -1.) + s(-1., 1.) + s(1., 1.) + 2. * (s(-1., 0.) + s(1., 0.) + s(0., -1.) + s(0., 1.)) + 4. * s(0., 0.)) / 16., 1);
}
