export module ring_buffer;

import std;

export namespace ring {

template <typename T, std::size_t Capacity>
    requires (Capacity > 0 && std::default_initializable<T> && std::movable<T>)
class RingBuffer {
public:
    constexpr std::size_t capacity() const noexcept { return Capacity; }
    std::size_t size() const noexcept { return count_; }
    bool empty() const noexcept { return count_ == 0; }
    bool full() const noexcept { return count_ == Capacity; }

    bool push(T value) {
        if (full()) {
            return false;
        }
        const std::size_t write_idx = (head_ + count_) % Capacity;
        storage_[write_idx] = std::move(value);
        ++count_;
        return true;
    }

    std::optional<T> pop() {
        if (empty()) {
            return std::nullopt;
        }
        T out = std::move(storage_[head_]);
        head_ = (head_ + 1) % Capacity;
        --count_;
        return out;
    }

    void clear() noexcept {
        head_ = 0;
        count_ = 0;
    }

private:
    std::array<T, Capacity> storage_{};
    std::size_t head_{0};
    std::size_t count_{0};
};

} // namespace ring
