#version 450
// u >= 0: image times colour. u < 0: flat colour (used by the dimming quad and the selection arrows).
layout(location = 0) in vec4 v_color;
layout(location = 1) in vec2 v_uv;
layout(location = 0) out vec4 o_color;
layout(set = 0, binding = 0) uniform sampler2D u_texture;
void main()
{
    vec4 t = texture(u_texture, max(v_uv, vec2(0.0)));
    float img = step(0.0, v_uv.x);
    o_color = mix(v_color, t * v_color, img);
}
