#pragma once

#include <fftw3.h>

#include "common.hpp"
#include "config.hpp"
#include "frame.hpp"
#include "ring_buffer.hpp"

class FFTProcessor {
private:
    const std::array<fftwf_plan, 3> m_plans = [&]{
        float dummy_in[1];
        fftwf_complex dummy_out[1];

        return std::array<fftwf_plan, 3>{
            fftwf_plan_dft_r2c_1d(FFT_SMALL, dummy_in, dummy_out, FFTW_ESTIMATE),
            fftwf_plan_dft_r2c_1d(FFT_MEDIUM, dummy_in, dummy_out, FFTW_ESTIMATE),
            fftwf_plan_dft_r2c_1d(FFT_LARGE, dummy_in, dummy_out, FFTW_ESTIMATE)
        };
    }();

    const fftwf_plan *m_current_plan;
    int m_n;

    RingBuffer<float>& m_audio_buf;
    int m_hop; // NOTE: Is size, must be set when m_n is changed
    int m_sample_size;
    float* const m_in;
    fftwf_complex* const m_out; // size = N/2 + 1
    std::vector<float> m_mags;
    std::vector<float> m_windowing;

    RingBuffer<float>& m_fft_buf;

    std::atomic<bool> m_running = true;

    /// @brief Processes next sample from audio ring buffer and pushes it to the FFT ring buffer. The size of the sample should be `m_n`.
    bool process_sample();
public:
    FFTProcessor(const Config& config, RingBuffer<float>& audio_buf, RingBuffer<float>& fft_buf, int sample_size);
    ~FFTProcessor();

    FFTProcessor(const FFTProcessor&) = delete;
    FFTProcessor& operator=(const FFTProcessor&) = delete;

    FFTProcessor(FFTProcessor&&) = delete;
    FFTProcessor& operator=(FFTProcessor&&) = delete;
    
    /// @brief Keeps processing samples as long as there are enough samples to process, else it 
    void process();
    
    void pause();
    void resume();
    int size_out() const;
};
