
#version 330 core

in vec4 fragmentLightSpacePosition;
in vec3 worldPosition;
in vec3 worldNormal;
in vec3 color;
in vec2 uv;

uniform sampler2D shadowMap;
uniform sampler2D textureSampler;
uniform vec3 lightPosition;
uniform vec3 lightIntensity;
uniform vec3 lightDirection;

out vec4 finalColor;

void main() {
    vec3 tex = texture(textureSampler, uv).rgb ;
    vec3 normal = normalize(worldNormal);

    vec3 vectorToLight = lightPosition - worldPosition;
    float distToLight = length(vectorToLight);

    vec3 light = normalize(vectorToLight);
//AI-------------------------------------------
    vec3 fromLightToFragment = normalize(worldPosition - lightPosition);

    float theta = dot(fromLightToFragment, normalize(lightDirection));
    float innerCutoff = cos(radians(12.0));
    float outerCutoff = cos(radians(20.0));
    float cone = clamp(
        (theta - outerCutoff) / (innerCutoff - outerCutoff),
        0.0,
        1.0
    );
//----------------------------------------

//AI for formula because i cant remember
    float attenuation = 1.0/(1.0+0.0014*distToLight + 0.000007 * distToLight * distToLight);

    float diffuse = max(dot(normal, light), 0.0);

    vec3 ambient = 0.03*tex;
    vec3 direct = cone * attenuation * lightIntensity * (diffuse*tex);
    

    //find shadow
    vec3 projectedLight = fragmentLightSpacePosition.xyz/fragmentLightSpacePosition.w;
    vec3 shadowCoords = projectedLight * 0.5 + 0.5;

    //checks if light has hit object or not
    float shadow = 1.0;
    if (shadowCoords.x >= 0.0 && shadowCoords.x <= 1.0 &&
        shadowCoords.y >= 0.0 && shadowCoords.y <= 1.0 &&
        shadowCoords.z >= 0.0 && shadowCoords.z <= 1.0) {
        float storedDepth = texture(shadowMap, shadowCoords.xy).r;
        float bias = 0.003;
        if (shadowCoords.z - bias > storedDepth) {
            shadow = 0.2;
        }
    }


    finalColor = vec4(ambient + direct * shadow, 1.0);
}
