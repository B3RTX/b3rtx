// b3gfx_remix_particles.h -- how the Remix backend draws the game's smoke, dust, pieces, glass, fire and explosions
// (FrameParams::particles) as Remix's own particles: the pictures, and one or more looks for each kind. The lifetimes, sizes, colours and
// gravity follow the game's own table (CB3ParticleArray::maStandardParams); drag, turbulence and bouncing are ours. No game data.
#ifndef B3GFX_REMIX_PARTICLES_H
#define B3GFX_REMIX_PARTICLES_H

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "b3gfx_remix_fx_pictures.h"

namespace b3gfx {

enum class PuffPicture : std::uint8_t { kSmoke, kPieces, kGrit, kShards, kFire, kCount };
inline constexpr int kPuffSheet = 4;   // a picture holds 4 x 4 different ones
inline constexpr std::uint64_t kPuffTexture = 0x5055464600000000ull;

struct PuffLook {
    std::uint8_t kind;           // FrameParams::Particle::kind
    PuffPicture picture;
    bool glows;                  // adds its light to the picture; else it is lit
    float strength;              // the glow's
    float life;                  // seconds
    float middle;                // when the middle size and colour are reached, a share of the life
    float size[3];               // metres across at birth, in the middle and at the end
    std::uint8_t colour[3][4];   // the same for the colour and the alpha, as the game's bytes
    float gravity;               // m/s2, up is positive
    float drag;                  // 1/s
    float spin;                  // turns a second at most
    float turbulence;            // m/s2
    float bounce;                // the speed kept when it hits something; below 0 it passes through
    float amount;                // Remix particles for each of the game's
    bool sure;                   // so few that each must be seen
};

inline constexpr PuffLook kPuffLooks[] = {
    // pieces of cars and of things along the road
    {0, PuffPicture::kPieces, false, 0, 2.5f, 0.80f, {0.22f, 0.22f, 0.22f}, {{96, 96, 96, 255}, {96, 96, 96, 255}, {96, 96, 96, 0}}, -12, 0.1f, 2.5f, 0, 0.30f, 1, false},
    {1, PuffPicture::kPieces, false, 0, 2.5f, 0.80f, {0.22f, 0.22f, 0.22f}, {{96, 96, 96, 255}, {96, 96, 96, 255}, {96, 96, 96, 0}}, -12, 0.1f, 2.5f, 0, 0.30f, 1, false},
    // gravel and snow thrown up by the wheels
    {2, PuffPicture::kGrit, false, 0, 0.6f, 0.60f, {0.45f, 0.65f, 0.80f}, {{192, 176, 144, 255}, {192, 176, 144, 255}, {192, 176, 144, 0}}, -20, 0, 1.0f, 0, -1, 1, false},
    {3, PuffPicture::kSmoke, false, 0, 0.7f, 0.10f, {0.40f, 0.90f, 2.60f}, {{255, 255, 255, 60}, {255, 255, 255, 140}, {255, 255, 255, 0}}, -4.9f, 1.0f, 0.2f, 0, -1, 1, false},
    // window and lamp glass
    {4, PuffPicture::kShards, false, 0, 3.0f, 0.85f, {0.20f, 0.20f, 0.20f}, {{235, 248, 250, 215}, {235, 248, 250, 215}, {235, 248, 250, 0}}, -9.8f, 0.1f, 3.0f, 0, 0.25f, 1.5f, false},
    {5, PuffPicture::kShards, false, 0, 3.0f, 0.85f, {0.14f, 0.14f, 0.14f}, {{255, 100, 25, 200}, {255, 100, 25, 200}, {255, 100, 25, 0}}, -9.8f, 0.1f, 3.0f, 0, 0.25f, 1, false},
    // steam, tyre smoke, dust, dirt, spray and exhaust
    {6, PuffPicture::kSmoke, false, 0, 4.0f, 0.10f, {0.60f, 1.10f, 3.20f}, {{236, 236, 236, 0}, {240, 240, 240, 66}, {255, 255, 255, 0}}, 0.8f, 0.6f, 0.08f, 0.8f, -1, 1, false},
    {7, PuffPicture::kSmoke, false, 0, 0.6f, 0.10f, {0.40f, 0.50f, 1.20f}, {{255, 255, 255, 0}, {255, 255, 255, 190}, {255, 255, 255, 0}}, 0.1f, 0.5f, 0.2f, 0, -1, 1, false},
    {8, PuffPicture::kSmoke, false, 0, 3.0f, 0.07f, {0.40f, 0.95f, 3.80f}, {{235, 235, 235, 0}, {238, 238, 238, 84}, {245, 240, 240, 0}}, 0.35f, 0.8f, 0.10f, 0.8f, -1, 1, false},
    {9, PuffPicture::kSmoke, false, 0, 0.9f, 0.20f, {1.50f, 2.80f, 4.20f}, {{255, 255, 255, 0}, {255, 255, 255, 66}, {255, 255, 255, 0}}, 0.1f, 0.5f, 0.15f, 0, -1, 1, false},
    {10, PuffPicture::kSmoke, false, 0, 5.0f, 0.10f, {0.60f, 3.60f, 8.50f}, {{228, 218, 198, 6}, {228, 218, 198, 44}, {235, 228, 212, 0}}, 0.1f, 0.7f, 0.06f, 0.6f, -1, 1, false},
    {11, PuffPicture::kSmoke, false, 0, 1.4f, 0.07f, {0.65f, 2.30f, 4.00f}, {{140, 125, 75, 60}, {150, 140, 100, 92}, {190, 165, 125, 0}}, -1.0f, 0.8f, 0.15f, 0.5f, -1, 1, false},
    {12, PuffPicture::kSmoke, false, 0, 2.0f, 0.07f, {0.70f, 1.30f, 4.00f}, {{192, 180, 172, 0}, {192, 176, 170, 84}, {200, 185, 180, 0}}, 0.1f, 0.8f, 0.10f, 0.5f, -1, 1, false},
    {13, PuffPicture::kSmoke, false, 0, 1.2f, 0.12f, {0.10f, 0.22f, 0.40f}, {{168, 176, 184, 0}, {168, 176, 184, 80}, {168, 176, 184, 0}}, 0.28f, 0.8f, 0.2f, 0.3f, -1, 1, false},
    // explosions: grey, orange turning to soot, fire, soot turning to grey, the fireball and the flash
    {14, PuffPicture::kSmoke, false, 0, 2.2f, 0.07f, {1.00f, 3.00f, 4.20f}, {{200, 200, 200, 16}, {190, 190, 190, 220}, {200, 200, 200, 0}}, 1.2f, 1.0f, 0.10f, 1.0f, -1, 1, false},
    {15, PuffPicture::kSmoke, false, 0, 3.0f, 0.25f, {0.30f, 1.90f, 4.00f}, {{70, 50, 36, 220}, {52, 40, 32, 170}, {60, 56, 52, 0}}, 1.6f, 0.9f, 0.10f, 1.2f, -1, 1, false},
    {15, PuffPicture::kFire, true, 0.8f, 0.7f, 0.25f, {0.30f, 1.10f, 1.60f}, {{255, 245, 190, 255}, {255, 150, 60, 200}, {140, 30, 8, 0}}, 1.6f, 0.9f, 0.3f, 1.2f, -1, 1, false},
    {16, PuffPicture::kFire, true, 0.8f, 1.1f, 0.14f, {0.15f, 0.95f, 0.80f}, {{255, 240, 200, 255}, {255, 160, 72, 230}, {150, 24, 8, 0}}, 2.8f, 0.6f, 0.3f, 1.5f, -1, 1, false},
    {17, PuffPicture::kSmoke, false, 0, 2.2f, 0.30f, {0.30f, 1.60f, 3.40f}, {{24, 22, 20, 235}, {60, 58, 56, 170}, {150, 148, 146, 0}}, 1.4f, 0.9f, 0.10f, 1.0f, -1, 1, false},
    {18, PuffPicture::kSmoke, false, 0, 1.4f, 0.25f, {0.30f, 1.90f, 3.60f}, {{70, 50, 36, 220}, {52, 40, 32, 150}, {60, 56, 52, 0}}, 1.6f, 0.9f, 0.15f, 1.0f, -1, 1, false},
    {18, PuffPicture::kFire, true, 0.8f, 0.5f, 0.25f, {0.30f, 1.20f, 1.70f}, {{255, 245, 190, 255}, {255, 150, 60, 200}, {140, 30, 8, 0}}, 1.6f, 0.9f, 0.3f, 1.0f, -1, 1, false},
    {19, PuffPicture::kFire, true, 0.8f, 0.6f, 0.10f, {0.30f, 2.30f, 2.00f}, {{255, 240, 200, 255}, {255, 145, 66, 220}, {150, 24, 8, 0}}, 4.2f, 0.6f, 0.3f, 1.5f, -1, 1, false},
    {20, PuffPicture::kSmoke, false, 0, 1.4f, 0.20f, {0.50f, 2.50f, 4.00f}, {{24, 22, 20, 235}, {64, 60, 58, 170}, {150, 148, 146, 0}}, 1.2f, 0.9f, 0.15f, 1.0f, -1, 1, false},
    {21, PuffPicture::kFire, true, 1.2f, 1.2f, 0.20f, {2.20f, 4.20f, 3.80f}, {{255, 250, 220, 200}, {255, 185, 95, 255}, {150, 30, 6, 0}}, 2.0f, 0.5f, 0.15f, 1.5f, -1, 1, true},
    // (the ball of fire under a crashing car: the game adds it to the picture, orange at birth and dying down fast)
    {22, PuffPicture::kFire, true, 0.9f, 1.4f, 0.25f, {1.60f, 2.60f, 4.00f}, {{255, 205, 120, 235}, {255, 135, 50, 170}, {110, 32, 8, 0}}, 1.2f, 0.6f, 0.15f, 1.2f, -1, 1, true},
    {23, PuffPicture::kSmoke, true, 2.0f, 0.15f, 0.20f, {7.00f, 3.50f, 1.50f}, {{255, 250, 235, 160}, {255, 235, 190, 90}, {255, 200, 120, 0}}, 0, 0, 0, 0, -1, 1, true},
    // the crash's small chips: dark, light and grey
    {24, PuffPicture::kPieces, false, 0, 1.8f, 0.80f, {0.09f, 0.09f, 0.09f}, {{58, 46, 38, 255}, {58, 46, 38, 255}, {58, 46, 38, 0}}, -14.7f, 0.1f, 4.0f, 0, 0.35f, 1, false},
    {25, PuffPicture::kPieces, false, 0, 1.5f, 0.80f, {0.06f, 0.06f, 0.06f}, {{215, 215, 215, 255}, {215, 215, 215, 255}, {215, 215, 215, 0}}, -24.5f, 0.1f, 4.0f, 0, 0.35f, 1, false},
    {26, PuffPicture::kPieces, false, 0, 1.5f, 0.80f, {0.10f, 0.10f, 0.10f}, {{120, 120, 124, 255}, {120, 120, 124, 255}, {120, 120, 124, 0}}, -24.5f, 0.1f, 4.0f, 0, 0.35f, 1, false},
};
inline constexpr int kPuffLookCount = int(sizeof kPuffLooks / sizeof kPuffLooks[0]);

// How much a new particle of a kind lights its surroundings (0: it does not), and for how long
struct FireGlow { float power, seconds; };
inline constexpr FireGlow fire_glow(std::uint8_t kind) {
    return kind == 23 ? FireGlow{4.0f, 0.2f} : kind == 21 ? FireGlow{2.5f, 1.1f} : kind == 22 ? FireGlow{1.0f, 0.6f} : kind == 19 ? FireGlow{1.0f, 0.5f} : kind == 16 ? FireGlow{0.6f, 0.8f}
         : kind == 15 || kind == 18 ? FireGlow{0.5f, 0.4f} : FireGlow{0.0f, 0.0f};
}

inline constexpr int kPuffKeys = 16;
// a look's size (metres) and colour (0..1, linear) at each of kPuffKeys evenly spaced times of its life
inline void puff_curve(const PuffLook& l, float size[kPuffKeys], float colour[kPuffKeys][4]) {
    for (int k = 0; k < kPuffKeys; ++k) {
        const float t = float(k) / float(kPuffKeys - 1);
        const int a = t < l.middle ? 0 : 1;
        const float u = a == 0 ? t / l.middle : (t - l.middle) / (1.0f - l.middle);
        size[k] = l.size[a] + (l.size[a + 1] - l.size[a]) * u;
        for (int c = 0; c < 4; ++c) {
            const float v = (float(l.colour[a][c]) + (float(l.colour[a + 1][c]) - float(l.colour[a][c])) * u) / 255.0f;
            colour[k][c] = c < 3 ? std::pow(v, 2.2f) : v;
        }
    }
}

namespace fx_detail {
inline float smooth_noise(float x, float y, std::uint32_t seed) {
    const float fx = std::floor(x), fy = std::floor(y);
    float u = x - fx, v = y - fy;
    u = u * u * (3 - 2 * u);
    v = v * v * (3 - 2 * v);
    const std::uint32_t i = std::uint32_t(std::int32_t(fx)), j = std::uint32_t(std::int32_t(fy));
    const float a = unit(i, j, seed), b = unit(i + 1, j, seed), c = unit(i, j + 1, seed), d = unit(i + 1, j + 1, seed);
    return (a + (b - a) * u) * (1 - v) + (c + (d - c) * u) * v;
}
// several sizes of noise on top of each other, about 0 .. 1
inline float cloud(float x, float y, std::uint32_t seed, int sizes) {
    float sum = 0, all = 0, a = 1;
    for (int k = 0; k < sizes; ++k, a *= 0.55f, x *= 2.03f, y *= 2.03f) { sum += a * smooth_noise(x, y, seed + std::uint32_t(k)); all += a; }
    return sum / all;
}
// how far inside a piece's outline (-: outside), the outline 1 at most: a crooked shape with `corners` straight sides
inline float piece(float x, float y, std::uint32_t seed, int corners) {
    float in = 1e9f;
    for (int k = 0; k < corners; ++k) {
        const float w = 6.2831853f * (float(k) + 0.7f * unit(seed, std::uint32_t(k), 1)) / float(corners);
        in = std::min(in, 0.45f + 0.5f * unit(seed, std::uint32_t(k), 2) - (x * std::cos(w) + y * std::sin(w)));
    }
    return in;
}
}  // namespace fx_detail

// One of the pictures: 4 x 4 different puffs, pieces, handfuls of grit, handfuls of glass or tongues of fire. Every one fades out before
// its cell ends, so the smaller sizes do not mix neighbours.
inline FxPicture puff_picture(PuffPicture what, int cell = 128) {
    using namespace fx_detail;
    FxPicture p;
    p.w = p.h = cell * kPuffSheet;
    p.pixels.resize(std::size_t(p.w) * std::size_t(p.h) * 4);
    const float texel = 2.0f / float(cell);
    for (int n = 0; n < kPuffSheet * kPuffSheet; ++n) {
        const std::uint32_t seed = 977u * (std::uint32_t(n) + 1) + 131071u * std::uint32_t(what);
        for (int y = 0; y < cell; ++y)
            for (int x = 0; x < cell; ++x) {
                const float u = (float(x) + 0.5f) * texel - 1, v = (float(y) + 0.5f) * texel - 1, r = std::sqrt(u * u + v * v);
                float rgb[3] = {1, 1, 1}, a = 0;
                const auto smoothstep = [](float lo, float hi, float t) { t = std::clamp((t - lo) / (hi - lo), 0.0f, 1.0f); return t * t * (3 - 2 * t); };
                if (what == PuffPicture::kSmoke) {
                    const float thick = cloud(u * 2.2f + 9, v * 2.2f + 9, seed, 5), fine = cloud(u * 5 + 40, v * 5 + 40, seed + 50, 4);
                    a = smoothstep(0, 0.75f, 1.30f - 1.15f * r - 0.80f * (1 - thick)) * smoothstep(0, 0.15f, 0.97f - r) * (0.75f + 0.25f * fine);
                    for (float& c : rgb) c = 0.80f + 0.20f * smoothstep(0.3f, 0.7f, fine);
                } else if (what == PuffPicture::kFire) {
                    const float wx = u + 0.35f * (cloud(u * 2 + 7, v * 2 + 7, seed + 9, 3) - 0.5f), wy = v + 0.35f * (cloud(u * 2 + 70, v * 2 + 7, seed + 19, 3) - 0.5f);
                    const float lick = 1 - std::fabs(2 * cloud(wx * 2.6f + 9, wy * 2.6f + 9, seed, 5) - 1);   // (bright ridges)
                    const float heat = std::clamp(1.25f * lick * lick - 1.05f * r * r, 0.0f, 1.0f) * smoothstep(0, 0.2f, 0.96f - r);
                    a = smoothstep(0.02f, 0.60f, heat);
                    rgb[0] = 1; rgb[1] = 0.45f + 0.55f * smoothstep(0.1f, 0.8f, heat); rgb[2] = 0.15f + 0.75f * smoothstep(0.35f, 1.0f, heat);
                } else if (what == PuffPicture::kPieces) {
                    const float in = piece(u * 1.1f, v * 1.1f, seed, 4 + n % 4);
                    a = std::clamp(in / (1.5f * texel) + 0.5f, 0.0f, 1.0f) * smoothstep(0, 0.04f, 0.98f - r);
                    const float slope = 0.5f + 0.5f * std::sin(6.28f * unit(seed, 5) + 2.5f * u + 1.5f * v);
                    const float c = (0.55f + 0.35f * slope) * (0.8f + 0.2f * cloud(u * 6 + 9, v * 6 + 9, seed, 3)) + (in < 0.05f ? 0.04f : 0.0f);
                    for (float& i : rgb) i = std::min(c, 1.0f);
                } else {   // a handful of small ones
                    const bool glass = what == PuffPicture::kShards;
                    const int count = glass ? 5 : 14;
                    for (int k = 0; k < count; ++k) {
                        const std::uint32_t id = seed * 31u + std::uint32_t(k);
                        const float away = (glass ? 0.58f : 0.76f) * std::sqrt(unit(id, 1)), w = 6.2831853f * unit(id, 2), big = glass ? 0.16f + 0.14f * unit(id, 3) : 0.04f + 0.10f * unit(id, 3);
                        const float px = (u - away * std::cos(w)) / big, py = (v - away * std::sin(w)) / big;
                        if (px * px + py * py > 2.5f) continue;
                        const float in = piece(px, py, id, glass ? 3 + k % 2 : 5);
                        const float cover = std::clamp(in * big / (1.5f * texel) + 0.5f, 0.0f, 1.0f);
                        if (cover <= 0) continue;
                        const float edge = glass ? smoothstep(0.30f, 0.0f, in) : 0, face = 0.5f + 0.5f * unit(id, 4);
                        const float own = cover * (glass ? 0.30f + 0.35f * face * (unit(id, 6) > 0.5f ? 1.0f : 0.3f) + 0.55f * edge : 1.0f);
                        if (own <= a) continue;
                        a = std::min(own, 1.0f);
                        for (float& i : rgb) i = glass ? 0.75f + 0.25f * std::max(edge, face) : face;
                    }
                }
                std::uint8_t* o = &p.pixels[(std::size_t((n / kPuffSheet) * cell + y) * std::size_t(p.w) + std::size_t((n % kPuffSheet) * cell + x)) * 4];
                for (int c = 0; c < 3; ++c) o[c] = std::uint8_t(255 * std::clamp(rgb[c], 0.0f, 1.0f) + 0.5f);
                o[3] = what == PuffPicture::kFire ? glow_opacity(o, a) : std::uint8_t(255 * std::clamp(a, 0.0f, 1.0f) + 0.5f);
            }
    }
    fx_smaller_sizes(p);
    return p;
}

}  // namespace b3gfx

#endif
