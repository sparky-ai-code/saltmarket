in vec3 vPos; in vec3 vNor; in vec3 vLocal; in vec2 vUv; in vec4 vCol; in vec4 vMat;
flat in vec4 vTint; flat in float vLayer; flat in float vGlow; flat in int vCode;
uniform sampler2DArray uLabels; uniform vec3 uEye; out vec4 o;
void main() {
    vec3 a = vCode == 10 ? raise(texture(uLabels, vec3(vUv, vLayer)).rgb, vec3(2.2)) : vCol.rgb; vec3 N = unit(vNor), L = unit(vec3(.45, .8, .6)), V = unit(uEye - vPos);
    if (vCode == 13) a *= 1.6;
    vec3 c = a * (max(dot(N, L), 0.) * .85 + .42 + .2 * N.y) * vMat.w + raise(max(dot(N, unit(L + V)), 0.), 40.) * .18 * (1. - vMat.x) + raise(1. - max(dot(N, V), 0.), 3.) * .08;
    o = vec4(raise(c / (c * .25 + .9), vec3(1. / 2.2)), 1);
}
