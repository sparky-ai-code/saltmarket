precision mediump float;
in highp vec3 vPos;
uniform mediump sampler2DArray uArt;
out vec4 o;
void main() {
    highp vec2 q = vPos.xz;
    highp float t = uEye.w;
    highp vec3 to = uEye.xyz - vPos;
    highp float dist = length(to);
    highp vec3 V = to / dist;
    // two drifting sheets of ripples tilt the surface
    vec3 a = texture(uArt, vec3(q * .060 + t * vec2(.010, .007), 51.)).rgb, b = texture(uArt, vec3(q.yx * .017 - t * vec2(.004, .006), 51.)).rgb;
    float far = exp(-dist * .012);
    vec2 tilt = ((a.rg - .48) * .8 + (b.gb - .48) * .7) * mix(.25, .9, far);
    highp vec3 N = normalize(vec3(tilt.x, 1., tilt.y));
    highp vec3 R = reflect(-V, N);
    R.y = abs(R.y);
    float f = 1. - max(dot(N, V), 0.), f2 = f * f;
    f = .03 + .97 * f2 * f2 * f;
    float shore = max(-15.7 - vPos.z, 0.);
    vec3 deep = mix(vec3(.012, .085, .115), vec3(.03, .24, .26), exp(-shore * .05)) * (.15 + .75 * dot(uSkyLow.rgb, vec3(1.)));
    highp float glint = max(dot(R, uSunDir.xyz), 0.);
    vec3 c = mix(deep, skyAt(R), f * .85) + uSunCol.rgb * (pow(glint, 180.) * 1.4);
    c = mix(c, .85 * uSkyLow.rgb, smoothstep(.50, .75, a.b + exp(-shore * 1.3) * .4) * .45 * exp(-shore * .25));
    o = vec4(tone(mix(c, uFog.rgb, fogAt(dist))), 1.);
}
