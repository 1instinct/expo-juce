#pragma once

// Pure C++ (no Objective-C): the engine's output for native code that records or streams it.
// GraphPlayer writes every device block on the audio thread, after the graph and before the test
// tone (what the device plays from the engine); one reader on any other thread copies it out with
// the host time of its first frame, so it can be lined up with video or other media on the same
// clock. Included by ExpoJuceAudioEngine.mm (behind the C API in ExpoJuceOutputTap.h) and by the
// offline harness (test/harness, case `tap`).
//
// A single-producer, single-consumer ring of interleaved stereo float frames (mono output is
// duplicated, channels past the second are left out). The audio thread never locks or allocates:
// the ring is allocated by the first open() on the reader's side and kept for the tap's life,
// closing only stops the writes. When the reader falls more than the ring behind, the writer drops
// whole blocks and flags an overrun; the reader's next read() discards what is left and resumes at
// the newest block, so every frame it returns has a correct time (a gap, never a shift).
//
// Times: each written block records (index of its first frame, host time of that frame, in
// nanoseconds) under a seqlock; a read's first frame is timed from the newest such anchor, which is
// exact because no frame is ever dropped between an anchor and the frames a read returns. The host
// time is the device's render time stamp for the block when it gives one (JUCE's
// AudioIODeviceCallbackContext::hostTimeNs: on iOS mach_absolute_time in nanoseconds), else
// std::chrono::steady_clock (the same clock on Apple platforms). It does not include the output
// latency.

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <memory>

class OutputTap {
public:
    static constexpr int kChannels = 2;
    // 2^18 frames: about 5.5 s at 48 kHz, 2.7 s at 96 kHz (2 MiB of floats).
    static constexpr uint64_t kCapacityFrames = uint64_t(1) << 18;

    // read() results besides a frame count.
    static constexpr int kClosed = -1;        // not open
    static constexpr int kFormatChanged = -2; // the device restarted at another rate: close, open again

    struct Stats {
        uint64_t framesWritten;
        uint64_t framesDropped; // dropped because the reader was more than the ring behind
        uint64_t overruns;      // times the reader found an overrun and skipped ahead
    };

    OutputTap() = default;
    OutputTap(const OutputTap&) = delete;
    OutputTap& operator=(const OutputTap&) = delete;

    // ── Reader side (any thread but the audio thread; one reader at a time) ──

    // Starts taking frames. The ring is allocated on the first open (here, never on the audio
    // thread) and reused after. Frames from before the open are never returned. Returns the
    // sample rate the frames will have (the device's, or the last one it had).
    double open() {
        if (buffer.load(std::memory_order_acquire) == nullptr) {
            storage = std::make_unique<float[]>(kCapacityFrames * kChannels);
            std::fill_n(storage.get(), kCapacityFrames * kChannels, 0.0f);
            buffer.store(storage.get(), std::memory_order_release);
        }
        overrun.store(false, std::memory_order_relaxed);
        openRate = sampleRate.load(std::memory_order_acquire);
        readIndex.store(writeIndex.load(std::memory_order_acquire), std::memory_order_release);
        isOpenFlag.store(true, std::memory_order_release);
        return openRate;
    }

    // Stops taking frames (the ring stays allocated for the next open).
    void close() { isOpenFlag.store(false, std::memory_order_release); }

    bool isOpen() const { return isOpenFlag.load(std::memory_order_acquire); }

    // Copies up to `maxFrames` frames (interleaved L R) into `out`, oldest first, and sets
    // `hostTimeNs` to the host time of the first one. Returns the number copied (0 when none are
    // waiting, or after an overrun skipped ahead), kClosed, or kFormatChanged.
    int read(float* out, int maxFrames, uint64_t* hostTimeNs) {
        if (!isOpenFlag.load(std::memory_order_acquire)) return kClosed;
        if (sampleRate.load(std::memory_order_acquire) != openRate) return kFormatChanged;
        const float* ring = buffer.load(std::memory_order_acquire);
        if (ring == nullptr || out == nullptr || maxFrames <= 0) return 0;
        if (overrun.exchange(false, std::memory_order_acq_rel)) {
            // What is left precedes the dropped blocks: skip it, resume at the next block written.
            readIndex.store(writeIndex.load(std::memory_order_acquire), std::memory_order_release);
            overrunCount.fetch_add(1, std::memory_order_relaxed);
            return 0;
        }
        const uint64_t w = writeIndex.load(std::memory_order_acquire);
        const uint64_t r = readIndex.load(std::memory_order_relaxed);
        const uint64_t n = std::min<uint64_t>(w - r, (uint64_t)maxFrames);
        if (n == 0) return 0;
        for (uint64_t i = 0; i < n; ++i) {
            const uint64_t slot = ((r + i) & (kCapacityFrames - 1)) * kChannels;
            out[i * kChannels] = ring[slot];
            out[i * kChannels + 1] = ring[slot + 1];
        }
        if (hostTimeNs != nullptr) {
            uint64_t anchorFrame = 0, anchorNs = 0;
            readAnchor(anchorFrame, anchorNs);
            const double seconds = ((double)(int64_t)(r - anchorFrame)) / openRate;
            *hostTimeNs = (uint64_t)((int64_t)anchorNs + (int64_t)std::llround(seconds * 1e9));
        }
        readIndex.store(r + n, std::memory_order_release);
        return (int)n;
    }

