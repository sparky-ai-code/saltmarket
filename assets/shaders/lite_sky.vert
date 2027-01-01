out highp vec3 vDir;
void main() {
    vec2 uv = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    gl_Position = vec4(uv * 2. - 1., 1., 1.);
    highp vec4 p = uInvVP * vec4(uv * 2. - 1., 1., 1.);
    vDir = p.xyz / p.w - uEye.xyz;
}
