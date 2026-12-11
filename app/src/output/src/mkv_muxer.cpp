#include "rabbitstudio/output/muxer.hpp"

#include <cstdint>
#include <iterator>
#include <string>

namespace rabbitstudio {
namespace {

constexpr char kHeader[] = "RABBITSTUDIO-MKV-REFERENCE\n";
constexpr char kCleanClose[] = "RABBITSTUDIO-CLEAN-CLOSE\n";

template <typename Integer>
void write_integer(std::ofstream& stream, Integer value) {
    stream.write(reinterpret_cast<const char*>(&value), sizeof(value));
}

}  // namespace

MkvMuxer::~MkvMuxer() {
    if (stream_.is_open()) {
        stream_.flush();
        stream_.close();
    }
}

Result<void> MkvMuxer::open(const std::filesystem::path& path) {
    if (path.empty()) {
        return Error{ErrorCode::InvalidArgument, "Recording path must not be empty"};
    }

    std::error_code error;
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path(), error);
        if (error) {
            return Error{ErrorCode::Io, "Unable to create recording directory"};
        }
    }

    stream_.open(path, std::ios::binary | std::ios::trunc);
    if (!stream_) {
        return Error{ErrorCode::Io, "Unable to open recording path"};
    }
    path_ = path;
    finished_ = false;
    stream_ << kHeader;
    stream_.flush();
    return stream_ ? Result<void>{} : Result<void>{Error{ErrorCode::Io, "Unable to write recording header"}};
}

Result<void> MkvMuxer::push(const EncodedPacket& packet) {
    if (!stream_.is_open() || finished_) {
        return Error{ErrorCode::Internal, "Recording muxer is not open"};
    }
    if (packet.payload_size > EncodedPacket::kMaxPayloadBytes) {
        return Error{ErrorCode::InvalidArgument, "Encoded packet exceeds the bounded payload size"};
    }

    const auto payload_size = static_cast<std::uint32_t>(packet.payload_size);
    write_integer(stream_, packet.timestamp_ns);
    write_integer(stream_, payload_size);
    stream_.write(reinterpret_cast<const char*>(packet.payload.data()), packet.payload_size);
    stream_.flush();
    return stream_ ? Result<void>{} : Result<void>{Error{ErrorCode::Io, "Unable to write encoded packet"}};
}

Result<void> MkvMuxer::finish() {
    if (!stream_.is_open() || finished_) {
        return Error{ErrorCode::Internal, "Recording muxer is not open"};
    }
    stream_ << kCleanClose;
    stream_.flush();
    if (!stream_) {
        return Error{ErrorCode::Io, "Unable to finalize recording"};
    }
    stream_.close();
    finished_ = true;
    return {};
}

bool MkvMuxer::needs_recovery(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) {
        return false;
    }
    const std::string contents((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
    return contents.find(kCleanClose) == std::string::npos;
}

}  // namespace rabbitstudio
