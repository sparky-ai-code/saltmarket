in vec2 uv; uniform sampler2D uTex, uDepth; uniform vec2 uDir; uniform vec2 uNF; out float o;
float lz(vec2 t) { float d = texture(uDepth, t).r * 2. - 1.; return 2. * uNF.x * uNF.y / (uNF.y + uNF.x - d * (uNF.y - uNF.x)); }
void main() { float z = lz(uv), s = 0., w = 0.; for (int i = -3; i <= 3; i++) { vec2 t = uv + uDir * float(i); float k = exp(-float(i * i) * .12) * max(0., 1. - abs(lz(t) - z) * 6. / max(1., z * .4)); s += texture(uTex, t).r * k; w += k; } o = s / max(w, 1e-4); }
