// tour.h: B3_TOUR=<file> (tests): once a race is on screen the picture is taken from the places in the file, one after the other, in
// the renderer only (the game goes on and knows nothing of it): drawn as if the game's camera stood there. One line per place: "x y z  dx dy dz".
// B3_TOUR_SECONDS=<s> at each place (3.6). After the last place the look is switched (Device::switch_look) and all places come once
// more in the original look, unless B3_TOUR_ORIGINAL=0. Log: "[b3tour] new 3" when a place comes on screen, "[b3tour] speed new 3: .."
// with the frame times from 1.2 s after that to its end, "[b3tour] done". Not for a game somebody plays.
//
// B3_DRIVE=<file> (tests) instead: the camera drives along a path (the same lines, one per 1/60 s), again and again, once per line of
// B3_DRIVE_SETTINGS ("name<TAB>options", written to the file of B3_REMIX_LIVE), all lines B3_DRIVE_ROUNDS times (4). The first round
// only warms up. The player's car drives 4.8 m in front of the camera. Each frame goes on by one line, so that the rounds have the same frames (the boiling is what differs between
// them); a line whose name starts with "speed" goes by the clock instead. B3_DRIVE_MS=<ms>: no frame of a drive
// comes sooner than that after the one before ("speed" lines excepted), so that a recorder gets every one on a fast screen. Log: "[b3tour] drive NAME ROUND", then its speed.
#ifndef B3REPLAY_TOUR_H
#define B3REPLAY_TOUR_H

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include "capture.h"

namespace b3replay {

class Tour {
public:
    struct Place { float at[3], dir[3]; };

    Tour() {
        const char* path = std::getenv("B3_TOUR");
        if (const char* d = std::getenv("B3_DRIVE"); d && *d) path = d, drive_ = true;
        if (!path || !*path) return;
        if (std::FILE* f = std::fopen(path, "r")) {
            Place p;
            while (std::fscanf(f, "%f %f %f %f %f %f", &p.at[0], &p.at[1], &p.at[2], &p.dir[0], &p.dir[1], &p.dir[2]) == 6) places_.push_back(p);
            std::fclose(f);
        }
        if (const char* s = std::getenv("B3_TOUR_SECONDS"); s && std::atof(s) > 1.5) seconds_ = std::atof(s);
        if (const char* s = std::getenv("B3_TOUR_ORIGINAL"); s && *s == '0') passes_ = 1;
        if (drive_) {
            const char* names = std::getenv("B3_DRIVE_SETTINGS");
            std::ifstream in(names ? names : "");
            for (std::string l; std::getline(in, l);)
                if (const auto tab = l.find('\t'); tab != std::string::npos) settings_.push_back({l.substr(0, tab), l.substr(tab + 1)});
            if (const char* m = std::getenv("B3_DRIVE_MS"); m && std::atof(m) > 0) pace_ = std::atof(m);
            if (const char* r = std::getenv("B3_DRIVE_ROUNDS"); r && std::atoi(r) > 0) rounds_ = std::size_t(std::atoi(r));
            if (settings_.empty()) places_.clear();
        }
        say("%zu places", places_.size());
    }

    bool on() const { return !places_.empty() && !done_; }

    // B3_DRIVE: the player's car in front of the camera, 1.4 m lower, as the game's chase camera has it
    void bring_car(std::vector<Vehicle>& all, const Camera& cam) const {
        if (!drive_) return;
        for (Vehicle& v : all) {
            if (v.kind != VehicleKind::kRaceCar || v.player != 0) continue;
            Mat34 to = cam.m;
            float at[3] = {cam.m.r[2][0], 0, cam.m.r[2][2]};
            unit(at);
            for (int k = 0; k < 3; ++k) to.r[0][k] = k == 0 ? at[2] : k == 2 ? -at[0] : 0.0f, to.r[1][k] = k == 1 ? 1.0f : 0.0f, to.r[2][k] = at[k], to.r[3][k] = cam.m.r[3][k] + 4.8f * at[k] - (k == 1 ? 1.4f : 0.0f);
            const Mat34 move = mul(inverse_affine(v.main), to);
            v.main = mul(v.main, move);
            v.body = mul(v.body, move);
            for (Mat34& m : v.wheel) m = mul(m, move);
            for (Mat34& m : v.bit) m = mul(m, move);
            v.frustum = 2;   // (the game thinks it is out of the picture)
        }
    }

