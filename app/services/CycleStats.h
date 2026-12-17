#pragma once

// Rolling window of measured inspection cycle times (trigger -> verdict).
// Header-only on purpose: the averaging rule is pure arithmetic, so it can be
// unit tested without Qt or the camera.
class CycleStats {
public:
    // Average is taken over the most recent kMaxSamples runs; the window drops
    // the oldest sample once it is full.
    static constexpr int kMaxSamples = 50;

    void push(int ms) {
        if (ms < 0) return;
        samples_[count_] = ms;
        count_ = (count_ + 1) % kMaxSamples;
        if (count_ == 0) wrapped_ = true;
    }

    void clear() {
        count_ = 0;
        wrapped_ = false;
        for (int& v : samples_) v = 0;
    }

    int count() const { return wrapped_ ? kMaxSamples : count_; }

    int last() const {
        if (count() == 0) return 0;
        const int idx = (count_ + kMaxSamples - 1) % kMaxSamples;
        return samples_[idx];
    }

    double average() const {
        const int n = count();
        if (n == 0) return 0.0;
        long long sum = 0;
        for (int i = 0; i < n; ++i) sum += samples_[i];
        return static_cast<double>(sum) / static_cast<double>(n);
    }

private:
    int samples_[kMaxSamples] = {};
    int count_ = 0;    // next write index while the window is not full
    bool wrapped_ = false;
};
