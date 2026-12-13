(
    abs(u_proj[2][3]) < 0.5
        ? vec3(1.0e4)
        : transpose(mat3(u_view)) * vec3(
            gl_Position.xy / vec2(u_proj[0][0], u_proj[1][1]),
            gl_Position.w / u_proj[2][3]
        )
)
