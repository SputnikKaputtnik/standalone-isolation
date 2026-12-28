// The planet outside, its glow and its sun (CA_PLANET): drawn behind all that is solid and before what is seen through. docs/RENDERER.md, "The planet".
#include "render/level_renderer.h"

#include "render/shaders/spirv/planet_frag.h"
#include "render/shaders/spirv/planet_vert.h"
#include "render/shaders/spirv/planet_vert_multiview.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace iso {
namespace {
constexpr int kFamily = 55;
constexpr uint64_t bit(int k) { return uint64_t(1) << k; }
constexpr uint64_t kDetail = bit(2), kFlows = bit(8), kHasRim = bit(9), kWraps = bit(10), kFalls = bit(11), kTint = bit(13), // CathodeLib's ShaderTypes.cs
                   kKnown = bit(0) | bit(1) | kDetail | bit(6) | bit(7) | kFlows | kHasRim | kWraps | kFalls | bit(12) | kTint;
struct Corner { float at[3], normal[3], tangent[3], uv[2]; };
void fail(const char* what) { throw std::runtime_error(std::string("planet: ") + what + ": " + SDL_GetError()); }
} // namespace

void LevelRenderer::find_planets(gr::Uploader& up, const Level& level) {
    for (size_t k = 0; k < level.renderables.size(); k++) {
        const Renderable& r = level.renderables[k];
        if (r.material_source || r.model_source || r.material < 0 || r.model < 0 || size_t(r.material) >= materials_.materials.size()) continue;
        const size_t m = size_t(r.material);
        const Shader& s = materials_.shaders[size_t(materials_.materials[m].shader)];
        if (s.family != kFamily || s.features & ~kKnown || !(s.features & kHasRim)) continue;
        const Submesh& sub = level.submeshes[size_t(r.model)];
        const Mesh mesh = decode(sub, level.formats[size_t(sub.format)]);
        if (mesh.uvs.size() != mesh.positions.size() || mesh.normals.size() != mesh.positions.size() || mesh.indices.empty()) continue;
        auto picture = [&](size_t slot) -> SDL_GPUTexture* {
            const TextureRef* t = materials_.texture(m, slot);
            if (!t) return gpu_.white_texture();
            const auto [it, first] = held_.try_emplace({t->source, t->index}, nullptr);
            if (first) { const TexturePack& pack = t->source ? shared_ : own_; it->second = texture(up, pack, pack.textures[size_t(t->index)]); }
            return it->second ? it->second : gpu_.white_texture();
        };
        auto pixel = [&](size_t parameter, float otherwise) { const float* p = materials_.parameter(m, parameter, 1); return p ? *p : otherwise; };
        auto vertex = [&](size_t parameter) { const float* p = materials_.vertex_parameter(m, parameter, 1); return p ? *p : 0; };
        PlanetKind p{};
        p.features = s.features;
        p.pictures[0] = picture(0), p.pictures[1] = picture(1), p.pictures[2] = picture(5);
        p.clear = pixel(0, 1), p.bright = pixel(1, 1), p.detail = pixel(2, 1), p.cycle = pixel(11, 1), p.speed = pixel(12, 0), p.scale = pixel(13, 1), p.push = pixel(14, 0);
        p.narrow = pixel(15, 1), p.boost = pixel(18, 0), p.falls = s.features & kFalls ? pixel(22, 1) : 1;
        p.slides[0] = vertex(9), p.slides[1] = vertex(10), p.wraps = vertex(21);
        const float *rim = materials_.parameter(m, 16, 3), *dark = materials_.parameter(m, 19, 3), *tint = s.features & kTint ? materials_.parameter(m, 24, 3) : nullptr;
        for (int c = 0; c < 3; c++) p.rim[c] = (rim ? rim[c] : 1) * pixel(17, 0), p.dark_rim[c] = (dark ? dark[c] : 1) * pixel(20, 0), p.tint[c] = tint ? tint[c] : 1;
        std::vector<Corner> corners(mesh.positions.size());
        for (size_t c = 0; c < corners.size(); c++) {
            std::copy_n(mesh.positions[c].data(), 3, corners[c].at), std::copy_n(mesh.normals[c].data(), 3, corners[c].normal), std::copy_n(mesh.uvs[c].data(), 2, corners[c].uv);
            if (mesh.tangents.size() == corners.size()) std::copy_n(mesh.tangents[c].data(), 3, corners[c].tangent);
        }
        p.corners = up.buffer(SDL_GPU_BUFFERUSAGE_VERTEX, corners.data(), Uint32(corners.size() * sizeof(Corner)));
        p.indices = up.buffer(SDL_GPU_BUFFERUSAGE_INDEX, mesh.indices.data(), Uint32(mesh.indices.size() * 2)), p.count = Uint32(mesh.indices.size());
        planet_kinds_.emplace(int(k), p);
    }
}

