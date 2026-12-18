#version 450

// A registered mesh drawn from a record: six vertices a face (triangles 0 1 2 and 1 2 3 of its strip). The face is
// transformed as the console's vertex code does (view and local, screen, 1 / w, positions in 1/16 pixels, depth from
// the same fixed value); a face off the record's side or mask collapses to a point. The emitters make the
// coordinates and colour that Native.vert passes on.
layout(push_constant) uniform PassState {
    vec4 scene;
    vec4 source;
    vec4 region;
    ivec4 mode;
    ivec4 shade;
    vec4 extent;
    vec2 glyph;
} state;

struct Draw {
    mat4 modelView;
    mat4 screen;
    vec4 scale;
    vec4 refraction;
    vec4 offsets;
    ivec4 colour;
    ivec4 shape;
    ivec4 frame;
    ivec4 steps;
};

layout(std430, set = 1, binding = 0) readonly buffer Draws { Draw draws[]; };
layout(std430, set = 1, binding = 1) readonly buffer Meshes { vec4 meshData[]; };

invariant gl_Position;

layout(location = 0) noperspective out vec3 outTexture;
layout(location = 1) noperspective out vec4 outColour;
layout(location = 2) flat out float outSmooth;

const int kCorner[6] = int[6](0, 1, 2, 1, 2, 3);
const float kTurn = 9.5873799e-5;

struct Corner {
    vec4 eye;
    vec4 screen;
    float q;
};

vec4 apply(mat4 m, vec4 v) {
    precise vec4 r = m[0] * v.x + m[1] * v.y + m[2] * v.z + m[3] * v.w;
    return r;
}

Corner transformCorner(Draw d, int face, int k) {
    vec4 p = meshData[d.steps.w + face * 9 + k];
    vec4 eye = apply(d.modelView, vec4(p.x * d.scale.x, p.y * d.scale.y, p.z * d.scale.z, 1.0));
    vec4 on = apply(d.screen, eye);
    float q0 = 1.0 / on.w;
    precise float residual = fma(-on.w, q0, 1.0);
    precise float q = fma(q0, residual, q0);
    return Corner(eye, on * q, q);
}

int toInt(float x) {
    if (isnan(x)) return 0;
    return int(clamp(x, -2147483648.0, 2147483520.0));
}

float fixedOf(float x) { return float(toInt(x * 16.0)); }

float toUnsigned(float x) { return x > 0.0 && x < 4294967296.0 ? floor(x) : 0.0; }

float edgeTerm(vec3 eye, vec3 normal) {
    float d = dot(normalize(eye), normal);
    return 1.0 - abs(d);
}

int channel(int value) { return (value < 0x100 ? value : 0xff) & 0xff; }

void main() {
    Draw d = draws[gl_InstanceIndex];
    int face = gl_VertexIndex / 6;
    int k = kCorner[gl_VertexIndex % 6];
    outTexture = vec3(0.0);
    outColour = vec4(0.0);
    outSmooth = 0.0;
    gl_Position = vec4(-2.0, -2.0, 0.0, 1.0);
    if (face >= d.shape.x || ((uint(d.shape.y) >> uint(face)) & 1u) == 0u) return;

    Corner c0 = transformCorner(d, face, 0);
    Corner c1 = transformCorner(d, face, 1);
    Corner c2 = transformCorner(d, face, 2);
    float e2x = c2.screen.x - c0.screen.x, e2y = c2.screen.y - c0.screen.y;
    float e1x = c1.screen.x - c0.screen.x, e1y = c1.screen.y - c0.screen.y;
    precise float cross = e2x * e1y - e2y * e1x;
    int flag = cross > 0.0 ? 0 : 1;
    if (flag != d.shape.z) return;
    Corner c = k == 0 ? c0 : k == 1 ? c1 : k == 2 ? c2 : transformCorner(d, face, 3);

    vec4 normal = apply(d.modelView, meshData[d.steps.w + face * 9 + 8]);
    int emitter = d.shape.w;
    int width = d.frame.x, height = d.frame.y;

    float fx = fixedOf(c.screen.x), fy = fixedOf(c.screen.y), fz = fixedOf(c.screen.z);
    float x = (fx - float((0x800 - (width >> 1)) << 4)) / 16.0;
    float y = (fy - float((0x800 - (height >> 1)) << 4)) / 16.0;
    uint depth = uint(int(float(int(fz) + d.steps.z))) & 0xffffffu;

    vec4 colour = vec4(d.colour);
    vec3 coords = vec3(0.0);
    if (emitter == 0 || emitter == 3) {
        float edge = edgeTerm(c0.eye.xyz, normal.xyz);
        if (emitter == 0) {
            precise float scaled = d.refraction.x * 10.0 * edge * edge * edge * edge;
            int bright = toInt(scaled);
            if (0.9 < edge) {
                int angle = toInt((1.0 - edge) * 32768.0 / 0.1);
                angle = (angle << 16) >> 16;
                bright = toInt(float(bright) * ((1.0 - cos(float(angle) * kTurn)) * 0.5));
            }
            int extra = d.frame.w;
            colour = vec4(float(channel(bright + d.colour.r + extra)), float(channel(bright + d.colour.g + extra)), float(channel(bright + d.colour.b + extra)), 128.0);
            outSmooth = 0.99 < edge ? 0.0 : 1.0;
            float halfW = float(width / 2), halfH = float(height / 2);
            float field = float(d.frame.z) * 0.5;
            float cx = d.refraction.z, cy = d.refraction.w;
            float push = normal.x * 1000.0 * c.q * d.refraction.y;
            float u = (c.screen.x - 2048.0 - cx) * 0.95 + cx - push;
            float lift = normal.y * 500.0 * c.q * d.refraction.y;
            float v = (c.screen.y - 2048.0 - cy) * 0.95 + cy - lift;
            int ui = clamp(toInt((halfW + u) * 16.0), 0, width * 16);
            int vi = clamp(toInt((halfH + v - field) * 16.0), 0, height * 16);
            coords = vec3(float(ui) / 16.0, float(vi) / 16.0, 1.0);
        } else {
            float square = edge * edge;
            colour = vec4(float(channel(toInt(square * float(d.colour.r)))), float(channel(toInt(square * float(d.colour.g)))), float(channel(toInt(square * float(d.colour.b)))), 128.0);
        }
    } else if (emitter == 1) {
        vec4 st = meshData[d.steps.w + face * 9 + 4 + k];
        float stepped = d.steps.y != 0 ? float(d.steps.x) * 0.1 + float(face) * 0.1 : 0.0;
        float ds = stepped + d.offsets.x;
        float dt = stepped + d.offsets.y + d.offsets.z;
        coords = vec3((st.x + ds) * c.q, (st.y * d.scale.y + dt) * c.q, c.q);
    } else if (emitter == 2) {
        vec3 eye = normalize(c.eye.xyz);
        float twice = dot(eye, normal.xyz);
        twice = twice + twice;
        float amount = abs(twice);
        float r0 = eye.x + normal.x * amount;
        float r1 = eye.y + normal.y * amount;
        coords = vec3(toUnsigned((r0 + 1.0) * 512.0) / 16.0, toUnsigned((r1 + 1.0) * 256.0) / 16.0, 1.0);
    }

    gl_Position = vec4((vec2(x, y) * (state.scene.zw / state.scene.xy) + 0.5) / state.scene.zw * 2.0 - 1.0, float(depth) / 16777216.0, 1.0);
    outTexture = coords;
    outColour = colour;
}
