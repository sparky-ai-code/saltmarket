in vec2 vPos, vUv; in vec4 vCol; flat in vec4 vBox, vClip, vMode; uniform sampler2D uFont; uniform sampler2DArray uThumbs; out vec4 o;
float box(vec2 p, vec2 h, float r) { vec2 q = abs(p) - h + r; return length(max(q, 0.)) + min(max(q.x, q.y), 0.) - r; }
void main() {
    if (vPos.x < vClip.x || vPos.y < vClip.y || vPos.x > vClip.z || vPos.y > vClip.w) discard;
    float a = vCol.a;
    if (vMode.x < .5) { float d = box(vPos - vBox.xy, vBox.zw, vMode.y), s = max(vMode.z, .75); if (vMode.w > 0.) d = abs(d + vMode.w * .5) - vMode.w * .5; a *= 1. - smoothstep(-s, s * (vMode.z > 1. ? 1. : .35), d); o = vec4(vCol.rgb, a); }
    else if (vMode.x < 1.5) { float d = texture(uFont, vUv).r, w = fwidth(d) * .8; o = vec4(vCol.rgb, a * smoothstep(.5 - w, .5 + w, d)); }
    else { vec4 t = texture(uThumbs, vec3(vUv, vMode.y)); o = vec4(t.rgb * vCol.rgb, t.a * a); }
}
