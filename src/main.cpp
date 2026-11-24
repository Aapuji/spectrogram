#include <atomic>
#include <cstddef>
#include <iostream>
#include <span>
#include <thread>

#include <spectrogram/processor.hpp>
#include <spectrogram/visualizer.hpp>
#include <spectrogram/audio_capture.hpp>

struct CaptureContext {
    RingBuffer<float>* audio_buf;
    std::atomic<std::size_t> dropped{0};
};

int on_audio(void* /*output*/, void* input, unsigned int n_frames, double /*stream_time*/, unsigned int /*status*/, void* user_data) {
    auto* ctx = static_cast<CaptureContext*>(user_data);
    auto* in = static_cast<const float*>(input);
    const std::size_t pushed = ctx->audio_buf->push_batch(std::span<const float>{in, n_frames});
    if (pushed < n_frames)
        ctx->dropped.fetch_add(n_frames - pushed, std::memory_order_relaxed);
    return 0;
}

int main() {
    Config config{};

    RingBuffer<float> fft_buf{(FFT_LARGE / 2) * 32};
    RingBuffer<float> audio_buf{FFT_LARGE * 8};

    Visualizer vis{config, fft_buf};
    FFTProcessor proc{config, audio_buf, fft_buf, config.spectrogram_size};

    CaptureContext ctx{&audio_buf};
    MockAudioStream stream{};

    std::thread proc_thread{&FFTProcessor::process, &proc};
    stream.start(on_audio, &ctx);
    // std::atomic<bool> monitor_run{true};
    // std::thread monitor{[&] {
    //     std::size_t last = 0;
    //     while (monitor_run) {
    //         std::this_thread::sleep_for(std::chrono::seconds(1));
    //         const std::size_t now = ctx.dropped.load();
    //         std::cout << "dropped/s: " << (now - last)
    //                 << "  audio_buf: " << audio_buf.num_ready_to_read()
    //                 << "  fft_buf: " << fft_buf.num_ready_to_read() << '\n';
    //         last = now;
    //     }
    // }};

    vis.loop(); // blocks on main thread until window closes

    stream.stop();
    proc.pause();
    proc_thread.join();
    // monitor_run = false; 
    // monitor.join();

    std::cout << "Finished" << '\n' << "Dropped Audio Samples: " << ctx.dropped.load() << std::endl;
}
