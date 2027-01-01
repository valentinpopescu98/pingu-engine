#version 330 core
struct Material 
{
    vec3 ambient;
    vec3 diffuse;
    vec3 specular;
    float shininess;
};

in vec3 normal; // Input normals from the vertex shader
in vec2 textCoord; // Input texture coordinates from the vertex shader
in vec3 color; // Input color from the vertex shader
in vec3 objPos; // The global position of the object

layout(location = 0) out vec4 outColor; // Fragment color

uniform bool hasTexture; // Variable that determines if textures are to be used or not
uniform vec3 lightColor; // Color of the light source (TODO: implement a combined color from many light sources)
uniform vec3 lightPos; // Color of the light position (TODO: implement an array of many light sources)
uniform vec3 camPos; // Position of the camera
uniform sampler2D texture_diffuse1; // Value coresponding to the used diffuse texture slot
uniform sampler2D texture_specular1;
uniform sampler2D texture_normal1;
uniform sampler2D texture_height1;
uniform bool hasSpecular, hasNormal, hasHeight;
uniform Material material;

// Recover a tangent frame from the actual world-space triangle and UVs.
// Preserve handedness on mirrored islands and ignore degenerate UVs.
vec3 surfaceNormal(vec3 n)
{
    if (!hasNormal && !hasHeight) return n;
    vec3 dx = dFdx(objPos), dy = dFdy(objPos);
    vec2 u = dFdx(textCoord), v = dFdy(textCoord);
    float det = u.x * v.y - u.y * v.x;
    vec3 t = (dx * v.y - dy * u.y) * sign(det);
    vec3 b = (dy * u.x - dx * v.x) * sign(det);
    t -= n * dot(t, n);
    if (abs(det) < 1e-12 || dot(t,t) < 1e-20) return n;
    t = normalize(t);
    vec3 bitangent = cross(n, t);
    if (dot(bitangent, b) < 0.0) bitangent = -bitangent;
    vec3 local = vec3(0, 0, 1);
    if (hasNormal)
        local = textureGrad(texture_normal1, textCoord, u, v).rgb * 2.0 - 1.0;
    if (hasHeight)
    {
        vec2 stepUV = 1.0 / vec2(textureSize(texture_height1, 0));
        vec2 x = vec2(stepUV.x, 0), y = vec2(0, stepUV.y);
        local.x += textureGrad(texture_height1, textCoord-x, u, v).r
                 - textureGrad(texture_height1, textCoord+x, u, v).r;
        local.y += textureGrad(texture_height1, textCoord-y, u, v).r
                 - textureGrad(texture_height1, textCoord+y, u, v).r;
    }
    if (dot(local, local) < 1e-8) return n;
    return normalize(mat3(t, bitangent, n) * local);
}

void main()
{
    vec4 albedo = hasTexture ? texture(texture_diffuse1, textCoord) : vec4(1);
    vec3 reflectance = hasSpecular ? texture(texture_specular1, textCoord).rgb : vec3(1);
    vec3 n = surfaceNormal(normalize(normal));
    vec3 l = normalize(lightPos - objPos);
    float diffuse = max(dot(n, l), 0.0);
    float specular = 0.0;
    if (diffuse > 0.0)
    {
        vec3 viewDir = normalize(camPos - objPos);
        specular = pow(max(dot(viewDir, reflect(-l, n)), 0.0), material.shininess);
    }
    vec3 base = albedo.rgb * color * (material.ambient + diffuse * material.diffuse);
    outColor = vec4(lightColor * (base + specular * material.specular * reflectance), albedo.a);
}
