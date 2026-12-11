#pragma once

#include <optional>
#include <stdexcept>
#include <utility>
#include <variant>

#include "rabbitstudio/core/error.hpp"

namespace rabbitstudio {

template <typename T>
class Result {
public:
    Result(T value) : storage_(std::move(value)) {}
    Result(Error error) : storage_(std::move(error)) {}

    bool has_value() const noexcept { return std::holds_alternative<T>(storage_); }

    const T& value() const {
        if (!has_value()) {
            throw std::logic_error("Result does not contain a value");
        }
        return std::get<T>(storage_);
    }

    const Error& error() const {
        if (has_value()) {
            throw std::logic_error("Result does not contain an error");
        }
        return std::get<Error>(storage_);
    }

private:
    std::variant<T, Error> storage_;
};

template <>
class Result<void> {
public:
    Result() noexcept : error_{} {}
    Result(Error error) noexcept : error_(std::move(error)) {}

    bool has_value() const noexcept { return !error_.has_value(); }

    const Error& error() const {
        if (has_value()) {
            throw std::logic_error("Result does not contain an error");
        }
        return *error_;
    }

private:
    std::optional<Error> error_;
};

}  // namespace rabbitstudio
