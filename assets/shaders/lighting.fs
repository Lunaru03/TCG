#version 330

in vec3 fragPosition;
in vec2 fragTexCoord;
in vec4 fragColor;
in vec3 fragNormal;

uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform vec3 viewPos;

// Luz 1: ambiental y direccional global
uniform vec3 ambientColor;
uniform vec3 dirLightDir;
uniform vec3 dirLightColor;

// Luz 2: spotlight sobre la zona del villano
uniform vec3 spotPos;
uniform vec3 spotDir;
uniform vec3 spotColor;
uniform float spotCutOff;
uniform float spotOuterCutOff;

// Propiedades del material actual
uniform float matSpecular;
uniform float matShininess;
uniform float bumpStrength;

out vec4 finalColor;

void main()
{
    vec4 texel = texture(texture0, fragTexCoord);
    vec4 base = texel * colDiffuse * fragColor;
    vec3 N = normalize(fragNormal);

        // Bump mapping desde el brillo de la textura (zonas oscuras = grietas hundidas)
    if (bumpStrength > 0.001)
    {
        float h = dot(texel.rgb, vec3(0.299, 0.587, 0.114));
        vec3 dPosX = dFdx(fragPosition);
        vec3 dPosY = dFdy(fragPosition);
        float dHx = dFdx(h);
        float dHy = dFdy(h);

        vec3 r1 = cross(dPosY, N);
        vec3 r2 = cross(N, dPosX);
        float det = dot(dPosX, r1);

        if (abs(det) > 0.00001)
        {
            vec3 surfGrad = sign(det) * (dHx * r1 + dHy * r2);
            N = normalize(abs(det) * N - bumpStrength * surfGrad);
        }
    }

    vec3 V = normalize(viewPos - fragPosition);

    // 1. Luz direccional global
    vec3 L_dir = normalize(-dirLightDir);
    float diff_dir = max(dot(N, L_dir), 0.0);
    vec3 H_dir = normalize(L_dir + V);
    float spec_dir = (diff_dir > 0.0) ? pow(max(dot(N, H_dir), 0.0), matShininess) * matSpecular : 0.0;

    // 2. Spotlight con borde suave y atenuacion
    vec3 L_spot = normalize(spotPos - fragPosition);
    float theta = dot(L_spot, normalize(-spotDir));
    float epsilon = max(spotCutOff - spotOuterCutOff, 0.0001);
    float intensidad = clamp((theta - spotOuterCutOff) / epsilon, 0.0, 1.0);

    float dist = length(spotPos - fragPosition);
    float atenuacion = 1.0 / (1.0 + 0.015 * dist + 0.004 * dist * dist);

    float diff_spot = max(dot(N, L_spot), 0.0);
    vec3 H_spot = normalize(L_spot + V);
    float spec_spot = (diff_spot > 0.0) ? pow(max(dot(N, H_spot), 0.0), matShininess) * matSpecular : 0.0;

    vec3 difusa = ambientColor + (diff_dir * dirLightColor) + (diff_spot * spotColor * intensidad * atenuacion);
    vec3 especular = (spec_dir * dirLightColor) + (spec_spot * spotColor * intensidad * atenuacion);

    vec3 resultado = base.rgb * difusa + especular;
    finalColor = vec4(resultado, base.a);
}