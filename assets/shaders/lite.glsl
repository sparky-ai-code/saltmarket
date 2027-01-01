// Shared by every shader of the phone renderer: one block of values, set once a frame.
layout(std140) uniform Frame {
    highp mat4 uVP;
    highp mat4 uInvVP;
    highp vec4 uEye;      // xyz, time
    highp vec4 uSunDir;   // xyz, night
    highp vec4 uSunCol;   // rgb, shop light
    highp vec4 uSkyTop;   // rgb, exposure
    highp vec4 uSkyLow;   // rgb, where the fog has closed, in metres
    highp vec4 uFog;      // rgb, number of lamps that shine
    highp vec4 uShop;     // width, depth, height, how solid its glass looks from far off
    highp vec4 uBeam;
    highp vec4 uBeamDir;
    highp vec4 uLamps[8]; // xyz, brightness
};
// Film tone curve, contrast and gamma in one fraction, fitted to the PC picture's.
mediump vec3 tone(mediump vec3 c) {
    c = min(c * uSkyTop.w, vec3(12.));
    c = (c * (1.61 * c + .977)) / (c * (1.60 * c + 1.083) + .250);
    c = min(c, vec3(1.));
    return c * mix(vec3(.965, 1., 1.045), vec3(1.03, 1., .955), c.g);
}
highp float fogAt(highp float d) {
    highp float x = d * .0052;
    highp float e = uSkyLow.w;
    return max((1. - exp(-x * sqrt(x))) * .9, smoothstep(e * .55, e * .95, d));
}
mediump vec3 skyAt(mediump vec3 d) { return mix(uSkyLow.rgb, uSkyTop.rgb, 1. - exp(-max(d.y, 0.) * 3.2)); }
