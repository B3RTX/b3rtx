// b3gfx_remix_fx_pictures.h -- pictures the Remix backend draws itself: a car window's cracks and its broken pane, and the
// spark. No game data. RGBA8 with the smaller sizes behind each other, ready for remixapi_TextureInfo.
#ifndef B3GFX_REMIX_FX_PICTURES_H
#define B3GFX_REMIX_FX_PICTURES_H

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace b3gfx {

struct FxPicture {
    int w = 0, h = 0, levels = 0;
    std::vector<std::uint8_t> pixels;
};

// halves the picture down to one texel; the colours are weighted by their alpha, so thin bright lines keep their colour
inline void fx_smaller_sizes(FxPicture& p) {
    p.levels = 1;
    std::size_t from = 0;
    for (int w = p.w, h = p.h; w > 1 || h > 1; ++p.levels) {
        const int nw = std::max(1, w / 2), nh = std::max(1, h / 2);
        const std::size_t to = p.pixels.size();
        p.pixels.resize(to + std::size_t(nw) * std::size_t(nh) * 4);
        for (int y = 0; y < nh; ++y)
            for (int x = 0; x < nw; ++x) {
                float c[3] = {0, 0, 0}, a = 0, plain[3] = {0, 0, 0};
                for (int k = 0; k < 4; ++k) {
                    const std::uint8_t* s = &p.pixels[from + (std::size_t(std::min(h - 1, 2 * y + k / 2)) * std::size_t(w) + std::size_t(std::min(w - 1, 2 * x + k % 2))) * 4];
                    for (int i = 0; i < 3; ++i) { c[i] += float(s[i]) * float(s[3]); plain[i] += float(s[i]); }
                    a += float(s[3]);
                }
                std::uint8_t* o = &p.pixels[to + (std::size_t(y) * std::size_t(nw) + std::size_t(x)) * 4];
                for (int i = 0; i < 3; ++i) o[i] = std::uint8_t((a > 0 ? c[i] / a : plain[i] / 4) + 0.5f);
                o[3] = std::uint8_t(a / 4 + 0.5f);
            }
        from = to;
        w = nw;
        h = nh;
    }
}

namespace fx_detail {
inline std::uint32_t scramble(std::uint32_t x) { x ^= x >> 16; x *= 0x7FEB352Du; x ^= x >> 15; x *= 0x846CA68Bu; x ^= x >> 16; return x; }
inline float unit(std::uint32_t a, std::uint32_t b = 0, std::uint32_t c = 0) { return float(scramble(a * 73856093u ^ scramble(b * 19349663u ^ scramble(c + 0x9E3779B9u))) >> 8) / 16777216.0f; }
// straight pieces between random values, -1 .. 1; `round`: how many until it starts again (0: never)
inline float wander(float x, std::uint32_t seed, std::uint32_t round = 0) {
    const float f = std::floor(x), t = x - f;
    std::uint32_t i = std::uint32_t(std::int32_t(f)), j = i + 1;
    if (round) { i %= round; j %= round; }
    return 2 * (unit(i, seed) * (1 - t) + unit(j, seed) * t) - 1;
}
// how much of a texel a line of half width `half` covers, `d` from its middle
inline float line(float d, float half, float texel) { return std::clamp((half - d) / texel + 0.5f, 0.0f, 1.0f); }
}  // namespace fx_detail

// The side of the glass pictures on the car (the remodelled windows' picture positions are metres)
inline constexpr float kGlassPictureMetres = 1.6f;
inline constexpr std::uint64_t kCrackedGlassTexture = 0x474C415353435200ull, kBrokenGlassTexture = 0x474C415353425200ull, kGlassFilmTexture = 0x474C415353464D00ull;

// The opacity of what glows. Remix's default blending multiplied its light by the opacity once more and by the colour's luminance (x 4),
// and the pictures were made for that; the backend's blending does not (rtx.wboitPhysicalBrightness, sent with a display level of 2.5,
// the reason for kGlowGain). `rgb` linear. A picture and the colour of the draw that tints it each take their own part.
inline constexpr float kGlowGain = 4.0f / 2.5f;
inline float glow_opacity(const float rgb[3], float a) { return (0.2126f * rgb[0] + 0.7152f * rgb[1] + 0.0722f * rgb[2]) * a * a; }
inline std::uint8_t glow_opacity(const std::uint8_t rgb[3], float a) {
    const float c[3] = {std::pow(rgb[0] / 255.0f, 2.2f), std::pow(rgb[1] / 255.0f, 2.2f), std::pow(rgb[2] / 255.0f, 2.2f)};
    return std::uint8_t(255.0f * std::clamp(glow_opacity(c, a), 0.0f, 1.0f) + 0.5f);
}
// Damaged glass is the real, see-through pane with its cracks on a layer of their own in front of it: a solid surface cut out by the
// picture's alpha. (Half see-through, Remix would lay it over the finished picture, on top of the smoke in front of it; painted on the glass
// itself, the cracks hardly show.) The cut leaves a texel in or out, so each smaller size gets the share of texels the full one has.
inline constexpr int kCrackCut = 128;
inline constexpr float kCrackLift = 1.004f;   // the layer is the pane's mesh this much larger: 3 to 6 mm in front of the glass
inline void keep_coverage(FxPicture& p) {
    std::size_t from = 0;
    double share = 0;
    for (int l = 0, w = p.w, h = p.h; l < p.levels; ++l, w = std::max(1, w / 2), h = std::max(1, h / 2)) {
        const std::size_t n = std::size_t(w) * std::size_t(h);
        std::size_t count[256] = {}, in = 0;
        for (std::size_t i = 0; i < n; ++i) ++count[p.pixels[from + i * 4 + 3]];
        if (l == 0) {
            for (int a = kCrackCut; a < 256; ++a) in += count[a];
            share = double(in) / double(n);
        } else {
            int cut = 255;
            for (in = count[255]; cut > 1 && double(in) < share * double(n); in += count[--cut]) {}
            for (std::size_t i = 0; i < n; ++i) {
                std::uint8_t& a = p.pixels[from + i * 4 + 3];
                a = std::uint8_t(std::min(255.0f, float(a) * float(kCrackCut) / float(cut) + 0.5f));
            }
        }
        from += n * 4;
    }
}
// The impact is at the same place in both pictures; each window's mesh is laid out round it (RemixCars::shatter). The edge of the hole
// a broken pane has there, as its distance from the impact in the direction `turn` (0 .. 1), m: picture and mesh share it
inline constexpr float kGlassImpact = 0.8f;   // m
inline float glass_hole(float turn) {
    return 0.19f * (1.0f + 0.34f * fx_detail::wander(turn * 13, 14, 13) + 0.16f * fx_detail::wander(turn * 37, 15, 37));
}
// The dull film of splinters on a cracked pane: Remix's own layer on glass (useDiffuseLayer), its alpha the opacity
inline float glass_patch(float px, float py) {
    return std::clamp(0.5f + 0.9f * std::sin(px * 11.8f + 1.7f * std::sin(py * 7.9f)) * std::sin(py * 15.7f + 1.3f * std::sin(px * 11.8f)), 0.0f, 1.0f);
}
inline FxPicture glass_film(int size) {
    FxPicture p;
    p.w = p.h = size;
    p.pixels.resize(std::size_t(size) * std::size_t(size) * 4);
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) {
            const float m = kGlassPictureMetres / float(size), px = (float(x) + 0.5f) * m, py = (float(y) + 0.5f) * m;
            const float ax = px - kGlassImpact, ay = py - kGlassImpact, middle = std::exp(-(ax * ax + ay * ay) / 0.09f);
            std::uint8_t* o = &p.pixels[(std::size_t(y) * std::size_t(size) + std::size_t(x)) * 4];
            o[0] = 214; o[1] = 226; o[2] = 230;
            o[3] = std::uint8_t(255 * std::min(0.60f, 0.12f + 0.16f * glass_patch(px, py) + 0.38f * middle) + 0.5f);
        }
    fx_smaller_sizes(p);
    return p;
}
// Safety glass after a hit, 1.6 x 1.6 m, tiling: long cracks run out from the impact, broken rings join them, and the glass
// is crushed white at the impact. `broken`: the same pane with a jagged hole knocked through it. All of the pane
// is crazed into small cells, whiter in patches, as the game shows it. The alpha is the cracks (kCrackCut).
inline FxPicture glass_picture(int size, bool broken) {
    using namespace fx_detail;
    constexpr float kPi = 3.14159265f;
    constexpr int kSpokes = 30, kRings = 11;
    struct Impact { float x, y, reach; std::uint32_t seed; };
    static constexpr Impact kImpacts[1] = {{kGlassImpact, kGlassImpact, 1.0f, 11}};   // m
    FxPicture p;
    p.w = p.h = size;
    p.pixels.resize(std::size_t(size) * std::size_t(size) * 4);
    const float texel = kGlassPictureMetres / float(size);
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) {
            const float px = (float(x) + 0.5f) * texel, py = (float(y) + 0.5f) * texel;
            const Impact* at = nullptr;
            float dx = 0, dy = 0, nearest = 1e9f;
            for (const Impact& i : kImpacts) {
                float ax = px - i.x, ay = py - i.y;
                ax -= kGlassPictureMetres * std::round(ax / kGlassPictureMetres);
                ay -= kGlassPictureMetres * std::round(ay / kGlassPictureMetres);
                const float d = std::sqrt(ax * ax + ay * ay) / i.reach;
                if (d < nearest) { nearest = d; at = &i; dx = ax; dy = ay; }
            }
            const float r = std::max(1e-4f, std::sqrt(dx * dx + dy * dy)), turn = std::atan2(dy, dx) / (2 * kPi) + 0.5f;
            // the nearest long crack, and the piece of glass between two of them
            float across = 1e9f, bright = 0;
            int piece = 0;
            float after = 1e9f;
            for (int k = 0; k < kSpokes; ++k) {
                const std::uint32_t id = at->seed * 100u + std::uint32_t(k);
                const float crooked = 0.007f * wander(r * 9.0f, id) + 0.0012f * wander(r * 40.0f, id + 7);
                float d = turn - ((float(k) + 0.7f * unit(id, 1)) / kSpokes + crooked);
                d -= std::floor(d);
                if (d < after) { after = d; piece = k; }
                const float side = std::min(d, 1 - d) * 2 * kPi * r;
                const float from = k % 2 ? 0.10f * unit(id, 2) : 0.0f, to = (0.35f + 0.75f * unit(id, 3)) * at->reach;   // (every other one starts further out)
                const float s = side + std::max(0.0f, from - r) + std::max(0.0f, r - to);
                if (s < across) { across = s; bright = 0.60f + 0.40f * unit(id, std::uint32_t(r * 14.0f), 5); }
            }
            float crack = bright * line(across, 0.0036f + 0.0034f * std::exp(-r * 6), texel);
            // the rings: each piece has its own, straight like a chord, some left out
            const float chord = r * (1.0f + 0.5f * (after * kSpokes - 0.5f) * (unit(at->seed, std::uint32_t(piece), 9) - 0.5f));
            for (int k = 0; k < kRings; ++k) {
                const std::uint32_t id = at->seed * 1000u + std::uint32_t(piece * kRings + k);
                if (unit(id, 21) < 0.05f + 0.055f * float(k)) continue;
                const float ring = 0.022f * std::pow(1.42f, float(k)) * (0.90f + 0.20f * unit(id, 22)) * at->reach;
                crack = std::max(crack, (0.45f + 0.45f * unit(id, 23)) * line(std::fabs(chord - ring), 0.0030f, texel));
            }
            // splinters: the edges of small cells round the impact, fewer further out
            const float cell = 0.018f + 0.05f * r * (0.65f + 0.7f * glass_patch(py, px));   // (uneven, or the sizes change along a circle)
            const float grid = std::exp2(std::round(std::log2(std::max(4.0f, kGlassPictureMetres / cell))));   // (whole cells on a side)
            const float gx = px / kGlassPictureMetres * grid, gy = py / kGlassPictureMetres * grid;
            float f1 = 9, f2 = 9;
            for (int j = -1; j <= 1; ++j)
                for (int i = -1; i <= 1; ++i) {
                    const float cx = std::floor(gx) + float(i), cy = std::floor(gy) + float(j);
                    const std::uint32_t ix = std::uint32_t(std::int32_t(cx + grid)) % std::uint32_t(grid), iy = std::uint32_t(std::int32_t(cy + grid)) % std::uint32_t(grid);
                    const float ex = cx + unit(ix, iy, 31) - gx, ey = cy + unit(ix, iy, 32) - gy, d = std::sqrt(ex * ex + ey * ey);
                    if (d < f1) { f2 = f1; f1 = d; } else if (d < f2) f2 = d;
                }
            const float splinter = line((f2 - f1) * 0.5f * kGlassPictureMetres / grid, 0.0021f, texel);
            const float patch = glass_patch(px, py);
            crack = std::max(crack, splinter * std::max(0.60f + 0.35f * patch, std::clamp(0.95f - r / (0.20f * at->reach), 0.0f, 0.80f)));
            // crushed glass: white crumbs, thick at the impact or round the hole
            const float past = broken ? std::max(0.0f, r - glass_hole(turn)) : r;
            const float crumb = unit(std::uint32_t(px / 0.0055f), std::uint32_t(py / 0.0055f), 51), thick = std::exp(-past * past / (broken ? 0.0016f : 0.0064f));
            const float crushed = crumb < 0.85f * thick ? 1.0f : 0.0f;
            float white = std::max(crack, 0.95f * crushed);
            std::uint8_t* o = &p.pixels[(std::size_t(y) * std::size_t(size) + std::size_t(x)) * 4];
            // the hole
            const float edge = glass_hole(turn);
            const float in = broken ? std::clamp((r - edge) / texel + 0.5f, 0.0f, 1.0f) : 1.0f;
            if (broken) white = std::max(white, line(std::fabs(r - edge), 0.0060f, texel));
            static constexpr float kWhite[3] = {232, 240, 242};
            for (int k = 0; k < 3; ++k) o[k] = std::uint8_t(kWhite[k] * (0.80f + 0.20f * std::min(1.0f, white)) + 0.5f);
            o[3] = std::uint8_t(255 * in * std::min(1.0f, 1.3f * white) + 0.5f);
        }
    fx_smaller_sizes(p);
    keep_coverage(p);
    return p;
}

