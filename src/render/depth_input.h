// The smoke's small pass reads its own depths (the engine's SDL, the depth input patch): they are laid first, and then tested and read where they lie, in the tile, not in memory.
#pragma once
#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_properties.h>

namespace iso {

#ifdef SDL_GPU_RENDER_PASS_DEPTH_INPUT
inline constexpr bool kDepthInput = true;
// part: 1: a pipeline that lays them, 2: one that comes after.
inline void depth_input(SDL_GPUGraphicsPipelineCreateInfo& info, int part) {
    if (!info.props) info.props = SDL_CreateProperties();
    SDL_SetNumberProperty(info.props, SDL_PROP_GPU_GRAPHICSPIPELINE_CREATE_DEPTH_INPUT_NUMBER, part);
}
#else
inline constexpr bool kDepthInput = false;
inline void depth_input(SDL_GPUGraphicsPipelineCreateInfo&, int) {}
#endif

} // namespace iso
