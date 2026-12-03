@group(0) @binding(0)
var<uniform> uMyUniforms: MyUniforms;

struct MyUniforms {
    color: vec4f,
    time: f32,
    windowWidth: f32,
    windowHeight: f32,
};

struct VertexInput {
    @location(0) position: vec2f,
    @location(1) color: vec3f,
};

struct VertexOutput {
    @builtin(position) position: vec4f,
    @location(0) color: vec3f,
};

struct InstanceInput {
    @location(2) offset: vec2f,
    @location(3) color: vec4f,
}

@vertex
fn vs_main(in: VertexInput, instance: InstanceInput) -> VertexOutput {
    var out: VertexOutput;
    //let ratio = 640.0 / 480.0;
    let ratio = uMyUniforms.windowWidth / uMyUniforms.windowHeight;

    //var offset = vec2f(0.0, 0.0);
    //offset += 0.3 * vec2f(cos(uMyUniforms.time), sin(uMyUniforms.time));

    let p = in.position + instance.offset;

    //out.position = vec4f(in.position.x + offset.x, (in.position.y + offset.y) * ratio, 0.0, 1.0);
    out.position = vec4f(p.x, p.y * ratio, 0.0, 1.0);
    //out.color = vec3(1.0, 0.0, 1.0);
    out.color = instance.color.rgb;
    return out;
}

@fragment
fn fs_main(in: VertexOutput) -> @location(0) vec4f {
    return vec4f(in.color, 1.0);
}
