in vec2 vUv; in vec4 vCol; in float vGlow; in vec3 vPos; uniform sampler2D uFont; out vec4 o;
void main() {
    float d = texture(uFont, vUv).r, w = fwidth(d) * .75, a = smoothstep(.5 - w, .5 + w, d) * vCol.a;
    if (vGlow > 0.) a = max(a, smoothstep(.12, .5, d) * .25 * vCol.a);
    if (a < .01) discard;
    vec3 c = pow(vCol.rgb, vec3(2.2)); float in_ = insideShop(vPos + vec3(0, 0, .1));
    vec3 light = mix(uSkyLow * .9 + uSunCol * .5, vec3(1., .9, .75) * uShopLight * .85 + .06, in_);
    o = vec4(fogged(c * light + c * vGlow, vPos), a);
}
