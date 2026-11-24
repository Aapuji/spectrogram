#pragma once

#include <functional>
#include <SFML/Window.hpp>

namespace platform {
    /// @brief Maximizes the window using the native API.
    void maximize_window(sf::WindowHandle handle);

    /// @brief Calls `on_resize` callback on every size change, including mid-drag.

    /// @brief Keeps the app responsive and functional while the OS blocks the normal event loop while dragging window.
    /// @param handle Handle for the window. 
    /// @param on_resize Callback called on every size change, including mid-drag.
    /// @param on_tick Callback called as long as OS is blocking the main loop.
    void install_live_resize_hook(sf::WindowHandle handle, std::function<void()> on_resize, std::function<void()> on_tick);
    void remove_live_resize_hook(sf::WindowHandle handle);

}
