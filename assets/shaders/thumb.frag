in vec3 vPos; in vec3 vNor; in vec3 vLocal; in vec2 vUv; in vec4 vCol; in vec4 vMat;
flat in vec4 vTint; flat in float vLayer; flat in float vGlow; flat in int vCode;
uniform sampler2DArray uLabels; uniform vec3 uEye; out vec4 o;
void main() {
    vec3 a = vCode == 10 ? pow(texture(uLabels, vec3(vUv, vLayer)).rgb, vec3(2.2)) : vCol.rgb; vec3 N = normalize(vNor), L = normalize(vec3(.45, .8, .6)), V = normalize(uEye - vPos);
    if (vCode == 13) a *= 1.6;
    vec3 c = a * (max(dot(N, L), 0.) * .85 + .42 + .2 * N.y) * vMat.w + pow(max(dot(N, normalize(L + V)), 0.), 40.) * .18 * (1. - vMat.x) + pow(1. - max(dot(N, V), 0.), 3.) * .08;
    o = vec4(pow(c / (c * .25 + .9), vec3(1. / 2.2)), 1);
}
