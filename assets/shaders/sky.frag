in vec2 uv; uniform mat4 uInvVP; out vec4 o;
void main() { vec4 p = uInvVP * vec4(uv * 2. - 1., 1., 1.); vec3 d = unit(p.xyz / p.w - uEye); vec3 c = sky(d, true); o = vec4(tame(mix(c, uFog, ramp(.10, -.01, d.y) * (uView > 0. ? 1. : .75))), 1); }
