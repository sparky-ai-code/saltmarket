precision mediump float;
in highp vec3 vTex;
in mediump vec3 vLit;
in mediump vec4 vAdd;
uniform mediump sampler2DArray uArt;
out vec4 o;
void main() {
    vec3 t = texture(uArt, vTex).rgb;
    t *= t * (.8 + .2 * t);
    o = vec4(tone(mix(t * vLit + vAdd.rgb, uFog.rgb, vAdd.a)), 1.);
}
