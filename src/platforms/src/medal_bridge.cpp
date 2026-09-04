#include "rabbitstudio/platforms/medal_bridge.hpp"

#include <algorithm>
#include <cctype>
#include <limits>
#include <string>
#include <utility>

#include <QProcess>

namespace rabbitstudio {
namespace {

constexpr std::string_view kMedalSignInUrl = "https://medal.tv";
constexpr std::string_view kMedalLocalApiUrl = "http://127.0.0.1:12665/api/v1/event/invoke";

void append_json_string(std::string& output, std::string_view value) {
    output.push_back('"');
    constexpr char hex[] = "0123456789abcdef";
    for (const unsigned char character : value) {
        switch (character) {
        case '"':
            output += "\\\"";
            break;
        case '\\':
            output += "\\\\";
            break;
        case '\b':
            output += "\\b";
            break;
        case '\f':
            output += "\\f";
            break;
        case '\n':
            output += "\\n";
            break;
        case '\r':
            output += "\\r";
            break;
        case '\t':
            output += "\\t";
            break;
        default:
            if (character < 0x20) {
                output += "\\u00";
                output.push_back(hex[(character >> 4) & 0x0f]);
                output.push_back(hex[character & 0x0f]);
            } else {
                output.push_back(static_cast<char>(character));
            }
            break;
        }
    }
    output.push_back('"');
}

std::string safe_filename(std::string_view title) {
    std::string result;
    result.reserve(title.size());
    bool pending_separator = false;
    for (const unsigned char character : title) {
        if (std::isalnum(character) != 0 || character == '_' || character == '-') {
            if (pending_separator && !result.empty()) {
                result.push_back('-');
            }
            result.push_back(static_cast<char>(character));
            pending_separator = false;
        } else if (!result.empty()) {
            pending_separator = true;
        }
    }
    while (!result.empty() && result.back() == '-') {
        result.pop_back();
    }
    if (result.empty()) {
        return "rabbitstudio-clip";
    }
    return result;
}

Result<std::filesystem::path> next_export_path(const std::filesystem::path& folder,
                                               std::string_view title,
                                               const std::filesystem::path& extension) {
    const auto stem = safe_filename(title);
    for (std::uint32_t suffix = 1; suffix <= 10000; ++suffix) {
        auto filename = stem;
        if (suffix > 1) {
            filename += "-" + std::to_string(suffix);
        }
        filename += extension.string();
        const auto candidate = folder / filename;
        std::error_code error;
        if (!std::filesystem::exists(candidate, error)) {
            if (error) {
                return Error{ErrorCode::Io, "Unable to inspect the Medal export folder"};
            }
            return candidate;
        }
    }
    return Error{ErrorCode::Io, "Unable to choose a unique Medal export filename"};
}

}  // namespace

MedalLocalApiClient::MedalLocalApiClient(std::chrono::milliseconds timeout) : timeout_(timeout) {}

Result<void> MedalLocalApiClient::post(std::string_view url,
                                       const std::vector<HttpHeader>& headers,
                                       std::string_view body) {
    if (url.empty() || body.empty() || timeout_.count() <= 0) {
        return Error{ErrorCode::InvalidArgument, "Medal local API request is incomplete"};
    }

    QProcess process;
    QStringList arguments{
        "--silent", "--show-error", "--output", "-", "--write-out", "\\n%{http_code}", "--max-time",
        QString::number(std::max<std::int64_t>(1, timeout_.count() / 1000)), "--request", "POST",
        QString::fromUtf8(url.data(), static_cast<qsizetype>(url.size()))};
    for (const auto& header : headers) {
        arguments << "--header" << QString::fromStdString(header.name + ": " + header.value);
    }
    arguments << "--data-binary" << QString::fromUtf8(body.data(), static_cast<qsizetype>(body.size()));

    process.start("curl", arguments);
    if (!process.waitForStarted(1000)) {
        return Error{ErrorCode::NotFound, "Medal local API requires curl"};
    }
    const auto wait_ms = static_cast<int>(std::min<std::int64_t>(timeout_.count() + 1500, std::numeric_limits<int>::max()));
    if (!process.waitForFinished(wait_ms)) {
        process.kill();
        process.waitForFinished(1000);
        return Error{ErrorCode::Io, "Medal local API request timed out"};
    }

    const auto response = process.readAllStandardOutput().toStdString();
    const auto status_start = response.size() >= 3 ? response.size() - 3 : 0;
    int status_code = 0;
    if (response.size() >= 3) {
        try {
            status_code = std::stoi(response.substr(status_start));
        } catch (...) {
            status_code = 0;
        }
    }
    if (status_code == 401) {
        return Error{ErrorCode::PermissionDenied, "Medal rejected the public key"};
    }
    if (process.exitCode() != 0) {
        return Error{ErrorCode::Io, "Medal local API request failed"};
    }
    if (status_code < 200 || status_code >= 300) {
        return Error{ErrorCode::Io, "Medal local API returned an unexpected status"};
    }
    return {};
}

std::string MedalBridge::sign_in_url() {
    return std::string{kMedalSignInUrl};
}

Result<MedalLocalApiRequest> MedalBridge::build_clip_request(const MedalClipRequest& request) {
    if (request.public_key.empty() || request.event_id.empty() || request.event_name.empty()) {
        return Error{ErrorCode::InvalidArgument, "Medal public key, event id, and event name are required"};
    }
    if (request.duration_seconds == 0 || request.duration_seconds > 600) {
        return Error{ErrorCode::InvalidArgument, "Medal clip duration must be between 1 and 600 seconds"};
    }

    std::string body;
    body.reserve(request.event_name.size() + request.event_id.size() + 160);
    body += "{\"eventId\":";
    append_json_string(body, request.event_id);
    body += ",\"eventName\":";
    append_json_string(body, request.event_name);
    body += ",\"triggerActions\":[\"SaveClip\"],\"clipOptions\":{\"duration\":";
    body += std::to_string(request.duration_seconds);
    body += ",\"captureDelayMs\":";
    body += std::to_string(request.capture_delay_ms);
    body += "}}";

    return MedalLocalApiRequest{std::string{kMedalLocalApiUrl},
                                {{"Content-Type", "application/json; charset=utf-8"}, {"publicKey", request.public_key}},
                                std::move(body)};
}

Result<void> MedalBridge::trigger_clip(const MedalClipRequest& request, MedalLocalApiTransport& transport) {
    const auto local_request = build_clip_request(request);
    if (!local_request.has_value()) {
        return local_request.error();
    }
    return transport.post(local_request.value().url, local_request.value().headers, local_request.value().body);
}

Result<std::filesystem::path> MedalBridge::export_recording(const std::filesystem::path& source,
                                                            const std::filesystem::path& medal_folder,
                                                            std::string_view title) {
    if (source.empty() || medal_folder.empty()) {
        return Error{ErrorCode::InvalidArgument, "Recording source and Medal export folder are required"};
    }
    std::error_code error;
    if (!std::filesystem::is_regular_file(source, error)) {
        return Error{ErrorCode::NotFound, "Recording source does not exist"};
    }
    if (error) {
        return Error{ErrorCode::Io, "Unable to inspect recording source"};
    }
    auto extension = source.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char character) {
        return static_cast<char>(std::tolower(character));
    });
    if (extension != ".mkv" && extension != ".mp4" && extension != ".mov" && extension != ".webm") {
        return Error{ErrorCode::InvalidArgument, "Medal export requires an .mp4, .mkv, .mov, or .webm video"};
    }
    std::filesystem::create_directories(medal_folder, error);
    if (error) {
        return Error{ErrorCode::Io, "Unable to create Medal export folder"};
    }

    const auto destination = next_export_path(medal_folder, title, std::filesystem::path{extension});
    if (!destination.has_value()) {
        return destination.error();
    }
    auto temporary = destination.value();
    temporary += ".part";
    std::filesystem::remove(temporary, error);
    error.clear();
    if (!std::filesystem::copy_file(source, temporary, std::filesystem::copy_options::none, error) || error) {
        std::filesystem::remove(temporary, error);
        return Error{ErrorCode::Io, "Unable to copy recording to the Medal export folder"};
    }

    std::filesystem::rename(temporary, destination.value(), error);
    if (error) {
        std::filesystem::remove(temporary, error);
        return Error{ErrorCode::Io, "Unable to finalize the Medal export"};
    }
    return destination.value();
}

}  // namespace rabbitstudio
