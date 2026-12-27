// Where a step off a ladder leads (viewer/ladder.h): a ring on the floor and lines up from it, in the game's green, seen through. It goes with the particles, over all that is
// solid and out of the smoothing over time. docs/RENDERER.md, "The place to step to".
#include "render/level_renderer.h"

#include "render/shaders/spirv/landing_frag.h"
#include "render/shaders/spirv/landing_frag_over.h"
#include "render/shaders/spirv/landing_vert.h"
#include "render/shaders/spirv/landing_vert_multiview.h"

#include <algorithm>
#include <stdexcept>
#include <string>

namespace iso {
namespace {
constexpr float kOut = 0.36f, kHigh = 1.3f; // metres: the ring from its middle; the lines, to where nothing is left of them: three quarters of a person
constexpr Uint32 kCorners = 6 + 48 * 6; // landing.vert's
void fail(const char* what) { throw std::runtime_error(std::string("the place to step to: ") + what + ": " + SDL_GetError()); }
} // namespace

// over: as make_particle_pipeline has it, but never in the frame's own pass.
void LevelRenderer::make_landing_pipeline(int over, SDL_GPUTextureFormat color, SDL_GPUTextureFormat second, int views) {
    SDL_GPUGraphicsPipeline*& made = landing_pipelines_[over];
    if (made) return;
    const bool small = over == 3;
    SDL_GPUShader* const vs = views > 1 ? gpu_.create_shader({shaders::landing_vert_multiview_spv, sizeof shaders::landing_vert_multiview_spv, "", "", "", ""}, true, 0, 2, 0)
                                        : gpu_.create_shader({shaders::landing_vert_spv, sizeof shaders::landing_vert_spv, "", "", "", ""}, true, 0, 2, 0);
    SDL_GPUShader* const fs = small ? gpu_.create_shader({shaders::landing_frag_spv, sizeof shaders::landing_frag_spv, "", "", "", ""}, false, 1, 2, 0)
                                    : gpu_.create_shader({shaders::landing_frag_over_spv, sizeof shaders::landing_frag_over_spv, "", "", "", ""}, false, 1, 2, 0);
    if (!vs || !fs) fail("a shader");
    SDL_GPUColorTargetDescription targets[2] = {};
    targets[0].format = color;
    auto& b = targets[0].blend_state;
    b.enable_blend = true;
    b.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE, b.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    b.src_alpha_blendfactor = small ? SDL_GPU_BLENDFACTOR_ONE : SDL_GPU_BLENDFACTOR_ZERO, b.dst_alpha_blendfactor = small ? SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA : SDL_GPU_BLENDFACTOR_ONE;
    b.color_blend_op = b.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    targets[1].format = second, targets[1].blend_state.enable_color_write_mask = true;
    SDL_GPUGraphicsPipelineCreateInfo info{};
    info.vertex_shader = vs, info.fragment_shader = fs;
    info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    info.rasterizer_state.enable_depth_clip = true;
    info.multisample_state.sample_count = SDL_GPU_SAMPLECOUNT_1;
    info.depth_stencil_state.enable_depth_test = small;
    info.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_GREATER_OR_EQUAL;
    info.target_info = {targets, small ? 1 : Uint32(over), small ? second : SDL_GPU_TEXTUREFORMAT_INVALID, small, 0, 0, 0};
#ifdef SDL_PROP_GPU_GRAPHICSPIPELINE_CREATE_VIEW_COUNT_NUMBER
    if (views > 1) {
        info.props = SDL_CreateProperties();
        SDL_SetNumberProperty(info.props, SDL_PROP_GPU_GRAPHICSPIPELINE_CREATE_VIEW_COUNT_NUMBER, views);
    }
#endif
    made = SDL_CreateGPUGraphicsPipeline(gpu_.device(), &info);
    if (info.props) SDL_DestroyProperties(info.props);
    SDL_ReleaseGPUShader(gpu_.device(), vs), SDL_ReleaseGPUShader(gpu_.device(), fs);
    if (!made) fail("a pipeline");
}

void LevelRenderer::draw_landing(SDL_GPUCommandBuffer* cmd, SDL_GPURenderPass* pass, const Views& views, int over, SDL_GPUTextureFormat color, SDL_GPUTextureFormat second, const SDL_GPUTextureSamplerBinding& frame) {
    if (landing.much <= 0) return;
    make_landing_pipeline(over, color, second, views.count);
    SDL_BindGPUGraphicsPipeline(pass, landing_pipelines_[over]);
    const gr::Mat4 matrices[2] = {views.view_proj[0], views.view_proj[views.count > 1 ? 1 : 0]};
    const float place[8] = {landing.at.x, landing.at.y, landing.at.z, landing.much, kOut, std::clamp(landing.roof - landing.at.y, 0.5f, kHigh), look_.srgb_target ? 1.0f : 0.0f, 0};
    SDL_BindGPUFragmentSamplers(pass, 0, &frame, 1);
    SDL_PushGPUVertexUniformData(cmd, 0, matrices, sizeof matrices), SDL_PushGPUVertexUniformData(cmd, 1, place, sizeof place), SDL_PushGPUFragmentUniformData(cmd, 0, place, sizeof place);
    SDL_DrawGPUPrimitives(pass, kCorners, 1, 0, 0);
}

} // namespace iso
