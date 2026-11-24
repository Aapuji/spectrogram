#pragma once

#include <atomic>
#include <cstddef>
#include <span>
#include <type_traits>
#include <vector>

#ifdef __cpp_lib_hardware_interference_size
    inline constexpr std::size_t CACHE_LINE = std::hardware_destructive_interference_size;
#else
    inline constexpr std::size_t CACHE_LINE = 64;
#endif

template <typename T>
// requires std::is_trivially_copyable_v<T>
class RingBuffer {
    // static_assert(std::is_trivially_copyable_v<T>, "T must be trivially copyable");
private:
    const std::size_t m_capacity;
    std::vector<T> m_data;
    alignas(CACHE_LINE) std::atomic<std::size_t> m_read = 0;
    alignas(CACHE_LINE) std::atomic<std::size_t> m_write = 0;
public:
    /// @brief Creates `RingBuffer` with given `capacity`, which must be a power of two and cannot change after construction.
    explicit RingBuffer(std::size_t capacity)
        : m_capacity{std::bit_ceil(capacity)},
          m_data(std::vector<T>(m_capacity))
    {}

    /// @brief Will attempt to push the value to the buffer at the write pointer. If it is full, it returns false.
    /// @param t Item to be pushed.
    /// @return True if pushed, false if not. Only advances if returned true.
    /// Should only be called in the producer thread.
    bool push(T&& t) {
        const auto w = m_write.load(std::memory_order_relaxed);
        const auto r = m_read.load(std::memory_order_acquire);
        
        // If full
        if (w - r == m_capacity)
            return false;
        
        m_data[w & (m_capacity - 1)] = std::move(t);
        m_write.store(w + 1, std::memory_order_release);
        return true;
    }
    
    /// @brief Pushes as many items as it can.
    std::size_t push_batch(std::span<const T> batch) {
        const auto w = m_write.load(std::memory_order_relaxed);
        const auto r = m_read.load(std::memory_order_acquire);

        const auto num_write = std::min(batch.size(), m_capacity - (w - r));
        if (num_write == 0)
            return 0;
        
        for (std::size_t i = 0; i < num_write; i++)
            m_data[(w + i) & (m_capacity - 1)] = batch[i];
        
        m_write.store(w + num_write, std::memory_order_release);
        return num_write;
    }

    /// @brief Will attempt to pop the value at the read pointer. If it is empty, it returns false.
    /// @param t Popped value.
    /// @return True if popped, false if not. Only advances and modifies `t` if true.
    bool pop(T& t) {
        const auto r = m_read.load(std::memory_order_relaxed);
        const auto w = m_write.load(std::memory_order_acquire);

        // If empty
        if (r == w)
            return false;
        
        t = std::move(m_data[r & (m_capacity - 1)]);
        m_read.store(r + 1, std::memory_order_release);
        return true;
    }

    /// @brief Pop elements to fill first buffer, then peek elements to fill second buffer. Fails if cannot fill both buffers.
    /// @param pop_dest Destination for elements that will be consumed
    /// @param peek_dest Destination for elements to look ahead without consuming
    /// @return True only if both pop and peek specifications could be entirely fulfilled.
    bool pop_peek(std::span<T> pop_dest, std::span<T> peek_dest) {
        const auto r = m_read.load(std::memory_order_relaxed);
        const auto w = m_write.load(std::memory_order_acquire);

        if (w - r < pop_dest.size() + peek_dest.size())
            return false;
        
        for (std::size_t i = 0; i < pop_dest.size(); i++)
            pop_dest[i] = m_data[(r + i) & (m_capacity - 1)];
        for (std::size_t i = 0; i < peek_dest.size(); i++)
            peek_dest[i] = m_data[(r + pop_dest.size() + i) & (m_capacity - 1)];
        
        m_read.store(r + pop_dest.size(), std::memory_order_release);
        return true;
    }

    /// @brief Gives number of elements available to read. Should be called by the consumer thread.
    std::size_t num_ready_to_read() const {
        const auto r = m_read.load(std::memory_order_relaxed);
        const auto w = m_write.load(std::memory_order_acquire);

        return w - r;
    }

    /// @brief Gives the amount of space is available to write. Should be called by the producer thread.
    std::size_t free_space() const {
        const auto w = m_write.load(std::memory_order_relaxed);
        const auto r = m_read.load(std::memory_order_acquire);
        return m_capacity - (w - r);
    }
};
