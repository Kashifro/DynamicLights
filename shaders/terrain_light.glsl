in highp vec3 dl_vpos;

highp vec2 dl_dynUV(highp vec2 uv) {
    highp vec3 n = cross(dFdx(dl_vpos), dFdy(dl_vpos));
    if (dot(n, n) > 0.0) dl_n = normalize(dot(n, dl_vpos) > 0.0 ? -n : n);
    highp float lv = dl_dynLevel(dl_vpos);
    if (lv <= 0.0) return uv;
    return vec2(max(uv.x, lv * 0.06666667), uv.y);
}

