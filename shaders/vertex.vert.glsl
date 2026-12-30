#version 450

vec3 colors[3] = vec3[](
    vec3(1.0, 0.0, 0.0),
    vec3(0.0, 1.0, 0.0),
    vec3(0.0, 0.0, 1.0)
);

layout(location = 0) in vec3 vertex_pos;
layout(location = 0) out vec3 fragColor;

void main() {
    //gl_Position = vec4(positions[gl_VertexIndex], 0.0, 1.0);
    gl_Position = vec4(vertex_pos, 1.0);
    fragColor = colors[gl_VertexIndex];
}
