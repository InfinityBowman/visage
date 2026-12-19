$input v_coordinates

#include <shader_include.sh>

SAMPLER2D(s_values, 2);

uniform vec4 u_tint[2];

void main() {
  vec2 uv = v_coordinates * 0.5 + vec2(0.5, 0.5);
  vec4 texel = texture2D(s_values, uv);
  gl_FragColor = vec4(texel.r * u_tint[1].r, u_tint[0].g, texel.b, 1.0);
}
