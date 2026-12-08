#version 450
layout(location = 0) in vec4 v_color;
layout(location = 1) in vec2 v_uv;
layout(location = 2) in vec3 v_normal;
layout(location = 0) out vec4 o_color;
void main()
{
    float kind = v_color.a;
    if (kind < 0.5) {
        vec3 n = normalize(v_normal);
        float light = max(dot(n, normalize(vec3(-0.34, 0.84, -0.42))), 0.0);
        float bands = 0.5 + 0.5 * sin(v_uv.x * 1.45 + v_uv.y * 1.9 + sin(v_uv.x * 0.31) * 2.0);
        float caustic = pow(max(0.0, sin(v_uv.x * 2.1 + v_uv.y * 1.7) * cos(v_uv.y * 2.8 - v_uv.x * 0.6)), 7.0);
        float fresnel = pow(1.0 - clamp(n.y, 0.0, 1.0), 3.0);
        float sparkle = pow(max(dot(n, normalize(vec3(-0.34, 0.84, -0.42))), 0.0), 42.0);
        vec3 deep = vec3(0.008, 0.105, 0.19);
        vec3 bright = vec3(0.025, 0.34, 0.43);
        vec3 water = mix(deep, bright, 0.28 + bands * 0.25 + caustic * 0.16);
        water *= 0.72 + light * 0.36;
        water += vec3(0.26, 0.48, 0.57) * fresnel * 0.22;
        water += vec3(0.72, 0.88, 0.96) * sparkle * 0.72;
        o_color = vec4(water, 1.0);
    } else if (kind < 1.5) {
        float grain = 0.90 + 0.055 * sin(v_uv.y * 78.0 + sin(v_uv.x * 13.0) * 2.3)
                            + 0.035 * sin(v_uv.y * 29.0 + v_uv.x * 5.0);
        float sun = max(dot(normalize(v_normal), normalize(vec3(-0.34, 0.84, -0.42))), 0.0);
        vec3 wood = v_color.rgb * grain * (0.72 + sun * 0.36);
        o_color = vec4(wood, 1.0);
    } else if (kind < 2.5) {
        float shade = 0.72 + max(dot(normalize(v_normal), normalize(vec3(-0.34, 0.84, -0.42))), 0.0) * 0.34;
        o_color = vec4(v_color.rgb * shade, 1.0);
    } else {
        o_color = vec4(v_color.rgb, 1.0);
    }
}
