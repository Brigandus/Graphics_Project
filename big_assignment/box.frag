//#version 330 core

//in vec3 color;
//in vec3 worldPosition;
//in vec3 worldNormal;
//in vec4 fragmentLightSpacePosition;

//out vec3 finalColor;

//uniform vec3 lightPosition;
//uniform vec3 lightIntensity;

//uniform sampler2D shadowMap;

//void main()
//{
//	//finalColor = color;
//
//	// TODO: lighting, tone mapping, gamma correction
//    //C_out = C_surface(lightI/(4*PIE*DisSQ)(max(worldNormal,norm direction from surface to light))

//    vec3 dis = (lightPosition-worldPosition);
//    float disSQ = dot(dis,dis); //dot product of vector = vector squared

//    vec3 normSur = normalize(worldNormal); //normalize makes it length of 1
//    vec3 normLight = normalize(dis);

//    float diffuse = max(dot(normSur,normLight),0.0); //decides amount of light based on angle
//    //NOTE: calculations on blackboard makes it too dark for me
//    vec3 rad = lightIntensity/(disSQ);                //deciddes light based on distance squared
//
//    vec3 linearColor = color*rad*diffuse;

//    vec3 toneMapped = linearColor/(linearColor+vec3(1.0)); //reinhard tonemapping
//    vec3 gammaCorrected = pow(toneMapped, vec3(1.1/2.2));
    
//    //SHADOW
//    //convert lightSpacePos to texture Coords
//    vec3 lightCoords = fragmentLightSpacePosition.xyz/fragmentLightSpacePosition.w;
//    //depth texture uses coords in range from 0-1
//    lightCoords = lightCoords *0.5 + 0.5; //convert from [-1,1] to [0,1]

//    //compare depth vals
//    //default = no additional darkening
//    float shadow = 1.0;
//    float existingDepth;

//    //checks if fragment is inside lights viewing area
//    if (lightCoords.x >= 0.0 && lightCoords.x <= 1.0 &&
//        lightCoords.y >= 0.0 && lightCoords.y <= 1.0 &&
//        lightCoords.z >= 0.0 && lightCoords.z <= 1.0)
//    {
//        //light is outside shadow map range

//        //sample stored depth
//        existingDepth = texture(shadowMap, lightCoords.xy).r;
//        float depth = lightCoords.z;

//        float bias = 0.005;
        
//        if(depth-bias > existingDepth)
//        {
//            shadow = 0.2;
//        }
//        else
//        {
//            shadow = 1.0;
//        }
//    }

//    //add shadow
//    finalColor = gammaCorrected * shadow;

//   // finalColor = vec3(shadow);

//}

#version 330 core
in vec3 color;
in vec2 uv;

uniform sampler2D textureSampler;

out vec4 finalColor;

void main() {
    finalColor = texture(textureSampler, uv);
}#version 330 core

in vec3 color;
in vec3 worldPosition;
in vec3 worldNormal;
in vec4 fragmentLightSpacePosition;

out vec3 finalColor;

uniform vec3 lightPosition;
uniform vec3 lightIntensity;

uniform sampler2D shadowMap;

void main()
{
	//finalColor = color;

	// TODO: lighting, tone mapping, gamma correction
    //C_out = C_surface(lightI/(4*PIE*DisSQ)(max(worldNormal,norm direction from surface to light))

    vec3 dis = (lightPosition-worldPosition);
    float disSQ = dot(dis,dis); //dot product of vector = vector squared

    vec3 normSur = normalize(worldNormal); //normalize makes it length of 1
    vec3 normLight = normalize(dis);

    float diffuse = max(dot(normSur,normLight),0.0); //decides amount of light based on angle
    //NOTE: calculations on blackboard makes it too dark for me
    vec3 rad = lightIntensity/(disSQ);                //deciddes light based on distance squared

    vec3 linearColor = color*rad*diffuse;

    vec3 toneMapped = linearColor/(linearColor+vec3(1.0)); //reinhard tonemapping
    vec3 gammaCorrected = pow(toneMapped, vec3(1.1/2.2));
    
    //SHADOW
    //convert lightSpacePos to texture Coords
    vec3 lightCoords = fragmentLightSpacePosition.xyz/fragmentLightSpacePosition.w;
    //depth texture uses coords in range from 0-1
    lightCoords = lightCoords *0.5 + 0.5; //convert from [-1,1] to [0,1]

    //compare depth vals
    //default = no additional darkening
    float shadow = 1.0;
    float existingDepth;

    //checks if fragment is inside lights viewing area
    if (lightCoords.x >= 0.0 && lightCoords.x <= 1.0 &&
        lightCoords.y >= 0.0 && lightCoords.y <= 1.0 &&
        lightCoords.z >= 0.0 && lightCoords.z <= 1.0)
    {
        //light is outside shadow map range

        //sample stored depth
        existingDepth = texture(shadowMap, lightCoords.xy).r;
        float depth = lightCoords.z;

        float bias = 0.005;
        
        if(depth-bias > existingDepth)
        {
            shadow = 0.2;
        }
        else
        {
            shadow = 1.0;
        }
    }

    //add shadow
    finalColor = gammaCorrected * shadow;

   // finalColor = vec3(shadow);

}
