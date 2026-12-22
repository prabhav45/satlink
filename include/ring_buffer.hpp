// Fixed-size FIFO queue. It never allocates memory, which matters on embedded
// devices where running out of heap in flight is not an option.
#pragma once
#include <array>
#include <cstddef>

template <typename T, std::size_t N>
class RingBuffer {
public:
    // Returns false (and stores nothing) when the buffer is full.
    bool push(const T& item) {
        if (count_ == N) return false;
        items_[(head_ + count_) % N] = item;
        ++count_;
        return true;
    }
    void pop() {
        if (count_ == 0) return;
        head_ = (head_ + 1) % N;
        --count_;
    }
    const T& front() const { return items_[head_]; }  // only valid when not empty
    T& operator[](std::size_t i) { return items_[(head_ + i) % N]; }  // 0 is the front; needs i < size()
    bool empty() const { return count_ == 0; }
    std::size_t size() const { return count_; }

private:
    std::array<T, N> items_{};
    std::size_t head_ = 0;
    std::size_t count_ = 0;
};
