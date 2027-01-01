// Puts the finished picture on the screen, stretched to fit.
precision mediump float;
in highp vec2 uv;
uniform mediump sampler2D uPicture;
uniform highp vec4 uPart;  // the part of the texture that was drawn, and its last whole pixel
uniform vec2 uLook;        // fade, colour strength
out vec4 o;
void main() {
    vec3 c = texture(uPicture, min(uv * uPart.xy, uPart.zw)).rgb;
    vec2 v = uv - .5;
    c = mix(vec3(dot(c, vec3(.3, .59, .11))), c, uLook.y) * (uLook.x * (1. - dot(v, v) * .30));
    o = vec4(c, 1.);
}
