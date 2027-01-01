layout(location = 0) in highp vec3 aPos;
layout(location = 1) in vec2 aUv;
layout(location = 2) in vec4 aCol;
layout(location = 3) in float aGlow;
out highp vec2 vUv;
out mediump vec4 vCol;
out mediump float vGlow;
void main() {
    gl_Position = uVP * vec4(aPos, 1.);
    float inside = step(-.02, aPos.z) * step(0., aPos.x) * step(aPos.x, uShop.x);
    vec3 light = mix(uSkyLow.rgb * .9 + uSunCol.rgb * .5, vec3(1., .9, .75) * uSunCol.w * .85 + .06, inside);
    vUv = aUv;
    vGlow = aGlow;
    vCol = vec4(tone(mix(raise(aCol.rgb, vec3(2.2)) * (light + aGlow), uFog.rgb, fogAt(length(uEye.xyz - aPos)))), aCol.a);
}
