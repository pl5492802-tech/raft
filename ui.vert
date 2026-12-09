#version 450
// Menu overlay: positions already in clip space (x and y from -1 to 1, y up).
layout(location = 0) in vec3 a_position;
layout(location = 1) in vec4 a_color;
layout(location = 2) in vec2 a_uv;
layout(location = 0) out vec4 v_color;
layout(location = 1) out vec2 v_uv;
void main()
{
    gl_Position = vec4(a_position, 1.0);
    v_color = a_color;
    v_uv = a_uv;
}
