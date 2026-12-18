#version 450

// source: size in source texels (scene units), image size in pixels. region: min u, max u, min v, max v.
// mode: source (0 none, 1 texture, 2 target), projective, clamp to region, colour only.
// shade: edge smoothing (alpha 0x80), premultiplied (Cs * As leaves the shader), texel alpha scale (255 texture, 128 target),
// extent: the size of a target read as a texture, in texels (projective coordinates scale to its picture).
// shade.w: a vector glyph, drawn from the distance atlas; glyph: the atlas texel of its cell's top left corner (cell pixel 0, 0).
layout(push_constant) uniform PassState {
    vec4 scene;
    vec4 source;
    vec4 region;
    ivec4 mode;
    ivec4 shade;
    vec4 extent;
    vec2 glyph;
} state;

layout(set = 0, binding = 0) uniform sampler2D image;
layout(set = 0, binding = 1) uniform sampler2D distances;

const float kAtlasScale = 4.0;
const float kDistanceRange = 8.0;
const float kOnEdge = 191.0;
const float kEmbolden = 0.19;
const float kOutlineWidth = 2.46;
const float kOutlineSoftness = 1.2;
const float kFillAlpha = 125.0;
const float kOutlineAlpha = 100.0;

layout(location = 0) noperspective in vec3 inTexture;
layout(location = 1) noperspective in vec4 inColour;
layout(location = 2) flat in float inSmooth;

layout(location = 0) out vec4 outColour;

void main() {
    // The output pixel centre is the scene point (centre - 0.5) / scale; the GS sample point that matches the
    // pixel is centre / scale - 0.5: half a pixel times (1 - scale) further along the (linear) coordinates.
    vec2 scale = state.scene.zw / state.scene.xy;
    vec3 coordinates = inTexture + 0.5 * (1.0 - scale.x) * dFdx(inTexture) + 0.5 * (1.0 - scale.y) * dFdy(inTexture);
    vec3 colour = inColour.rgb;
    float alpha = inColour.a;
    if (state.mode.x != 0) {
        vec2 uv = state.mode.y == 1 ? coordinates.xy / coordinates.z : coordinates.xy / state.source.xy;
        if (state.mode.x == 2 && state.mode.y == 1 && state.extent.x > 0.0) uv *= state.extent.xy / state.source.xy;
        if (state.mode.z == 1) {
            vec2 low = state.region.xz / state.source.xy + 0.5 / state.source.zw;
            vec2 high = (state.region.yw + 1.0) / state.source.xy - 0.5 / state.source.zw;
            uv = clamp(uv, low, high);
        }
        vec3 texelColour;
        float texelAlpha;
        if (state.shade.w == 1) {
            vec2 cell = uv * state.source.xy - (state.region.xz + 1.0);
            float signedDistance = (texture(distances, (state.glyph + cell * kAtlasScale) / vec2(textureSize(distances, 0))).r * 255.0 - kOnEdge) * (kDistanceRange / 255.0);
            float width = max(fwidth(signedDistance), 1.0 / 64.0);
            float fill = clamp(0.5 + (signedDistance + kEmbolden) / width, 0.0, 1.0);
            float band = smoothstep(0.0, 1.0, 0.5 + (signedDistance + kEmbolden + kOutlineWidth) / max(width, kOutlineSoftness));
            texelColour = vec3(fill * 255.0);
            texelAlpha = kOutlineAlpha * band + (kFillAlpha - kOutlineAlpha) * fill;
        } else {
            vec4 texel = texture(image, uv);
            texelColour = texel.rgb * 255.0;
            texelAlpha = texel.a * float(state.shade.z);
            if (state.mode.w == 1) texelAlpha = any(greaterThan(texelColour, vec3(0.5))) ? 127.0 : 0.0;
        }
        // GS modulate: texel * vertex / 128 for colour and alpha.
        colour = min(texelColour * colour / 128.0, vec3(255.0));
        alpha = texelAlpha * alpha / 128.0;
    }
    if (state.shade.x == 1 || inSmooth > 0.5) alpha = 128.0;
    float a = alpha / 128.0;
    vec3 c = colour / 255.0;
    outColour = vec4(state.shade.y == 1 ? c * a : c, a);
}
