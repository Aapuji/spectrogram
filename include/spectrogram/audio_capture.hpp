#pragma once

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <thread>
#include <vector>

using AudioCallback = int (*)(
    void* output_buffer,
    void* input_buffer,
    unsigned int n_frames,
    double stream_time,
    unsigned int status,
    void* user_data
);

class TestSignal {
public:
    explicit TestSignal(double sample_rate) : m_sr{sample_rate} {}

    float next() {
        // Triangle wave in [0, 1] with period `period_s`
        const double t = static_cast<double>(m_n++) / m_sr;
        const double u = std::fmod(t, period_s) / period_s;
        const double tri = u < 0.5 ? 2.0 * u : 2.0 * (1.0 - u);

        const double f = lo_hz + (hi_hz - lo_hz) * tri;

        // Accumulate phase so frequency changes stay continuous
        m_phase += two_pi * f / m_sr;
        if (m_phase >= two_pi)
            m_phase -= two_pi;

        return static_cast<float>(0.5 * std::sin(m_phase));
    }

private:
    static constexpr double two_pi   = 2.0 * std::numbers::pi;
    static constexpr double period_s = 2.0;     // one full up-and-down zigzag
    static constexpr double lo_hz    = 1000.0;
    static constexpr double hi_hz    = 6000.0;

    double m_sr;
    std::uint64_t m_n = 0;
    double m_phase = 0.0;
};

struct Params {
    unsigned int sample_rate = 44100;
    unsigned int buffer_frames = 256;
};

class MockAudioStream {
private:
    Params m_p;
    TestSignal m_signal;
    std::vector<float> m_buf;
    std::atomic<bool> m_stop = true;
    std::thread m_thread;

    void run(AudioCallback cb, void* user_data) {
        using clock = std::chrono::steady_clock;

        const auto period = std::chrono::duration_cast<clock::duration>(
            std::chrono::duration<double>(static_cast<double>(m_p.buffer_frames) / m_p.sample_rate)
        );

        auto next = clock::now();
        std::uint64_t frames_sent = 0;

        while (!m_stop) {
            for (auto& s : m_buf)
                s = m_signal.next();
            
            const double stream_time = static_cast<double>(frames_sent) / m_p.sample_rate;
            if (cb(nullptr, m_buf.data(), m_p.buffer_frames, stream_time, 0, user_data) != 0)
                break;
            frames_sent += m_p.buffer_frames;

            next += period;
            std::this_thread::sleep_until(next);
        }
    }
public:
    explicit MockAudioStream(Params p = {})
        : m_p{p},
          m_signal{static_cast<double>(p.sample_rate)},
          m_buf(m_p.buffer_frames)
    {}

    ~MockAudioStream() {
        stop();
    }

    MockAudioStream(const MockAudioStream&) = delete;
    MockAudioStream& operator=(const MockAudioStream) = delete;

    void start(AudioCallback cb, void* user_data) {
        stop();
        m_stop = false;
        m_thread = std::thread([this, cb, user_data] { run(cb, user_data); });
    }

    void stop() {
        m_stop = true;
        if (m_thread.joinable())
            m_thread.join();
    }

    unsigned int sample_rate() const {
        return m_p.sample_rate;
    }
};
