#pragma once

#include <algorithm>
#include <cstdint>
#include <span>

namespace aspose::imaging::detail {

class RandomAccessInput {
public:
    virtual void read_at(std::uint64_t offset, std::span<std::uint8_t> output) = 0;
protected:
    ~RandomAccessInput() = default;
};

// Non-owning window into memory or a seekable input. Slicing never reads the payload.
class Bytes {
public:
    Bytes() = default;
    Bytes(std::span<const std::uint8_t> memory) noexcept
        : memory_(memory.data()), length_(memory.size()) {}
    Bytes(RandomAccessInput& input, std::uint64_t length) noexcept
        : input_(&input), length_(length) {}

    std::uint64_t size() const noexcept { return length_; }
    bool empty() const noexcept { return length_ == 0; }

    Bytes subspan(std::uint64_t offset, std::uint64_t count) const noexcept {
        auto view = *this;
        view.start_ += offset;
        view.length_ = count;
        return view;
    }
    Bytes subspan(std::uint64_t offset) const noexcept { return subspan(offset, length_ - offset); }
    Bytes first(std::uint64_t count) const noexcept { return subspan(0, count); }

    // Callers have checked that the entire field fits inside this window.
    void read(std::uint64_t offset, std::span<std::uint8_t> output) const {
        if (output.empty()) return;
        if (input_) input_->read_at(start_ + offset, output);
        else std::copy_n(memory_ + (start_ + offset), output.size(), output.begin());
    }
    std::uint8_t operator[](std::uint64_t offset) const {
        if (!input_) return memory_[start_ + offset];
        std::uint8_t value;
        input_->read_at(start_ + offset, {&value, 1});
        return value;
    }
    std::uint8_t front() const { return (*this)[0]; }

private:
    const std::uint8_t* memory_ = nullptr;
    RandomAccessInput* input_ = nullptr;
    std::uint64_t start_ = 0;
    std::uint64_t length_ = 0;
};

} // namespace aspose::imaging::detail
