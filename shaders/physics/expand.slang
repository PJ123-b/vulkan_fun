struct Triangle {
    uint4 indices;
    float4 color;
};

struct Vertex {
    float4 position;
    float4 color;
};

[[vk::binding(0, 0)]] StructuredBuffer<float4> points;
[[vk::binding(1, 0)]] StructuredBuffer<Triangle> faces;
[[vk::binding(2, 0)]] RWStructuredBuffer<Vertex> vertices;

struct Job {
    uint triangleCount;
};

[[vk::push_constant]] ConstantBuffer<Job> job;

[shader("compute")]
[numthreads(64, 1, 1)]
void expandMain(uint3 threadId : SV_DispatchThreadID) {
    uint id = threadId.x;
    if (id >= job.triangleCount) return;

    Triangle face = faces[id];
    float4 a = points[face.indices.x];
    float4 b = points[face.indices.y];
    float4 c = points[face.indices.z];
    float3 normal = cross(b.xyz - a.xyz, c.xyz - a.xyz);
    float squaredLength = dot(normal, normal);
    float light = 0.42;
    if (squaredLength > 1e-20) {
        float3 unitNormal = normal * rsqrt(squaredLength);
        light += 0.58 * abs(dot(unitNormal, float3(0.3244, 0.8695, 0.3721)));
    }
    float4 color = float4(light * face.color.rgb, 1.0);
    vertices[3 * id] = {a, color};
    vertices[3 * id + 1] = {b, color};
    vertices[3 * id + 2] = {c, color};
}
