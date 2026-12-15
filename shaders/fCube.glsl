#version 430 core
in vec3 vNormal;
out vec4 FragColor;

void main() {
    vec3 n = normalize(vNormal);
    vec3 lightDir = normalize(vec3(0.5, 0.8, 0.6));
    float diff = max(dot(n, lightDir), 0.0);
    float light = 0.25 + 0.75 * diff;           // ambient + diffuse
    FragColor = vec4(vec3(1.0) * light, 1.0);   // white material
}