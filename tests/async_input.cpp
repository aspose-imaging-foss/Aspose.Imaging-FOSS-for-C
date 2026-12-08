#include <aspose/imaging/async_input.hpp>

#include <algorithm>
#include <chrono>
#include <functional>
#include <sstream>
#include <stdexcept>
#include <system_error>
#include <thread>

namespace {
using namespace aspose::imaging;
using namespace std::chrono_literals;

void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

template<class T>
void expect_cancelled(std::future<T> result) {
    try { (void)result.get(); }
    catch (const std::system_error& e) {
        if (e.code() == std::errc::operation_canceled) return;
        throw;
    }
    throw std::runtime_error("Expected cancelled operation");
}

struct Input : std::stringbuf {
    Input(std::string data, bool seekable)
        : std::stringbuf(std::move(data), std::ios::in), seekable(seekable) {}

    std::istream stream{this};
    bool seekable;
    std::size_t read = 0;
    std::function<void()> before_read;

    pos_type seekoff(off_type pos, std::ios::seekdir dir, std::ios::openmode mode) override {
        return seekable ? std::stringbuf::seekoff(pos, dir, mode) : pos_type(-1);
    }
    std::streamsize xsgetn(char* out, std::streamsize n) override {
        if (before_read) before_read();
        const auto count = std::stringbuf::xsgetn(out, std::min<std::streamsize>(n, 7));
        read += static_cast<std::size_t>(count);
        return count;
    }
};

// An aliasing shared_ptr keeps both the stream and its custom streambuf alive.
std::shared_ptr<std::istream> stream_of(const std::shared_ptr<Input>& input) {
    return {input, &input->stream};
}

void pre_cancelled() {
    std::stop_source stop;
    stop.request_stop();
    auto s = std::make_shared<std::istringstream>("GIF89a");
    s->seekg(3);
    expect_cancelled(probe_async(s, stop.get_token()));
    expect_cancelled(detect_format_async(s, stop.get_token()));
    check(s->tellg() == 3, "pre-cancelled stream was repositioned");
    expect_cancelled(probe_file_async({}, stop.get_token()));
    expect_cancelled(detect_format_file_async({}, stop.get_token()));
}

void cancel_during_read(bool seekable, std::size_t at) {
    std::string data(10000, '\0');
    data.replace(128, 4, "DICM");
    auto input = std::make_shared<Input>(std::move(data), seekable);
    std::stop_source stop;
    input->before_read = [&] {
        if (input->read >= at) stop.request_stop();
    };
    expect_cancelled(probe_async(stream_of(input), stop.get_token()));
    check(input->read <= at + 7, "more transfers after cancellation");
}

void reader_lifetime(bool cancel) {
    std::stop_source stop;
    std::promise<void> entered, resume;
    auto gate = resume.get_future();
    const auto caller = std::this_thread::get_id();
    auto input = std::make_shared<Input>("GIF89a", true);
    bool first_read = true;
    input->before_read = [&] {
        if (!first_read) return;
        first_read = false;
        check(std::this_thread::get_id() != caller, "read ran on calling thread");
        entered.set_value();
        check(gate.wait_for(5s) == std::future_status::ready, "timed out waiting for caller");
    };
    std::weak_ptr<Input> lifetime = input;
    auto result = probe_async(stream_of(input), stop.get_token());
    input.reset();
    check(entered.get_future().wait_for(5s) == std::future_status::ready, "worker did not start");
    check(!lifetime.expired(), "reader released during operation");
    if (cancel) stop.request_stop();
    resume.set_value();
    if (cancel) expect_cancelled(std::move(result));
    else check(result.get().format == ImageFormat::Gif, "wrong retained stream result");
    check(lifetime.expired(), "reader retained after get");
}

void detection_and_errors() {
    std::string data("skipGIF89a");
    data.resize(2048);
    auto input = std::make_shared<Input>(std::move(data), false);
    input->stream.ignore(4);
    check(detect_format_async(stream_of(input)).get() == ImageFormat::Gif, "forward-only detection");
    check(input->read == 132, "detection consumed payload");
    struct ReadError {};
    input->before_read = [] { throw ReadError{}; };
    try { (void)probe_async(stream_of(input)).get(); }
    catch (const ReadError&) { return; }
    throw std::runtime_error("stream error was lost");
}
} // namespace

int main() {
    pre_cancelled();
    cancel_during_read(true, 0);      // Signature.
    cancel_during_read(true, 132);    // DICOM metadata after the signature.
    cancel_during_read(false, 132);   // Buffering a forward-only stream.
    reader_lifetime(false);
    reader_lifetime(true);
    detection_and_errors();
}
