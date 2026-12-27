// trackload.h -- the loading screen before a race while the Remix backend still loads the track's new look
// (b3gfx/extra_loading.h). The game is held then (b3r_scene_wait) and its last picture stays: without this it looks hung.
// Made of the screen's own pieces only: the two car icons drive towards LOADING, LOADING pulses, and a line under it in
// the same font, colours and shadow says what is loading. The runtime does not tell how far it is, so the cars show the
// time against the last load's (they slow down on the way and never arrive before the end). Drawn only.
//
// Copyright (c) 2026 the burnout3-native contributors. MIT (LICENSE).
#ifndef B3REPLAY_TRACKLOAD_H
#define B3REPLAY_TRACKLOAD_H

#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <string_view>
#include <vector>

#include "hud.h"

namespace b3replay {

class TrackLoad {
public:
    static constexpr std::u16string_view kLine = u"ENHANCED TRACK";
    using Textures = std::map<std::uint64_t, std::shared_ptr<const HudTexture>>;

    // How far the cars are after `s` seconds when a load usually takes `usual`: 0 .. below 1
    static float progress(double s, double usual) { return s <= 0 ? 0.0f : float(1.0 - std::exp(-2.0 * s / std::max(usual, 1.0))); }

    // The screen `hud` at `now` seconds; `loading`: the new look still loads. Any other picture comes back as it is.
    std::shared_ptr<const HudFrame> frame(const std::shared_ptr<const HudFrame>& hud, const std::shared_ptr<const HostFonts>& fonts,
                                          const Textures& textures, bool loading, double now) {
        if (!loading || !hud) {
            if (since_ >= 0 && now - since_ > 1.0) usual_ = std::clamp(now - since_, 2.0, 90.0);
            since_ = -1;
            return hud;
        }
        std::shared_ptr<HudFrame> out = build(*hud, fonts, textures, since_ < 0 ? 0.0 : now - since_, usual_);
        if (!out) return hud;
        if (since_ < 0) since_ = now;
        return out;
    }

