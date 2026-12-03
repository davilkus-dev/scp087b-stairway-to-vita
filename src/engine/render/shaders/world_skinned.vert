// world_skinned.vert: vertex stage of the skinned Blitz3D model (mental.b3d, M4 step 4.2, D-140). The fragment stage is
// world_ffp.frag itself (texture stage, linear W-fog): the lighting, fog and texture rules are those of world_ffp and
// cannot drift apart. Interface and equations: docs/DECISIONS.md D-133 and D-140, docs/ARCHITECTURE.md.
// Dialect: the same as world_ffp.vert.
//
// Everything in this stage is 32-bit float (`float`, never `half`): bone matrices, positions and weights.
//
// Attributes (bound by name, index = order here): position (3 floats), uv0 (2 floats), boneIds (4 x u8 as 0..1, the
// animator object numbers 1-based, 255 = empty slot, D-130), boneWeights (4 x u8 as 0..1, sum 255 / 255 for a vertex that
// has a bone). The u8 pairs are read normalised and turned back into integers with floor(x * 255 + 0.5), which is exact.
//
// Uniforms: as world_ffp.vert plus boneRows, the palette of anim::BonePalette: 36 objects x 3 rows of float4. Object k
// occupies rows 3k .. 3k+2; row r of an object is (i[r], j[r], k[r], v[r]) of its Blitz Transform
// world(object) * inverseBind(object) (meshmodel.cpp:239-247), so that for a vertex p
//   p'.x = dot(row0, (p, 1)), p'.y = dot(row1, (p, 1)), p'.z = dot(row2, (p, 1)).
// The entity's own transform is not in the palette: it is in mvp, as for every other model (D-140 item 3).

uniform float4x4 mvp;
uniform float3 ambient;    // as world_ffp.vert
uniform float4 brushColor; // as world_ffp.vert
uniform float3 uvU0;       // as world_ffp.vert
uniform float3 uvV0;       // as world_ffp.vert
uniform float4 boneRows[108]; // 36 objects x 3 rows; 108 float4 + mvp (4) + 4 more = 116 of the 128 vertex vectors vitaGL reports

// One bone's contribution: the transformed vertex times its weight.
float3 SkinSlot(float objectIndex, float weight, float4 p4) {
	int base = (int)(objectIndex * 3.0f); // not "row": a keyword of the Vita compiler (baker.log of the first bake)
	return float3(dot(boneRows[base], p4), dot(boneRows[base + 1], p4), dot(boneRows[base + 2], p4)) * weight;
}

void main(
	float3 position,
	float2 uv0,
	float4 boneIds,
	float4 boneWeights,
	float4 out vcolor : COLOR,
	float3 out vuvz : TEXCOORD0,
	float4 out clipPosition : POSITION
) {
	// surface.cpp:127-148, branch free. Slot n is empty when its number is 255 (empty slots are always the last ones).
	//   no bone       (slot 0 empty): the matrix of object 0, the mesh itself
	//   one bone      (slot 1 empty): that bone's matrix; its weight is not read
	//   two or more:  the sum over the kept slots of  matrix * position * weight
	float4 ids = floor(boneIds * 255.0f + 0.5f);
	// step with a float4 edge: step(254.5f, ids) picked the scalar overload and cast the float4 to a float (the baker's warning)
	float4 live = 1.0f - step(float4(254.5f, 254.5f, 254.5f, 254.5f), ids); // 1 for a slot that holds a bone
	float4 objects = ids * live;                   // an empty slot points at object 0 and weighs 0
	float onlyFirst = 1.0f - live.y;               // slot 1 empty: no bone or one bone
	float4 weights = boneWeights * live;
	weights.x = lerp(weights.x, 1.0f, onlyFirst);     // the first slot weighs 1 when it is the only one

	float4 p4 = float4(position, 1.0f);
	float3 skinned = SkinSlot(objects.x, weights.x, p4) + SkinSlot(objects.y, weights.y, p4) +
	                 SkinSlot(objects.z, weights.z, p4) + SkinSlot(objects.w, weights.w, p4);

	// From here on world_ffp.vert, with the skinned position.
	float4 clipPos = mul(float4(skinned, 1.0f), mvp);
	float3 st = float3(uv0, 1.0f);
	vcolor = float4(clamp(ambient * brushColor.rgb, 0.0f, 1.0f), brushColor.a);
	vuvz = float3(dot(st, uvU0), dot(st, uvV0), clipPos.w);
	clipPosition = clipPos;
}