void LevelRenderer::release_planets(bool all) {
    if (all) for (const auto& [part, k] : planet_kinds_) SDL_ReleaseGPUBuffer(gpu_.device(), k.corners), SDL_ReleaseGPUBuffer(gpu_.device(), k.indices);
    for (auto* p : planet_pipeline_) if (p) SDL_ReleaseGPUGraphicsPipeline(gpu_.device(), p);
    planet_pipeline_[0] = planet_pipeline_[1] = nullptr;
}

// 1: that is what the object is, and it is drawn here.
bool LevelRenderer::follow_planet(const LiveObject& o) {
    if (!planet_kinds_.contains(int(o.first))) { planets_.erase(o.id); return false; }
    if (o.hidden) { planets_.erase(o.id); return true; }
    Planet& p = planets_[o.id];
    p.kind = int(o.first);
    std::memcpy(p.rows, o.rows, sizeof p.rows), std::memcpy(p.numbers, o.constants, sizeof p.numbers);
    return true;
}

void LevelRenderer::make_planet_pipelines(SDL_GPUSampleCount samples) {
    if (planet_kinds_.empty()) return;
    SDL_GPUShader* const vs = made_.views > 1 ? gpu_.create_shader({shaders::planet_vert_multiview_spv, sizeof shaders::planet_vert_multiview_spv, "", "", "", ""}, true, 0, 2)
                                              : gpu_.create_shader({shaders::planet_vert_spv, sizeof shaders::planet_vert_spv, "", "", "", ""}, true, 0, 2);
    SDL_GPUShader* const fs = gpu_.create_shader({shaders::planet_frag_spv, sizeof shaders::planet_frag_spv, "", "", "", ""}, false, 4, 2);
    if (!vs || !fs) fail("a shader");
    const SDL_GPUVertexBufferDescription buffer{0, sizeof(Corner), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0};
    const SDL_GPUVertexAttribute attributes[4] = {{0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 0}, {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 12},
                                                  {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 24}, {3, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, 36}};
    for (int round = 0; round < 2; round++) { // (of what is round its far side is not seen; a glow is a bowl)
        SDL_GPUColorTargetDescription target{};
        target.format = made_.color;
        target.blend_state.enable_blend = true;
        target.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE, target.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        target.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO, target.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE; // (the frame's depths are there)
        target.blend_state.color_blend_op = target.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
        SDL_GPUGraphicsPipelineCreateInfo info{};
        info.vertex_shader = vs, info.fragment_shader = fs;
        info.vertex_input_state = {&buffer, 1, attributes, 4};
        info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        info.rasterizer_state.cull_mode = round ? SDL_GPU_CULLMODE_BACK : SDL_GPU_CULLMODE_NONE;
        info.rasterizer_state.front_face = SDL_GPU_FRONTFACE_CLOCKWISE;
        info.multisample_state.sample_count = samples;
        info.depth_stencil_state.enable_depth_test = true;
        info.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_GREATER_OR_EQUAL;
        info.target_info = {&target, 1, made_.depth, true, 0, 0, 0};
#ifdef SDL_PROP_GPU_GRAPHICSPIPELINE_CREATE_VIEW_COUNT_NUMBER
        if (made_.views > 1) info.props = SDL_CreateProperties(), SDL_SetNumberProperty(info.props, SDL_PROP_GPU_GRAPHICSPIPELINE_CREATE_VIEW_COUNT_NUMBER, made_.views);
#endif
#ifdef SDL_PROP_GPU_GRAPHICSPIPELINE_CREATE_FRAGMENT_DENSITY_MAP_BOOLEAN
        if (made_.foveated && info.props) SDL_SetBooleanProperty(info.props, SDL_PROP_GPU_GRAPHICSPIPELINE_CREATE_FRAGMENT_DENSITY_MAP_BOOLEAN, true);
#endif
        planet_pipeline_[round] = SDL_CreateGPUGraphicsPipeline(gpu_.device(), &info);
        if (info.props) SDL_DestroyProperties(info.props);
        if (!planet_pipeline_[round]) fail("a pipeline");
    }
    SDL_ReleaseGPUShader(gpu_.device(), vs), SDL_ReleaseGPUShader(gpu_.device(), fs);
}

