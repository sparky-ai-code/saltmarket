precision mediump float;
in highp vec2 vUv;
in mediump vec4 vCol;
in mediump float vGlow;
uniform mediump sampler2D uFont;
out vec4 o;
void main() {
    float d = texture(uFont, vUv).r, w = max(fwidth(d) * .75, .01), a = smoothstep(.5 - w, .5 + w, d);
    if (vGlow > 0.) a = max(a, smoothstep(.12, .5, d) * .25);
    o = vec4(vCol.rgb, a * vCol.a);
}
