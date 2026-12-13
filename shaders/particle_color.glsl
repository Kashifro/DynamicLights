// this is improvising the supposed light on particles
highp vec4 dl_particleLight(highp vec4 color, highp float level) {
    highp float peak = max(max(color.r, color.g), color.b);
    if (peak <= 1.0e-4 || level <= 0.0) return color;

    highp float lift = min(level * 0.025, max(1.0 - peak, 0.0));
    color.rgb += (color.rgb / peak) * lift * vec3(1.0, 0.72, 0.42);
    return color;
}