// In the frame's pass, once all that is solid is there. The views are pushed already; what is bound and pushed (slot 1) is the caller's to set again.
bool LevelRenderer::draw_planets(SDL_GPUCommandBuffer* cmd, SDL_GPURenderPass* pass, const Look& look, DrawStats& stats) {
    if (planets_.empty() || !effects.planets || !planet_pipeline_[0] || look.albedo) return false;
    // The suns, then the glows, then the planets: each before what it stands behind. (The game sorts them by their places, a metre from each other.)
    std::vector<const Planet*> all;
    for (const auto& [id, p] : planets_) all.push_back(&p);
    const auto rank = [&](const Planet* p) { const PlanetKind& k = planet_kinds_.at(p->kind); return k.features & kFalls ? 2 : k.features & kDetail ? 0 : 1; };
    std::stable_sort(all.begin(), all.end(), [&](const Planet* a, const Planet* b) {
        const auto far = [](const Planet* p) { return std::hypot(p->rows[3], p->rows[7], p->rows[11]); };
        return rank(a) != rank(b) ? rank(a) < rank(b) : far(a) > far(b);
    });
    const float now = float(shown_clock());
    for (const Planet* p : all) {
        const PlanetKind& k = planet_kinds_.at(p->kind);
        const float* const n = p->numbers; // 0: where its light is, its size; 4: the middle of the world, how bright; 8: ..., from 12 on how it flows
        if (n[7] <= 0) continue; // (black: a glow that a script has yet to light)
        struct { float row[12], from[4]; } place{};
        std::copy_n(p->rows, 12, place.row), std::copy_n(n + 4, 3, place.from), place.from[3] = n[3];
        SDL_PushGPUVertexUniformData(cmd, 1, &place, sizeof place);
        const bool lit = k.features & kFalls, flows = (k.features & kFlows) && (k.features & kDetail);
        const float* const flow = n + 12; // how long a turn, how fast, how fine, how strong
        struct { float light[4], flows[4], slides[4], rim[4], dark_rim[4], fades[4], shows[4], how[4]; } as{};
        const gr::Vec3 to = gr::normalize(gr::Vec3{n[0] - p->rows[3], n[1] - p->rows[7], n[2] - p->rows[11]});
        as.light[0] = to.x, as.light[1] = to.y, as.light[2] = to.z, as.light[3] = lit;
        if (flows) {
            const float cycle = std::max(flow[0] * k.cycle, 1e-3f), gone = flow[1] * k.speed * now;
            as.flows[0] = gone / cycle - std::floor(gone / cycle), as.flows[1] = gone / cycle + 0.5f - std::floor(gone / cycle + 0.5f);
            as.flows[2] = flow[2] * k.scale, as.flows[3] = flow[3] * k.push;
        }
        as.slides[0] = std::fmod(now * k.slides[0] * n[17], 1.0f), as.slides[1] = lit ? std::fmod(now * k.slides[1] * n[16], 1.0f) : as.slides[0], as.slides[2] = k.detail * n[18], as.slides[3] = flows;
        std::copy_n(k.rim, 3, as.rim), as.rim[3] = k.narrow;
        std::copy_n(k.dark_rim, 3, as.dark_rim);
        as.fades[0] = k.features & kWraps ? std::cos(k.wraps * n[8] + 1.57079637f) : 0, as.fades[1] = n[9] * k.falls;
        as.fades[2] = std::abs(n[11]), as.fades[3] = n[10] * k.clear;
        std::copy_n(k.tint, 3, as.shows), as.shows[3] = n[7] * k.bright * look.exposure;
        as.how[0] = k.boost, as.how[1] = look.srgb_target;
        SDL_PushGPUFragmentUniformData(cmd, 1, &as, sizeof as);
        SDL_BindGPUGraphicsPipeline(pass, planet_pipeline_[lit || (k.features & kDetail)]);
        const SDL_GPUBufferBinding corners{k.corners, 0}, indices{k.indices, 0};
        SDL_BindGPUVertexBuffers(pass, 0, &corners, 1), SDL_BindGPUIndexBuffer(pass, &indices, SDL_GPU_INDEXELEMENTSIZE_16BIT);
        const SDL_GPUTextureSamplerBinding pictures[4] = {{k.pictures[0], gpu_.sampler(false, false)}, {k.pictures[1], gpu_.sampler(false, false)}, {k.pictures[2], gpu_.sampler(false, false)}, grade()};
        SDL_BindGPUFragmentSamplers(pass, 0, pictures, 4);
        SDL_DrawGPUIndexedPrimitives(pass, k.count, 1, 0, 0, 0);
        stats.batches++, stats.instances++, stats.triangles += k.count / 3;
    }
    return true;
}

} // namespace iso
