export const SCENE_VS = `#version 300 es
layout(location=0) in vec3 aPosition;
layout(location=1) in vec3 aNormal;
layout(location=2) in vec3 aColor;
layout(location=3) in vec2 aUV;

uniform mat4 uModel;
uniform mat4 uViewProj;
uniform float uSnap;
uniform vec2 uSnapRes;

out vec3 vNormal;
out vec3 vColor;
out vec2 vUV;
out vec3 vWorldPos;

void main() {
  vec4 world = uModel * vec4(aPosition, 1.0);
  vWorldPos = world.xyz;
  vNormal = mat3(uModel) * aNormal;
  vColor = aColor;
  vUV = aUV;
  vec4 clip = uViewProj * world;
  if (uSnap > 0.5 && clip.w > 0.0) {
    vec2 ndc = clip.xy / clip.w;
    ndc = floor(ndc * uSnapRes + 0.5) / uSnapRes;
    clip.xy = ndc * clip.w;
  }
  gl_Position = clip;
}
`;

export const SCENE_FS = `#version 300 es
precision mediump float;

in vec3 vNormal;
in vec3 vColor;
in vec2 vUV;
in vec3 vWorldPos;

uniform vec3 uLightDir;
uniform vec3 uAmbient;
uniform vec3 uTint;
uniform sampler2D uTex;
uniform float uUseTex;
uniform float uFogNear;
uniform float uFogFar;
uniform vec3 uFogColor;
uniform vec3 uCamPos;
uniform float uDither;

out vec4 outColor;

float bayer(vec2 p) {
  int x = int(mod(p.x, 4.0));
  int y = int(mod(p.y, 4.0));
  int i = x + y * 4;
  int m[16];
  m[0]=0; m[1]=8; m[2]=2; m[3]=10;
  m[4]=12; m[5]=4; m[6]=14; m[7]=6;
  m[8]=3; m[9]=11; m[10]=1; m[11]=9;
  m[12]=15; m[13]=7; m[14]=13; m[15]=5;
  return float(m[i]) / 16.0;
}

void main() {
  vec3 n = normalize(vNormal);
  float ndl = max(dot(n, normalize(uLightDir)), 0.0);
  float wrap = 0.28 + 0.72 * ndl;
  vec3 albedo = vColor * uTint;
  if (uUseTex > 0.5) {
    albedo *= texture(uTex, vUV).rgb;
  }
  vec3 col = albedo * (uAmbient + vec3(wrap));
  float dist = length(vWorldPos - uCamPos);
  float fog = clamp((dist - uFogNear) / max(0.001, uFogFar - uFogNear), 0.0, 1.0);
  col = mix(col, uFogColor, fog * 0.85);
  if (uDither > 0.5) {
    float d = (bayer(gl_FragCoord.xy) - 0.5) / 32.0;
    col += d;
  }
  col = floor(col * 31.0 + 0.5) / 31.0;
  outColor = vec4(col, 1.0);
}
`;

export const BLIT_VS = `#version 300 es
layout(location=0) in vec2 aPos;
out vec2 vUV;
void main() {
  vUV = aPos * 0.5 + 0.5;
  gl_Position = vec4(aPos, 0.0, 1.0);
}
`;

export const BLIT_FS = `#version 300 es
precision mediump float;
in vec2 vUV;
uniform sampler2D uTex;
out vec4 outColor;
void main() {
  outColor = texture(uTex, vUV);
}
`;