    // Null: not the loading screen with the two cars. The game puts neighbours of one texture into one draw (all its text, for
    // example), so the pieces are found triangle by triangle, by their place.
    static std::shared_ptr<HudFrame> build(const HudFrame& in, const std::shared_ptr<const HostFonts>& fonts, const Textures& textures, double s, double usual) {
        std::vector<Word> words;                                   // LOADING: one per draw and colour (its shadow first)
        std::vector<std::pair<std::size_t, std::size_t>> cars;     // draw, a triangle's first vertex
        float left = -1e9f, right = 1e9f;                          // the cars' noses
        for (std::size_t i = 0; i < in.draws.size(); ++i) {
            const HudDraw& d = in.draws[i];
            const auto t = textures.find(d.texture);
            if (d.texture == 0 || d.video >= 0 || t == textures.end() || !t->second) continue;
            const HostFont* font = nullptr;
            if (fonts) for (const HostFont& f : fonts->fonts) if (f.raster == t->second->raster && !f.glyphs.empty()) font = &f;
            const std::size_t first = words.size();
            for (std::size_t q = 0; q + 3 <= d.tri.size(); q += 3) {
                const HudVertex* v = &d.tri[q];
                const auto [x0, x1] = std::minmax({v[0].x, v[1].x, v[2].x});
                const auto [y0, y1] = std::minmax({v[0].y, v[1].y, v[2].y});
                if (y0 < kBandTop || y1 > kBandBottom || x1 - x0 < 0.5f || y1 - y0 < 0.5f) continue;   // (flat ones: the strips' joins)
                if (font && x0 > 250 && x1 < 390) {
                    const HudVertex& c = *std::min_element(v, v + 3, [](const HudVertex& a, const HudVertex& b) { return a.y < b.y; });
                    std::size_t w = first;
                    while (w < words.size() && !std::equal(c.rgba, c.rgba + 3, words[w].top.rgba)) ++w;
                    if (w == words.size()) words.push_back({i, font, t->second.get(), x0, y0, x1, y1, c, c, {}});
                    Word& word = words[w];
                    word.x0 = std::min(word.x0, x0); word.x1 = std::max(word.x1, x1); word.y0 = std::min(word.y0, y0); word.y1 = std::max(word.y1, y1);
                    for (int k = 0; k < 3; ++k) {
                        if (v[k].y < word.top.y) word.top = v[k];
                        if (v[k].y > word.bottom.y) word.bottom = v[k];
                    }
                    word.tris.push_back(q);
                } else if (!font && x1 - x0 >= 24 && x1 - x0 <= 90 && (x1 < 260 || x0 > 380)) {
                    cars.push_back({i, q});
                    if (x1 < 260) left = std::max(left, x1); else right = std::min(right, x0);
                }
            }
        }
        if (left < 0 || right > 640 || words.empty()) return nullptr;
        auto out = std::make_shared<HudFrame>(in);
        const float p = progress(s, usual);
        const Word& top = words.back();   // (the ones before it: its shadow)
        const float way_left = std::max(0.0f, top.x0 - kNose - left) * p, way_right = std::min(0.0f, top.x1 + kNose - right) * p;
        for (const auto& [i, q] : cars) {
            HudVertex* v = &out->draws[i].tri[q];
            const float way = v[0].x < 320 ? way_left : way_right;
            for (int k = 0; k < 3; ++k) v[k].x += way;
        }
        const float pulse = 0.65f + 0.35f * float(std::cos(s * 3.6));
        std::vector<HudDraw> lines;
        for (const Word& w : words) {
            HudDraw line = in.draws[w.draw];
            if (write_line(line, w, w.x0 - top.x0, w.y0 - top.y0, top.y0, top.y1)) lines.push_back(std::move(line));
            for (const std::size_t q : w.tris)
                for (int k = 0; k < 3; ++k) { std::uint8_t& a = out->draws[w.draw].tri[q + std::size_t(k)].rgba[3]; a = std::uint8_t(std::lround(float(a) * pulse)); }
        }
        out->draws.insert(out->draws.end(), std::make_move_iterator(lines.begin()), std::make_move_iterator(lines.end()));
        return out;
    }

private:
    struct Word { std::size_t draw; const HostFont* font; const HudTexture* tex; float x0, y0, x1, y1; HudVertex top, bottom; std::vector<std::size_t> tris; };
    static constexpr float kBandTop = 366, kBandBottom = 406, kNose = 8, kShare = 0.6f, kGap = 2.5f;   // the band's rows; car to word; the line's size against LOADING's

    // `d` (the draw with LOADING, `w`) becomes the line under it, moved by (dx, dy) (the shadow's offset)
    static bool write_line(HudDraw& d, const Word& w, float dx, float dy, float y0, float y1) {
        const HostFont& f = *w.font;
        const HudTexture& t = *w.tex;
        if (t.w <= 0 || t.h <= 0 || f.scale_x <= 0 || f.scale_y <= 0) return false;
        const HostFontGlyph* cap = f.find(u'L');
        if (!cap || cap->h <= 0) return false;
        const float size = kShare * (y1 - y0) / (cap->h * f.scale_y), sx = f.scale_x * size, sy = f.scale_y * size;
        const float nu = float(t.tw) / float(t.w), nv = float(t.th) / float(t.h);
        float pen = 320.0f - 0.5f * f.width(kLine, size) + dx * kShare;
        const float y = y1 + kGap + dy * kShare - cap->oy * sy;
        d.tri.clear();
        for (const char16_t c : kLine) {
            const HostFontGlyph* g = f.find(c);
            if (!g) return false;
            if (g->u >= 0 && g->w > 0) {
                const float gx = pen + g->ox * sx, gy = y + g->oy * sy;
                const auto corner = [&](int r, int b) {
                    HudVertex v = b ? w.bottom : w.top;
                    v.x = gx + float(r) * g->w * sx; v.y = gy + float(b) * g->h * sy;
                    v.u = (g->u + float(r) * g->w) * nu; v.v = (g->v + float(b) * g->h) * nv;
                    d.tri.push_back(v);
                };
                corner(0, 0); corner(1, 0); corner(0, 1); corner(1, 0); corner(1, 1); corner(0, 1);
            }
            pen += g->advance * sx;
        }
        return !d.tri.empty();
    }

    double since_ = -1, usual_ = 8.0;
};

}  // namespace b3replay

#endif
