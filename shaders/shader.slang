struct VSOutput {
	float4 pos : SV_Position;
	float3 color : COLOR0;
};

[shader("vertex")]
VSOutput vertMain(uint vertexIndex : SV_VertexID) {
	const float2 positions[] = {
		float2(0.0, -0.5),
		float2(0.5, 0.5),
		float2(-0.5, 0.5),
	};
	const float3 colors[] = {
		float3(1.0, 0.0, 0.0),
		float3(0.0, 1.0, 0.0),
		float3(0.0, 0.0, 1.0),
	};

	VSOutput output;
	output.pos = float4(positions[vertexIndex], 0.0, 1.0);
	output.color = colors[vertexIndex];
	return output;
}

[shader("fragment")]
float4 fragMain(VSOutput vertIn) : SV_TARGET {
	return float4(vertIn.color, 1.0);
}