    // A race frame at `now` (ns) with the game's camera `game`: the camera of the current place. False: the game's own (not yet, or over).
    // switch_look() changes between the new and the original look
    template <class Switch>
    bool camera(std::uint64_t now, const Camera& game, Camera& out, Switch&& switch_look) {
        if (!on() || !game.valid) return false;
        if (!first_) first_ = now;
        const double t = double(now - first_) * 1e-9 - 4.0;   // the race's first four seconds: the track gets there
        if (t < 0) { last_ = now; return false; }
        if (!began_) { began_ = now; enter(); }
        const double here = double(now - began_) * 1e-9;
        if (drive_) return drive(now, here, game, out);
        if (here > 1.2 && last_) ms_.push_back(double(now - last_) * 1e-6);
        last_ = now;
        if (here >= seconds_ + (index_ == 0 ? 2.0 : 0.0)) {   // (the first place of a look has two seconds more)
            leave();
            if (++index_ == places_.size()) {
                index_ = 0;
                if (++pass_ >= passes_) { done_ = true; say("done"); return false; }
                switch_look();
            }
            began_ = now;
            enter();
        }
        place(places_[index_], game, out);
        return true;
    }

private:
    struct Setting { std::string name, options; };

    // one frame of the drive: 4 s standing at its start (the first round 6 s: new shaders), then along the path
    bool drive(std::uint64_t now, double here, const Camera& game, Camera& out) {
        const double hold = round_ == 0 ? 6.0 : 4.0;
        if (pace_ > 0 && settings_[index_].name.rfind("speed", 0) != 0) {
            std::this_thread::sleep_until(next_);
            next_ = std::chrono::steady_clock::now() + std::chrono::microseconds(std::int64_t(pace_ * 1000.0));
        }
        if (here >= 1.2 && !sent_) sent_ = true, send("\n");   // (once more: a change of the preset takes the options back that came with it)
        if (here >= hold) {
            if (step_ >= 0 && last_) ms_.push_back(double(now - last_) * 1e-6);
            step_ = settings_[index_].name.rfind("speed", 0) == 0 ? (here - hold) * 60.0 : step_ + 1.0;
        }
        last_ = now;
        if (step_ >= double(places_.size() - 1)) {
            leave();
            if (++index_ == settings_.size()) {
                index_ = 0;
                if (++round_ >= rounds_) { done_ = true; say("done"); return false; }
            }
            began_ = now;
            enter();
        }
        const double at = std::max(step_, 0.0);
        const std::size_t i = std::size_t(at);
        const float part = float(at - double(i));
        Place p = places_[i];
        const Place& q = places_[std::min(i + 1, places_.size() - 1)];
        for (int k = 0; k < 3; ++k) p.at[k] += (q.at[k] - p.at[k]) * part, p.dir[k] += (q.dir[k] - p.dir[k]) * part;
        place(p, game, out);
        return true;
    }

    static void place(const Place& p, const Camera& game, Camera& out) {
        out = game;
        float at[3] = {p.dir[0], p.dir[1], p.dir[2]};
        unit(at);
        float right[3] = {at[2], 0, -at[0]};   // (0, 1, 0) x at
        unit(right);
        const float up[3] = {at[1] * right[2] - at[2] * right[1], at[2] * right[0] - at[0] * right[2], at[0] * right[1] - at[1] * right[0]};
        for (int k = 0; k < 3; ++k) out.m.r[0][k] = right[k], out.m.r[1][k] = up[k], out.m.r[2][k] = at[k], out.m.r[3][k] = p.at[k];
    }
    static void unit(float* v) {
        const float l = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
        if (l > 0) for (int k = 0; k < 3; ++k) v[k] /= l;
    }
    template <class... A> static void say(const char* f, A... a) {
        std::printf("[b3tour] ");
        std::printf(f, a...);
        std::printf("\n");
        std::fflush(stdout);
    }
    void send(const char* end) const {
        if (const char* live = std::getenv("B3_REMIX_LIVE")) std::ofstream(live, std::ios::binary) << settings_[index_].options << "\n" << end;
    }
    const char* look() const { return pass_ == 0 ? "new" : "original"; }
    void enter() {
        ms_.clear();
        if (!drive_) { say("%s %zu", look(), index_ + 1); return; }
        step_ = -1;
        sent_ = false;
        send("");
        say("drive %s %zu", settings_[index_].name.c_str(), round_);
    }
    void leave() {
        if (ms_.empty()) return;
        std::sort(ms_.begin(), ms_.end());
        double sum = 0;
        for (double m : ms_) sum += m;
        say("speed %s %zu: %.1f fps, ms p50 %.1f p95 %.1f worst %.1f", drive_ ? settings_[index_].name.c_str() : look(), drive_ ? round_ : index_ + 1, 1000.0 * double(ms_.size()) / sum, ms_[ms_.size() / 2],
            ms_[ms_.size() * 95 / 100], ms_.back());
    }

    std::vector<Place> places_;
    std::vector<double> ms_;
    double seconds_ = 3.6;
    int passes_ = 2, pass_ = 0;
    std::size_t index_ = 0;
    std::uint64_t first_ = 0, began_ = 0, last_ = 0;
    bool done_ = false, drive_ = false, sent_ = false;
    std::vector<Setting> settings_;
    std::size_t round_ = 0, rounds_ = 4;
    double step_ = -1, pace_ = 0;
    std::chrono::steady_clock::time_point next_{};
};

}  // namespace b3replay

#endif
