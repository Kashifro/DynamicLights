    highp vec3 dl_tlc = TileLightColor.xyz;
    dl_tlc = max(dl_tlc, dl_heldCol(dl_dynLevel(@POS@)));
    @STMT@