// What burning metal looks like from white-hot (1) through yellow and orange to a dull red (0)
inline void spark_heat(float heat, std::uint8_t out[3]) {
    static constexpr float kRgb[5][3] = {{150, 16, 0}, {235, 62, 2}, {255, 128, 10}, {255, 205, 80}, {255, 246, 212}};
    const float h = std::clamp(heat, 0.0f, 1.0f) * 4;
    const int k = std::min(3, int(h));
    for (int c = 0; c < 3; ++c) out[c] = std::uint8_t(kRgb[k][c] + (kRgb[k + 1][c] - kRgb[k][c]) * (h - float(k)) + 0.5f);
}
// A spark's streak, its head at the lower edge: a thin white-hot thread that cools towards its tail, burns unevenly, breaks into beads at the
// end and throws a few flecks to the side. `variant`: each its own
inline FxPicture streak_picture(int variant) {
    using namespace fx_detail;
    const std::uint32_t id = 700u + std::uint32_t(variant) * 13u;
    FxPicture p;
    p.w = 64;
    p.h = 256;
    p.pixels.resize(std::size_t(p.w) * std::size_t(p.h) * 4);
    struct Fleck { float t, u, slope, len; } fleck[5];
    for (std::uint32_t k = 0; k < 5; ++k) {
        const float side = unit(id, k, 1) < 0.5f ? -1.0f : 1.0f;
        fleck[k] = {0.06f + 0.55f * unit(id, k, 2), side * 0.12f, side * (2.5f + 4.0f * unit(id, k, 3)), 0.05f + 0.09f * unit(id, k, 4)};
    }
    for (int y = 0; y < p.h; ++y)
        for (int x = 0; x < p.w; ++x) {
            const float t = 1.0f - (float(y) + 0.5f) / float(p.h), u = (float(x) + 0.5f) / float(p.w) * 2 - 1;
            const float mid = 0.10f * wander(t * 5, id) * std::min(1.0f, t * 4), burn = 0.5f + 0.5f * wander(t * 17, id + 1);
            const float wide = 0.46f * std::min(1.0f, std::sqrt(t * 26)) * std::pow(1 - t, 0.55f) * (0.72f + 0.42f * burn);
            const float off = std::fabs(u - mid) / std::max(wide, 0.02f);
            float light = std::clamp((1 - off) * 2.4f, 0.0f, 1.0f), heat = 0.96f - 0.44f * off * off - 0.75f * std::sqrt(t) * std::min(1.0f, t * 6) + 0.16f * (burn - 0.5f);
            light *= 1 - std::clamp((t - 0.55f) * 3.2f, 0.0f, 1.0f) * std::clamp(1.5f - 2.4f * (0.5f + 0.5f * wander(t * 31, id + 2)), 0.0f, 1.0f);   // (the beads)
            for (const Fleck& f : fleck) {
                const float a = (t - f.t) / f.len;
                if (a < 0 || a > 1) continue;
                const float l = std::clamp((0.075f * (1 - 0.7f * a) - std::fabs(u - mid - f.u - f.slope * (t - f.t))) * 30, 0.0f, 1.0f) * (1 - a);
                if (l > light) { light = l; heat = 0.85f - 0.45f * a; }
            }
            std::uint8_t* o = &p.pixels[(std::size_t(y) * std::size_t(p.w) + std::size_t(x)) * 4];
            spark_heat(heat, o);
            o[3] = glow_opacity(o, std::sqrt(light * std::min(1.0f, 3.0f * (1 - t))));
        }
    fx_smaller_sizes(p);
    return p;
}
// A spark that bursts: a small star of threads of uneven length, some of them forked
inline FxPicture burst_picture(int variant) {
    using namespace fx_detail;
    const std::uint32_t id = 900u + std::uint32_t(variant) * 17u;
    constexpr int kRays = 11;
    FxPicture p;
    p.w = p.h = 128;
    p.pixels.resize(std::size_t(p.w) * std::size_t(p.h) * 4);
    for (int y = 0; y < p.h; ++y)
        for (int x = 0; x < p.w; ++x) {
            const float px = (float(x) + 0.5f) / 64 - 1, py = (float(y) + 0.5f) / 64 - 1, r = std::sqrt(px * px + py * py);
            float light = std::clamp(1.4f - r * 11, 0.0f, 1.0f), heat = 1;
            for (std::uint32_t k = 0; k < kRays * 2; ++k) {
                const bool fork = k >= kRays;
                const std::uint32_t ray = k % kRays;
                if (fork && unit(id, ray, 5) < 0.45f) continue;
                const float a = 6.2831853f * (float(ray) + 0.9f * unit(id, ray, 1)) / kRays, len = 0.35f + 0.6f * unit(id, ray, 2), start = fork ? len * 0.45f : 0.0f;
                const float b = fork ? a + (unit(id, ray, 6) < 0.5f ? -0.7f : 0.7f) : a, sx = std::cos(a) * start, sy = std::sin(a) * start, reach = fork ? len * 0.4f : len;
                const float along = (px - sx) * std::cos(b) + (py - sy) * std::sin(b), across = std::fabs((py - sy) * std::cos(b) - (px - sx) * std::sin(b));
                if (along < 0 || along > reach) continue;
                const float q = along / reach, l = std::clamp((0.034f * (1 - 0.75f * q) - across) * 40, 0.0f, 1.0f) * (1 - q * q);
                if (l > light) { light = l; heat = 1 - 0.55f * (start + along) / len; }
            }
            std::uint8_t* o = &p.pixels[(std::size_t(y) * std::size_t(p.w) + std::size_t(x)) * 4];
            spark_heat(heat, o);
            o[3] = glow_opacity(o, std::sqrt(light));
        }
    fx_smaller_sizes(p);
    return p;
}

