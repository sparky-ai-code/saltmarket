layout(location = 0) in vec3 aPos; layout(location = 1) in vec2 aUv; layout(location = 2) in vec4 aCol; layout(location = 3) in float aGlow;
uniform mat4 uVP; out vec2 vUv; out vec4 vCol; out float vGlow; out vec3 vPos;
void main() { vUv = aUv; vCol = aCol; vGlow = aGlow; vPos = aPos; gl_Position = uVP * vec4(aPos, 1); }
