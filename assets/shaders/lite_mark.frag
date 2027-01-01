precision mediump float;
in highp vec3 vPos;
in mediump vec3 vNor;
out vec4 o;
void main() {
    // what you are pointing at glows, most at its edges
    vec3 V = normalize(uEye.xyz - vPos);
    float g = 1. - abs(dot(normalize(vNor), V));
    o = vec4(1., .80, .36, .20 + .55 * g * g);
}