// Scraped paint, 1 x 1 m, tiling: bare metal in long scratches along x, scuffed patches and chips. The alpha says how early a place is
// bared: the car's vertices carry the damage as their alpha, and what the product leaves at kCrackCut or more is drawn. So the marks grow with the damage.
inline constexpr std::uint64_t kScratchTexture = 0x4341525343520000ull;
inline FxPicture scratch_picture(int size) {
    using namespace fx_detail;
    FxPicture p;
    p.w = p.h = size;
    p.pixels.resize(std::size_t(size) * std::size_t(size) * 4);
    std::vector<float> bare(std::size_t(size) * std::size_t(size), 0.0f);
    const auto spot = [&](int x, int y) -> float& { return bare[std::size_t((y % size + size) % size) * std::size_t(size) + std::size_t((x % size + size) % size)]; };
    // smooth noise that tiles, `nx` x `ny` cells
    const auto noise = [](float u, float v, std::uint32_t nx, std::uint32_t ny, std::uint32_t seed) {
        const float x = u * float(nx), y = v * float(ny), fx = x - std::floor(x), fy = y - std::floor(y), sx = fx * fx * (3 - 2 * fx), sy = fy * fy * (3 - 2 * fy);
        const std::uint32_t ix = std::uint32_t(x), iy = std::uint32_t(y);
        const auto at = [&](std::uint32_t i, std::uint32_t j) { return unit(i % nx, j % ny, seed); };
        return (at(ix, iy) * (1 - sx) + at(ix + 1, iy) * sx) * (1 - sy) + (at(ix, iy + 1) * (1 - sx) + at(ix + 1, iy + 1) * sx) * sy;
    };
    // scuffs: ragged patches, streaky along x
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) {
            const float u = (float(x) + 0.5f) / float(size), v = (float(y) + 0.5f) / float(size);
            const float patch = 0.65f * noise(u, v, 4, 7, 61) + 0.35f * noise(u, v, 11, 23, 62), streak = 0.6f * noise(u, v, 13, 210, 63) + 0.4f * noise(u, v, 40, 420, 64);
            const float chip = noise(u, v, 70, 80, 65) * noise(u, v, 9, 9, 66);
            spot(x, y) = std::max(std::clamp((patch - 0.46f) * 2.6f, 0.0f, 1.0f) * (0.35f + 1.0f * streak), chip > 0.62f ? 0.55f + (chip - 0.62f) * 2 : 0.0f);
        }
    // scratches: bundles of nearly parallel lines, each with its own depth, thinning out at both ends
    for (std::uint32_t b = 0; b < 26; ++b) {
        const float bx = unit(b, 71), by = unit(b, 72), slope = (unit(b, 73) - 0.5f) * 0.28f, depth = 0.55f + 0.45f * unit(b, 74);
        const std::uint32_t lines = 4 + std::uint32_t(16 * unit(b, 75));
        for (std::uint32_t k = 0; k < lines; ++k) {
            const float len = (0.10f + 0.55f * unit(b, k, 81)) * float(size), x0 = (bx + 0.12f * unit(b, k, 82)) * float(size);
            const float y0 = (by + 0.09f * (unit(b, k, 83) - 0.5f)) * float(size), own = slope + 0.03f * (unit(b, k, 84) - 0.5f);
            const float half = (0.35f + 1.5f * unit(b, k, 85) * unit(b, k, 86)) * float(size) / 1024, deep = depth * (0.6f + 0.4f * unit(b, k, 87));
            for (int i = 0; i < int(len); ++i) {
                const float q = float(i) / len, yy = y0 + own * float(i) + 1.5f * wander(q * 6, b * 100 + k), w = half * std::min(1.0f, 6 * std::min(q, 1 - q));
                for (int j = -3; j <= 3; ++j) {
                    float& o = spot(int(x0) + i, int(std::floor(yy)) + j);
                    o = std::max(o, deep * line(std::fabs(std::floor(yy) + float(j) + 0.5f - yy), w, 1.0f));
                }
            }
        }
    }
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) {
            const float u = (float(x) + 0.5f) / float(size), v = (float(y) + 0.5f) / float(size), b = std::min(1.0f, spot(x, y));
            const float grain = 0.75f + 0.35f * noise(u, v, 30, 512, 67), primer = std::clamp((0.80f - b) * 5, 0.0f, 1.0f);   // (the shallow rims show the primer)
            std::uint8_t* o = &p.pixels[(std::size_t(y) * std::size_t(size) + std::size_t(x)) * 4];
            static constexpr float kMetal[3] = {176, 178, 182}, kPrimer[3] = {120, 118, 114};
            for (int c = 0; c < 3; ++c) o[c] = std::uint8_t(std::min(255.0f, (kMetal[c] + (kPrimer[c] - kMetal[c]) * primer) * grain));
            o[3] = std::uint8_t(255 * b + 0.5f);
        }
    fx_smaller_sizes(p);
    keep_coverage(p);
    return p;
}

}  // namespace b3gfx

#endif
