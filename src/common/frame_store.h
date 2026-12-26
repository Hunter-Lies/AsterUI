#pragma once

#include "common/clock.h"

#include <atomic>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <vector>

namespace asterui {

// Latest software frame produced in-process by the CEF render handler
// (OnPaint) and consumed by the Present-side compositor. Replaces the
// cross-process shared-memory mapping used by the old Host architecture.
class FrameStore {
public:
    // Timing carried from the frame producer to the renderer (latency probe).
    struct Timing {
        double publishMs = 0;     // Publish() copy time.
        double inputStartMs = 0;  // WndProc receive time of the input answered by this frame (0 = none).
        double inputCefMs = 0;    // CEF UI thread dispatch time of that input.
    };

    // Counts every OnPaint publish across all browsers (frame pacing probe).
    inline static std::atomic<uint64_t> publishCounter{0};

    void Reset(uint32_t width, uint32_t height) {
        std::lock_guard<std::mutex> lock(mutex_);
        width_ = width;
        height_ = height;
        sequence_ = 0;
        pixels_.clear();
        publishInputStartMs_ = 0;
        publishInputCefMs_ = 0;
        lastInputStartMs_ = 0;
        lastInputCefMs_ = 0;
    }

    // CEF UI thread, when an input command is dispatched to the browser.
    void NoteInput(double inputStartMs, double cefMs) {
        std::lock_guard<std::mutex> lock(mutex_);
        lastInputStartMs_ = inputStartMs;
        lastInputCefMs_ = cefMs;
    }

    // GPU path (OnAcceleratedPaint does not go through Publish): takes the
    // pending input timing noted since the last accelerated paint.
    bool TakePendingInput(double& inputStartMs, double& inputCefMs) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (lastInputStartMs_ <= 0) {
            return false;
        }
        inputStartMs = lastInputStartMs_;
        inputCefMs = lastInputCefMs_;
        lastInputStartMs_ = 0;
        lastInputCefMs_ = 0;
        return true;
    }

    // CEF UI thread. Copies BGRA pixels (top-left origin).
    void Publish(uint32_t width, uint32_t height, const uint8_t* pixels, int stride) {
        if (!pixels || width == 0 || height == 0 || stride < static_cast<int>(width * 4)) {
            return;
        }
        const double now = NowMs();
        std::lock_guard<std::mutex> lock(mutex_);
        if (width_ != width || height_ != height ||
            pixels_.size() != static_cast<size_t>(width) * height * 4) {
            width_ = width;
            height_ = height;
            pixels_.resize(static_cast<size_t>(width) * height * 4);
        }
        const size_t rowBytes = static_cast<size_t>(width) * 4;
        if (stride == static_cast<int>(rowBytes)) {
            std::memcpy(pixels_.data(), pixels, rowBytes * height);
        } else {
            for (uint32_t row = 0; row < height; ++row) {
                std::memcpy(
                    pixels_.data() + static_cast<size_t>(row) * rowBytes,
                    pixels + static_cast<size_t>(row) * stride,
                    rowBytes);
            }
        }
        ++sequence_;
        publishCounter.fetch_add(1, std::memory_order_relaxed);
        publishMs_ = now;
        if (lastInputStartMs_ > 0) {
            // This paint is the first one after the input: attach it until the
            // renderer consumes a frame (later paints without new input keep it).
            publishInputStartMs_ = lastInputStartMs_;
            publishInputCefMs_ = lastInputCefMs_;
            lastInputStartMs_ = 0;
            lastInputCefMs_ = 0;
        }
    }

    bool HasNew(uint64_t lastSequence) {
        std::lock_guard<std::mutex> lock(mutex_);
        return sequence_ != 0 && sequence_ != lastSequence;
    }

    // Render thread. Calls |copy| with a stable view of the newest frame when
    // its sequence differs from |lastSequence|. The sequence is only advanced
    // if |copy| returns true so a failed upload is retried next frame.
    template <typename Copy>
    bool Consume(uint64_t& lastSequence, Copy&& copy) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (sequence_ == 0 || sequence_ == lastSequence || pixels_.empty()) {
            return false;
        }
        const uint64_t current = sequence_;
        if (!copy(
                width_,
                height_,
                static_cast<int>(width_ * 4),
                pixels_.data(),
                Timing{publishMs_, publishInputStartMs_, publishInputCefMs_})) {
            return false;
        }
        lastSequence = current;
        publishInputStartMs_ = 0;
        publishInputCefMs_ = 0;
        return true;
    }

private:
    std::mutex mutex_;
    uint32_t width_ = 0;
    uint32_t height_ = 0;
    uint64_t sequence_ = 0;
    std::vector<uint8_t> pixels_;
    double publishMs_ = 0;
    double publishInputStartMs_ = 0;
    double publishInputCefMs_ = 0;
    double lastInputStartMs_ = 0;
    double lastInputCefMs_ = 0;
};

}  // namespace asterui
