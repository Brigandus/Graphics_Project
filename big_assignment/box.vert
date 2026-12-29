

#version 330 core
layout(location = 0) in vec3 position;
layout(location = 1) in vec3 vertexColor;
layout(location = 2) in vec3 normal;
layout(location = 3) in vec2 vertexUV;

uniform mat4 MVP;
uniform mat4 modelMatrix;
uniform mat3 normalMatrix;
uniform mat4 lightSpaceMatrix;

out vec4 fragmentLightSpacePosition;
out vec3 worldPosition;
out vec3 worldNormal;
out vec3 color;
out vec2 uv;

void main() {
    //world space geometry
    vec4 worldPos = modelMatrix*vec4(position, 1.0);
    worldPosition = worldPos.xyz;
    worldNormal = normalize(normalMatrix*normal);
    
    // Pass vertex color to the fragment shader
    color = vertexColor;

    // TODO: Pass UV to the fragment shader  
    uv = vertexUV; 
    
    // Transform vertex
    gl_Position = MVP * vec4(position, 1.0);

    fragmentLightSpacePosition = lightSpaceMatrix * worldPos;
}