    Stats stats() const {
        return { framesWritten.load(std::memory_order_relaxed), framesDropped.load(std::memory_order_relaxed),
                 overrunCount.load(std::memory_order_relaxed) };
    }

    // ── Device side ──

    // Called before the device starts (with the device's callback lock held, so no write runs
    // concurrently). A rate other than the one a reader opened at ends that reading (kFormatChanged).
    void setSampleRate(double rate) {
        if (rate > 0.0) sampleRate.store(rate, std::memory_order_release);
    }

    double getSampleRate() const { return sampleRate.load(std::memory_order_acquire); }

    // Audio thread: one device block. `hostTimeNs`: the block's first frame (0 = take the clock now).
    void write(const float* const* channels, int numChannels, int numSamples, uint64_t hostTimeNs) {
        if (numSamples <= 0 || !isOpenFlag.load(std::memory_order_acquire)) return;
        float* ring = buffer.load(std::memory_order_acquire);
        if (ring == nullptr) return;
        const uint64_t n = (uint64_t)numSamples;
        const uint64_t w = writeIndex.load(std::memory_order_relaxed);
        const uint64_t r = readIndex.load(std::memory_order_acquire);
        if (w - r + n > kCapacityFrames) {
            overrun.store(true, std::memory_order_release);
            framesDropped.fetch_add(n, std::memory_order_relaxed);
            return;
        }
        const float* l = numChannels > 0 ? channels[0] : nullptr;
        const float* rr = numChannels > 1 ? channels[1] : nullptr;
        if (rr == nullptr) rr = l;
        for (uint64_t i = 0; i < n; ++i) {
            const uint64_t slot = ((w + i) & (kCapacityFrames - 1)) * kChannels;
            const float a = l != nullptr ? l[i] : 0.0f;
            const float b = rr != nullptr ? rr[i] : 0.0f;
            ring[slot] = std::isfinite(a) ? a : 0.0f;
            ring[slot + 1] = std::isfinite(b) ? b : 0.0f;
        }
        writeAnchor(w, hostTimeNs != 0 ? hostTimeNs : steadyNowNs());
        writeIndex.store(w + n, std::memory_order_release);
        framesWritten.fetch_add(n, std::memory_order_relaxed);
    }

    static uint64_t steadyNowNs() {
        return (uint64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
    }

private:
    // Seqlock: the writer makes the sequence odd, stores, makes it even; a reader retries until it
    // reads the same even sequence before and after.
    void writeAnchor(uint64_t frame, uint64_t ns) {
        const uint32_t s = anchorSeq.load(std::memory_order_relaxed);
        anchorSeq.store(s + 1, std::memory_order_relaxed);
        std::atomic_thread_fence(std::memory_order_release);
        anchorFrame.store(frame, std::memory_order_relaxed);
        anchorNs.store(ns, std::memory_order_relaxed);
        anchorSeq.store(s + 2, std::memory_order_release);
    }

    void readAnchor(uint64_t& frame, uint64_t& ns) const {
        for (;;) {
            const uint32_t s1 = anchorSeq.load(std::memory_order_acquire);
            if (s1 & 1u) continue;
            frame = anchorFrame.load(std::memory_order_relaxed);
            ns = anchorNs.load(std::memory_order_relaxed);
            std::atomic_thread_fence(std::memory_order_acquire);
            if (anchorSeq.load(std::memory_order_relaxed) == s1) return;
        }
    }

    std::unique_ptr<float[]> storage;           // reader side only
    std::atomic<float*> buffer{nullptr};
    std::atomic<bool> isOpenFlag{false};
    std::atomic<bool> overrun{false};
    std::atomic<uint64_t> writeIndex{0};        // frames written since construction (writer)
    std::atomic<uint64_t> readIndex{0};         // frames consumed (reader)
    std::atomic<double> sampleRate{48000.0};
    double openRate = 48000.0;                  // reader side only
    std::atomic<uint32_t> anchorSeq{0};
    std::atomic<uint64_t> anchorFrame{0};
    std::atomic<uint64_t> anchorNs{0};
    std::atomic<uint64_t> framesWritten{0};
    std::atomic<uint64_t> framesDropped{0};
    std::atomic<uint64_t> overrunCount{0};
};
