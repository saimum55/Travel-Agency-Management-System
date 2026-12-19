// Security.h - password hashing, passport encryption and
// masked password input. Only the C++ standard library is used.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace tams {

// Cryptographic building blocks, written from the published SHA-256, HMAC (RFC 2104)
// and PBKDF2 (RFC 8018) specifications.
namespace crypto {

using Bytes = std::vector<std::uint8_t>;

// Work factor: each password guess costs this many HMAC rounds, which slows brute force.
constexpr std::uint32_t PBKDF2_ITERATIONS = 100000;

Bytes sha256(const Bytes& data);
Bytes hmacSha256(Bytes key, const Bytes& message);
Bytes pbkdf2(const std::string& password, const Bytes& salt, std::uint32_t iterations, std::size_t length);
std::string toHex(const Bytes& bytes);
Bytes fromHex(const std::string& text);

}  // namespace crypto

// Random 16-byte salt, hex encoded. Identical passwords still get different hashes.
std::string newSalt();

// Salted PBKDF2-HMAC-SHA256 hash, hex encoded. One-way: the hash cannot be reversed.
std::string hashPassword(const std::string& salt, const std::string& password);

// Constant-time comparison, so response timing does not reveal matching characters.
bool sameText(const std::string& a, const std::string& b);

// Passport numbers are stored encrypted (encrypt-then-MAC). An empty value stays empty.
std::string sealPassport(const std::string& plain);
// Returns "" for an empty or tampered record.
std::string openPassport(const std::string& stored);

// Reads a password without echoing it; each typed character shows as '*'.
std::string readSecret(const std::string& prompt);
std::string readSecretRequired(const std::string& prompt);

// password policy: minimum length, at least one letter and one digit.
bool isStrongPassword(const std::string& password);

// passport format: 6 to 9 letters or digits.
bool isValidPassport(const std::string& text);

// only the last three characters of a passport number are ever shown.
std::string maskPassport(const std::string& passport);
std::string maskStoredPassport(const std::string& stored);

}  // namespace tams
