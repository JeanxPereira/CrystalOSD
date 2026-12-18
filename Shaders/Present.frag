#version 450

// The picture drawn with 16 bits a channel, shown on an 8-bit window: the difference of two interleaved gradient
// noises is a triangular dither of one step across, so a smooth ramp leaves no bands and no visible pattern.
layout(set = 0, binding = 0) uniform sampler2D image;

layout(location = 0) in vec2 inCoordinates;
layout(location = 0) out vec4 outColour;

float noise(vec2 p) { return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715)))); }

void main() {
    vec3 colour = texture(image, inCoordinates).rgb;
    float dither = noise(gl_FragCoord.xy) - noise(gl_FragCoord.xy + vec2(47.0, 17.0));
    outColour = vec4(colour + dither / 255.0, 1.0);
}
