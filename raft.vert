#version 450
layout(location = 0) in vec3 a_position;
layout(location = 1) in vec4 a_color;
layout(location = 2) in vec2 a_uv;
layout(location = 0) out vec4 v_color;
layout(location = 1) out vec2 v_uv;
layout(location = 2) out vec3 v_normal;
layout(push_constant) uniform Push { mat4 mvp; float time; } pc;
float stormLevel(float t)
{
    float cycle = 0.5 + 0.5 * sin(t * 0.055 - 1.1);
    return cycle * cycle;
}
float waveHeight(vec2 xz)
{
    float storm = stormLevel(pc.time);
    float swell = 1.0 + storm * 2.15;
    float speed = 1.0 + storm * 1.35;
    float ax = xz.x * 0.55 + pc.time * 1.15 * speed;
    float az = xz.y * 0.42 - pc.time * 0.82 * speed;
    float ad = (xz.x + xz.y) * 0.30 + pc.time * 0.63 * speed;
    float ae = xz.x * 1.13 - xz.y * 0.74 + pc.time * 1.82 * speed;
    return swell * (sin(ax) * 0.080 + cos(az) * 0.070 + sin(ad) * 0.035)
           + storm * 0.115 * sin(ae);
}

void main()
{
    vec3 p = a_position;
    vec3 n = vec3(0.0, 1.0, 0.0);
    if (a_color.a < 0.5) {
        float storm = stormLevel(pc.time);
        float swell = 1.0 + storm * 2.15;
        float speed = 1.0 + storm * 1.35;
        float ax = p.x * 0.55 + pc.time * 1.15 * speed;
        float az = p.z * 0.42 - pc.time * 0.82 * speed;
        float ad = (p.x + p.z) * 0.30 + pc.time * 0.63 * speed;
        float ae = p.x * 1.13 - p.z * 0.74 + pc.time * 1.82 * speed;
        p.y += waveHeight(p.xz);
        float dx = swell * (cos(ax) * 0.044 + cos(ad) * 0.0105)
                   + storm * 0.12995 * cos(ae);
        float dz = swell * (-sin(az) * 0.0294 + cos(ad) * 0.0105)
                   - storm * 0.0851 * cos(ae);
        n = normalize(vec3(-dx, 1.0, -dz));
    } else if (a_color.a > 1.5 && a_color.a < 2.5) {
        p.x += sin(pc.time * 0.32) * 4.4;
        /* Shark swims below the exact same animated water surface. */
        p.y = -0.28 + waveHeight(p.xz) - 0.42 + a_position.y * 0.18;
    }
    gl_Position = pc.mvp * vec4(p, 1.0);
    v_color = a_color;
    v_uv = a_uv;
    v_normal = n;
}
