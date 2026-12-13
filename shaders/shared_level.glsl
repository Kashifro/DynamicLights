uniform highp vec4 dl_Lights[16];
uniform highp vec4 dl_Params;

highp vec3 dl_n = vec3(0.0);

highp float dl_dynLevel(highp vec3 p) {
    highp float best = 0.0;
    int count = int(dl_Params.y);
    for (int i = 0; i < count; i++) {
        highp vec4 L = dl_Lights[i];
        highp vec3 delta = p - L.xyz;
        highp float dist2 = dot(delta, delta);
        highp float reach = L.w / dl_Params.x;
        if (dist2 >= reach * reach) continue;
        highp float d = L.w - sqrt(dist2) * dl_Params.x;
        if (dl_n != vec3(0.0))
            d *= 0.5 + 0.5 * max(dot(dl_n, -delta) / max(sqrt(dist2), 1.0e-4), 0.0);
        if (d > best) best = d;
    }
    return best;
}

