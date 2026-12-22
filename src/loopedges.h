#pragma once
#include <algorithm>
#include <array>

// Stereo playback at 48 kHz. Hold the last 2 ms so the taper ends on the
// actual final frame, even after resampling or a drill speed change.
class LoopEdges {
    static constexpr int width = 96;
    std::array<float, 2 * (4096 + width)> buffer;
    int held = 0;
    bool atStart;
    bool emitted = false;

    void taper(int length, bool reverse) {
        for (int i = 0; i < length; ++i) {
            float t = float(i) / length;
            float gain = t * t * (3 - 2 * t);
            int index = 2 * (reverse ? held - 1 - i : i);
            buffer[index] *= gain;
            buffer[index + 1] *= gain;
        }
    }

public:
    explicit LoopEdges(bool fadeIn) : atStart(fadeIn) {}

    template<class Send>
    void push(const float* data, int frames, const Send& send) {
        while (frames > 0) {
            int take = std::min(frames, int(buffer.size()/2) - held);
            std::copy_n(data, 2 * take, buffer.data() + 2 * held);
            held += take;
            data += 2 * take;
            frames -= take;
            // Keep sends large enough for live 5 ms mixer transitions.
            if (held < width + 240) return;
            if (atStart && !emitted) taper(width, false);
            send(buffer.data(), held - width);
            emitted = true;
            std::copy_n(buffer.data() + 2 * (held - width), 2 * width, buffer.data());
            held = width;
        }
    }

    template<class Send>
    void finish(const Send& send) {
        if (!held) return;
        int length = emitted ? width : std::min(width, std::max(1, held / 4));
        if (atStart && !emitted) taper(length, false);
        taper(length, true);
        send(buffer.data(), held);
        held = 0;
    }
};
