layout(location = 0) in vec2 aPos; layout(location = 1) in vec2 aUv; layout(location = 2) in vec4 aCol; layout(location = 3) in vec4 aBox; layout(location = 4) in vec4 aClip; layout(location = 5) in vec4 aMode;
uniform vec2 uSize; out vec2 vPos, vUv; out vec4 vCol; flat out vec4 vBox, vClip, vMode;
void main() { vPos = aPos; vUv = aUv; vCol = aCol; vBox = aBox; vClip = aClip; vMode = aMode; gl_Position = vec4(aPos / uSize * vec2(2, -2) + vec2(-1, 1), 0, 1); }
