#include "renderer.h"


void renderer_render(Renderer* r, State* s) {
    wgpuQueueWriteBuffer(r->queue, r->instance_buf, 0, r->ship_instances, r->instance_buf_desc.size);
    wgpuQueueWriteBuffer(r->queue, r->uniform_buf, 0, &r->uniforms, sizeof(r->uniforms));

    if (r->surface_config.width != s->width || r->surface_config.height != s->height || r->needs_reconfigure) {
        r->needs_reconfigure = false;
        r->surface_config.width = s->width;
        r->surface_config.height = s->height;
        wgpuSurfaceConfigure(r->surface, &r->surface_config);
    }

    WGPUSurfaceTexture surface_tex = WGPU_SURFACE_TEXTURE_INIT;
    wgpuSurfaceGetCurrentTexture(r->surface, &surface_tex);

    switch (surface_tex.status) {
        case WGPUSurfaceGetCurrentTextureStatus_SuccessOptimal:
        case WGPUSurfaceGetCurrentTextureStatus_SuccessSuboptimal:
            break;
        case WGPUSurfaceGetCurrentTextureStatus_Outdated:
            r->needs_reconfigure = true;
            return;
        case WGPUSurfaceGetCurrentTextureStatus_Timeout:
            return;
        default:
            CHECK(NULL);
            break;
    }

    WGPUTextureViewDescriptor tex_view_desc = WGPU_TEXTURE_VIEW_DESCRIPTOR_INIT;
    //tex_view_desc.label = to_wgpu_string_view("Surface texture view");
    tex_view_desc.dimension = WGPUTextureViewDimension_2D;

    WGPUTextureView tex_view = wgpuTextureCreateView(surface_tex.texture, &tex_view_desc);

    WGPURenderPassColorAttachment color_attachment = WGPU_RENDER_PASS_COLOR_ATTACHMENT_INIT;
    color_attachment.view = tex_view;
    color_attachment.loadOp = WGPULoadOp_Clear;
    color_attachment.storeOp = WGPUStoreOp_Store;
    color_attachment.clearValue = (WGPUColor) { 0.05, 0.05, 0.05, 1.0 };

    WGPURenderPassDescriptor render_pass_desc = WGPU_RENDER_PASS_DESCRIPTOR_INIT;
    render_pass_desc.colorAttachmentCount = 1;
    render_pass_desc.colorAttachments = &color_attachment;

    WGPUCommandEncoderDescriptor enc_desc = WGPU_COMMAND_ENCODER_DESCRIPTOR_INIT;
    WGPUCommandEncoder render_encoder = wgpuDeviceCreateCommandEncoder(r->device, &enc_desc);
    WGPURenderPassEncoder render_pass = wgpuCommandEncoderBeginRenderPass(render_encoder, &render_pass_desc);

    wgpuRenderPassEncoderSetPipeline(render_pass, r->render_pipeline);

    wgpuRenderPassEncoderSetVertexBuffer(render_pass, 0, r->point_buf, 0, wgpuBufferGetSize(r->point_buf));

    wgpuRenderPassEncoderSetIndexBuffer(render_pass, r->index_buf, WGPUIndexFormat_Uint16, 0, wgpuBufferGetSize(r->index_buf));

    wgpuRenderPassEncoderSetBindGroup(render_pass, 0, r->bind_group, 0, NULL);

    wgpuRenderPassEncoderSetVertexBuffer(render_pass, 1, r->instance_buf, 0, wgpuBufferGetSize(r->instance_buf));

    wgpuRenderPassEncoderDrawIndexed(render_pass, r->num_indices, r->num_ship_instances, 0, 0, 0);

    wgpuRenderPassEncoderEnd(render_pass);
    wgpuRenderPassEncoderRelease(render_pass);

    WGPUCommandBufferDescriptor cmd_buf_desc = WGPU_COMMAND_BUFFER_DESCRIPTOR_INIT;
    WGPUCommandBuffer render_cmd_buf = wgpuCommandEncoderFinish(render_encoder, &cmd_buf_desc);

    wgpuQueueSubmit(r->queue, 1, &render_cmd_buf);

    wgpuCommandBufferRelease(render_cmd_buf);
    wgpuCommandEncoderRelease(render_encoder);

    wgpuSurfacePresent(r->surface);

    wgpuTextureViewRelease(tex_view);
    wgpuTextureRelease(surface_tex.texture);
}
