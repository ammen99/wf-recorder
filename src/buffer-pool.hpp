#pragma once

#include <array>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <atomic>
#include <type_traits>

class buffer_pool_buf
{
public:
    bool ready_capture() const
    {
        return released;
    }

    bool ready_encode() const
    {
        return available;
    }

    std::atomic<bool> released{true}; // if the buffer can be used to store new pending frames
    std::atomic<bool> available{false}; // if the buffer can be used to feed the encoder
};

template <class T, int N>
class buffer_pool
{
public:
    static_assert(std::is_base_of<buffer_pool_buf, T>::value, "T must be subclass of buffer_pool_buf");

    buffer_pool()
    {
        for (size_t i = 0; i < bufs_size; ++i) {
            bufs[i] = new T;
        }
    }

    ~buffer_pool()
    {
        for (size_t i = 0; i < N; ++i) {
            delete bufs[i];
        }
    }

    size_t size() const
    {
        return N;
    }

    const T* at(size_t i) const
    {
        return bufs[i];
    }

    T& capture()
    {
        std::lock_guard<std::mutex> lock(mutex);
        return *bufs[capture_idx];
    }

    T& encode()
    {
        std::lock_guard<std::mutex> lock(mutex);
        return *bufs[encode_idx];
    }

    bool wait_for_capture(const std::atomic<bool>& stop)
    {
        std::unique_lock<std::mutex> lock(mutex);
        while (!bufs[capture_idx]->ready_capture() && !stop.load(std::memory_order_relaxed)) {
            capture_cv.wait_for(lock, std::chrono::milliseconds(50));
        }
        return !stop.load(std::memory_order_relaxed);
    }

    bool wait_for_encode(const std::atomic<bool>& stop)
    {
        std::unique_lock<std::mutex> lock(mutex);
        while (!bufs[encode_idx]->ready_encode() && !stop.load(std::memory_order_relaxed)) {
            encode_cv.wait_for(lock, std::chrono::milliseconds(50));
        }
        return !stop.load(std::memory_order_relaxed);
    }

    void notify_all()
    {
        {
            std::lock_guard<std::mutex> lock(mutex);
        }
        capture_cv.notify_all();
        encode_cv.notify_all();
    }

    // Signal that the current capture buffer has been successfully obtained
    // from the compositor and select the next buffer to capture in.
    T& next_capture()
    {
        T* next_buf;
        {
            std::lock_guard<std::mutex> lock(mutex);
            bufs[capture_idx]->released = false;
            bufs[capture_idx]->available = true;
            size_t next = (capture_idx + 1) % bufs_size;
            if (!bufs[next]->ready_capture() && bufs_size < N) {
                bufs_size++;
                next = (capture_idx + 1) % bufs_size;
                for (size_t i = N - 1; i > next; --i) {
                    bufs[i] = bufs[i - 1];
                    if (encode_idx == i - 1) {
                        encode_idx = i;
                    }
                }
                bufs[next] = new T;
            }
            capture_idx = next;
            next_buf = bufs[capture_idx];
        }
        encode_cv.notify_one();
        return *next_buf;
    }

    // Signal that the encode buffer has been submitted for encoding
    // and select the next buffer for encoding.
    T& next_encode()
    {
        T* next_buf;
        {
            std::lock_guard<std::mutex> lock(mutex);
            bufs[encode_idx]->available = false;
            bufs[encode_idx]->released = true;
            encode_idx = (encode_idx + 1) % bufs_size;
            next_buf = bufs[encode_idx];
        }
        capture_cv.notify_one();
        return *next_buf;
    }

private:
    std::mutex mutex;
    std::condition_variable capture_cv;
    std::condition_variable encode_cv;
    std::array<T*, N> bufs{};
    size_t bufs_size = 2;
    size_t capture_idx = 0;
    size_t encode_idx = 0;
};
