/// @file Errors.h
/// @brief Exception hierarchy of the project.
///
/// Every error the business logic can raise derives from AppError and knows its own
/// HTTP status code (virtual function = polymorphism). The API layer catches
/// `const AppError&` once and answers with `e.httpStatus()` and `e.what()`.
#pragma once
#include <stdexcept>
#include <string>

namespace ib {

/// Base class of all expected (business) errors.
class AppError : public std::runtime_error {
public:
    explicit AppError(const std::string& message) : std::runtime_error(message) {}
    /// HTTP status that represents this error.
    virtual int httpStatus() const noexcept { return 500; }
    /// Short machine-readable name (for logs).
    virtual const char* kind() const noexcept { return "AppError"; }
};

/// Invalid input from the user (400).
class ValidationError : public AppError {
public:
    using AppError::AppError;
    int httpStatus() const noexcept override { return 400; }
    const char* kind() const noexcept override { return "ValidationError"; }
};

/// Not logged in / session expired (401).
class AuthError : public AppError {
public:
    using AppError::AppError;
    int httpStatus() const noexcept override { return 401; }
    const char* kind() const noexcept override { return "AuthError"; }
};

/// Logged in but not allowed to do this (403).
class ForbiddenError : public AppError {
public:
    using AppError::AppError;
    int httpStatus() const noexcept override { return 403; }
    const char* kind() const noexcept override { return "ForbiddenError"; }
};

/// Entity does not exist (404).
class NotFoundError : public AppError {
public:
    using AppError::AppError;
    int httpStatus() const noexcept override { return 404; }
    const char* kind() const noexcept override { return "NotFoundError"; }
};

/// The action conflicts with the current state (409), e.g. arriving before departing.
class ConflictError : public AppError {
public:
    using AppError::AppError;
    int httpStatus() const noexcept override { return 409; }
    const char* kind() const noexcept override { return "ConflictError"; }
};

/// Too many requests from the same client (429).
class TooManyRequestsError : public AppError {
public:
    using AppError::AppError;
    int httpStatus() const noexcept override { return 429; }
    const char* kind() const noexcept override { return "TooManyRequestsError"; }
};

} // namespace ib
