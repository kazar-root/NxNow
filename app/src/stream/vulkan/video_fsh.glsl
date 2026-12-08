// Switch 2 video pass. Plane sampling from Moonlight-Switch (XITRIX), GPL-3.0; the luma
// clean-up is the one in ../deko3d/texture_fsh.glsl.
//
// The decoded planes stay in one buffer: read as bytes from a storage buffer, or, with
// TEXEL_BUFFER_SAMPLING, through R8 (luma, planar chroma) and R8G8 (NV12 chroma) views.

#version 450

#ifdef TEXEL_BUFFER_SAMPLING
layout(set = 0, binding = 1) uniform textureBuffer lumaPlane;
layout(set = 0, binding = 2) uniform textureBuffer chromaPlane;
#else
layout(set = 0, binding = 0, std430) readonly buffer Pixels { uint words[]; } pixels;
#endif

layout(push_constant) uniform Params
{
    uvec4 plane;   // luma offset, luma pitch, chroma (U or UV) offset, chroma pitch
    uvec4 extra;   // V offset, V pitch (planar 4:2:0), frame width, frame height
    vec4 region;   // uv = (position - region.xy) * region.zw
    vec4 red;      // YUV -> R row; w: 1 for planar 4:2:0, 0 for NV12
    vec4 green;    // YUV -> G row; w: luma offset (16/255 in limited range)
    vec4 blue;     // YUV -> B row
    vec4 quality;  // one texel (x, y) in uv, denoise strength, sharpen strength
}
p;

layout(location = 0) in vec2 position;
layout(location = 0) out vec4 color;

float byteAt(uint address)
{
#ifdef TEXEL_BUFFER_SAMPLING
    return texelFetch(lumaPlane, int(address)).r;
#else
    return float((pixels.words[address >> 2] >> ((address & 3) * 8)) & 255) / 255.0;
#endif
}

vec3 sampleAt(ivec2 pos, bool chroma)
{
    ivec2 size = ivec2(p.extra.zw) / (chroma ? 2 : 1);
    pos        = clamp(pos, ivec2(0), size - 1);
    if (!chroma)
        return vec3(byteAt(p.plane.x + uint(pos.y) * p.plane.y + uint(pos.x)), 0, 0);
    uint address = p.plane.z + uint(pos.y) * p.plane.w;
    if (p.red.w < 0.5)
#ifdef TEXEL_BUFFER_SAMPLING
        return vec3(0, texelFetch(chromaPlane, int((address + uint(pos.x) * 2) >> 1)).rg);
#else
        return vec3(0, byteAt(address + uint(pos.x) * 2), byteAt(address + uint(pos.x) * 2 + 1));
#endif
    return vec3(0, byteAt(address + uint(pos.x)), byteAt(p.extra.x + uint(pos.y) * p.extra.y + uint(pos.x)));
}

// Bilinear filtering, as a linear sampler would do.
vec3 filtered(vec2 uv, bool chroma)
{
    vec2 q     = uv * vec2(p.extra.zw) / (chroma ? 2.0 : 1.0) - 0.5;
    ivec2 base = ivec2(floor(q));
    vec2 f     = fract(q);
    return mix(mix(sampleAt(base, chroma), sampleAt(base + ivec2(1, 0), chroma), f.x),
        mix(sampleAt(base + ivec2(0, 1), chroma), sampleAt(base + ivec2(1, 1), chroma), f.x), f.y);
}

float lumaAt(vec2 uv)
{
    return filtered(uv, false).x;
}

void main()
{
    vec2 uv = (position - p.region.xy) * p.region.zw;
    if (any(lessThan(uv, vec2(0))) || any(greaterThan(uv, vec2(1))))
    {
        color = vec4(0, 0, 0, 1);
        return;
    }
    float center = lumaAt(uv);
    float luma   = center;
    if (p.quality.z + p.quality.w > 0.0)
    {
        vec2 texel        = p.quality.xy;
        float north       = lumaAt(uv - vec2(0.0, texel.y));
        float south       = lumaAt(uv + vec2(0.0, texel.y));
        float west        = lumaAt(uv - vec2(texel.x, 0.0));
        float east        = lumaAt(uv + vec2(texel.x, 0.0));
        float average     = (north + south + west + east) * 0.25;
        float local_min   = min(center, min(min(north, south), min(west, east)));
        float local_max   = max(center, max(max(north, south), max(west, east)));
        float local_range = local_max - local_min;

        // Smooth low-contrast quantization blocks, then restore only bounded
        // high-contrast detail. This is spatial and adds no buffered frame.
        float flat_weight = 1.0 - smoothstep(0.025, 0.10, local_range);
        float cleaned     = mix(center, average, p.quality.z * flat_weight);
        float edge_weight = smoothstep(0.045, 0.20, local_range);
        luma              = cleaned + (cleaned - average) * p.quality.w * edge_weight;
        luma              = clamp(luma, local_min - 0.008, local_max + 0.008);
    }
    vec3 yuv = vec3(luma, filtered(uv, true).yz) - vec3(p.green.w, 128.0 / 255.0, 128.0 / 255.0);
    color    = vec4(clamp(vec3(dot(p.red.xyz, yuv), dot(p.green.xyz, yuv), dot(p.blue.xyz, yuv)), 0, 1), 1);
}
