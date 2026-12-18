#version 450

// One triangle over the viewport, the placed picture: corners (0, 0), (2, 0), (0, 2) in picture units.
layout(location = 0) out vec2 outCoordinates;

void main() {
    vec2 corner = vec2(float((gl_VertexIndex << 1) & 2), float(gl_VertexIndex & 2));
    outCoordinates = corner;
    gl_Position = vec4(corner * 2.0 - 1.0, 0.0, 1.0);
}
