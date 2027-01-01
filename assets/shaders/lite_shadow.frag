precision mediump float;
in highp vec3 vPos;
in highp vec2 vUv;
flat in mediump vec4 vTint;
out vec4 o;
void main() {
    vec2 q = vUv * 2. - 1.;
    q = min((1. - q * q) * 2., vec2(1.));
    o = vec4(0., 0., 0., vTint.a * q.x * q.y * (1. - fogAt(length(uEye.xyz - vPos))));
}
