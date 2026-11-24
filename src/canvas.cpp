#include <spectrogram/canvas.hpp>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <ranges> 
#include <span>

#include <TGUI/TGUI.hpp>

SpectrogramCanvas::SpectrogramCanvas(sf::Vector2u data_size, RingBuffer<float>& fft_buf)
    : m_size{data_size},
      m_frame{std::vector<float>(m_size.y)},
      m_colors{std::vector<uint8_t>(m_size.y * 4)},
      m_fft_buf{fft_buf},
      m_head{0},
      m_texture{data_size},
      m_sprite{m_texture},
      m_canvas{tgui::CanvasSFML::create({
        static_cast<float>(data_size.x),
        static_cast<float>(data_size.y)
      })}
{
    // m_texture.setSmooth(true);
    m_texture.setRepeated(true);
    m_texture.update(sf::Image(data_size, sf::Color::Black));
}

void SpectrogramCanvas::update_layout(sf::Vector2f pos, sf::Vector2f size) {
    // m_sprite.setPosition({0, 0});

    if (m_size.x > 0 && m_size.y > 0) {
        m_sprite.setScale({
            size.x / static_cast<float>(m_size.x),
            size.y / static_cast<float>(m_size.y)
        });
    }
}

void SpectrogramCanvas::draw() {
    m_canvas->clear(sf::Color::Black);
    m_canvas->draw(m_sprite);
    m_canvas->display();
}

void SpectrogramCanvas::update_plot() {
    bool advanced = false;

    for (int n = 0; n < 64 && m_fft_buf.pop_peek(std::span<float>{m_frame}, std::span<float>{}); n++) {
        color_frame();
        m_texture.update(
            m_colors.data(),
            {1, static_cast<unsigned int>(m_frame.size())},
            {m_head, 0}
        );
        m_head = (m_head + 1) % m_size.x;
        advanced = true;
    }

    if (advanced) {
        m_sprite.setTextureRect(sf::IntRect{
            {static_cast<int>(m_head), 0},
            {static_cast<int>(m_size.x), static_cast<int>(m_size.y)}
        });
    }
}

void SpectrogramCanvas::color_frame() {
    // TODO: Pass the real FF size.
    constexpr float ref = 512.f;
    constexpr float floor_db = 80.f;

    for (std::size_t i = 0; i < m_frame.size(); i++) {
        const float mag = m_frame[m_frame.size() - 1 - i];
        const float db = 20.f * std::log10(mag / ref + 1e-9f);
        const float v = std::clamp((db + floor_db) / floor_db, 0.f, 1.f);

        m_colors[4*i]     = static_cast<uint8_t>(v * 255);
        m_colors[4*i + 1] = 0;
        m_colors[4*i + 2] = 0;
        m_colors[4*i + 3] = 255;
    }
}

tgui::CanvasSFML::Ptr SpectrogramCanvas::widget() const {
    return m_canvas;
}
