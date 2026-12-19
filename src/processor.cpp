#include <spectrogram/processor.hpp>

#include <algorithm>
#include <complex>
#include <iterator>
#include <numbers>
#include <span>
#include <thread>
#include <vector>

FFTProcessor::FFTProcessor(const Config& config, RingBuffer<float>& audio_buf, RingBuffer<float>& fft_buf, int sample_size)
    : m_current_plan{[&]{
        switch (config.spectrogram_size) {
            case FFT_SMALL: return &m_plans[0];
            case FFT_MEDIUM: return &m_plans[1];
            case FFT_LARGE: return &m_plans[2];
            default: exit(1);
        }
      }()},
      m_n{config.spectrogram_size},
      m_audio_buf{audio_buf},
      m_hop{m_n * config.hop_size / 100},
      m_sample_size{sample_size},
      m_in{(float *) fftwf_malloc(sizeof(float) * FFT_LARGE)},
      m_out{(fftwf_complex *) fftwf_alloc_complex(FFT_LARGE / 2 + 1)},
      m_mags(FFT_LARGE / 2),
      m_fft_buf{fft_buf}
{
    m_windowing.resize(m_n);
    for (int i = 0; i < m_n; i++)
        m_windowing[i] = 0.5f * (1.f - std::cos(2.f * std::numbers::pi_v<float> * i / m_n));

}

FFTProcessor::~FFTProcessor() {
    for (auto& plan : m_plans)
        fftwf_destroy_plan(plan);
    
    fftwf_free(m_in);
    fftwf_free(m_out);
}

bool FFTProcessor::process_sample() {
    const std::size_t out_n = size_out();
    if (m_fft_buf.free_space() < out_n)
        return false; // GUI hasn't caught up, leave audio in buffer
    
    std::span<float> pop(m_in, m_hop);
    std::span<float> peek(m_in + m_hop, m_n - m_hop);
    if (!m_audio_buf.pop_peek(pop, peek))
        return false; // not enough audio yet

    for (int i = 0; i < m_n; i++)
        m_in[i] *= m_windowing[i]; 

    fftwf_execute_dft_r2c(*m_current_plan, m_in, m_out);
    
    const auto* out = reinterpret_cast<const std::complex<float>*>(m_out);
    for (std::size_t i = 0; i < out_n; i++)
        m_mags[i] = std::abs(out[i]);

    m_fft_buf.push_batch(std::span<const float>{m_mags.data(), out_n});
    return true;
}

void FFTProcessor::process() {
    while (m_running) {
        while (m_running && process_sample()) {}
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
}

void FFTProcessor::pause() {
    m_running = false;
}

void FFTProcessor::resume() {
    m_running = true;
}

int FFTProcessor::size_out() const {
    return m_n / 2;
}
