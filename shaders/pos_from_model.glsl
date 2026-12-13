(
    length(vec3(u_viewProj[0][3], u_viewProj[1][3], u_viewProj[2][3])) < 1.0e-4 ? vec3(1.0e4)
        : (u_model[0] * vec4(a_position, 1.0)).xyz + inverse(transpose(mat3(vec3(
                    u_viewProj[0][0],
                    u_viewProj[1][0],
                    u_viewProj[2][0]
                    ),vec3(
                    u_viewProj[0][1],
                    u_viewProj[1][1],
                    u_viewProj[2][1]
                    ),vec3(
                    u_viewProj[0][3],
                    u_viewProj[1][3],
                    u_viewProj[2][3]
                    )
                )
            )
        ) * vec3(
            u_viewProj[3][0],
            u_viewProj[3][1],
            u_viewProj[3][3]
            )
)
