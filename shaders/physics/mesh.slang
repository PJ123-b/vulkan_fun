struct Camera {
    float4 right;
    float4 up;
    float4 depth;
};

[[vk::push_constant]] ConstantBuffer<Camera> camera;

struct Vertex {
    [[vk::location(0)]] float4 position : POSITION;
    [[vk::location(1)]] float4 color : COLOR0;
};

struct RasterVertex {
    float4 position : SV_Position;
    float4 color : COLOR0;
};

[shader("vertex")]
RasterVertex vertMain(Vertex vertex) {
    RasterVertex output;
    output.position = float4(dot(camera.right, vertex.position), dot(camera.up, vertex.position),
        dot(camera.depth, vertex.position), 1.0);
    output.color = vertex.color;
    return output;
}

[shader("fragment")]
float4 fragMain(RasterVertex vertex) : SV_Target {
    return vertex.color;
}
