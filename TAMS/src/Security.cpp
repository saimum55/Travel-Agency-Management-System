// Security.cpp - password hashing, passport encryption and masked password input.
#include "Security.h"

#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <random>
#include <sstream>

#include "Models.h"

#ifdef _WIN32
#include <conio.h>
#else
#include <termios.h>
#include <unistd.h>
#endif

using namespace std;

namespace tams {

namespace crypto {

namespace {
inline uint32_t rotr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }
}  // namespace

// SHA-256 of a byte sequence.
Bytes sha256(const Bytes& data) {
    static const uint32_t K[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

    uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                     0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};

    // Padding: a 1 bit, zeros, then the message length in bits as a 64-bit big-endian number.
    Bytes msg = data;
    const uint64_t bitLength = static_cast<uint64_t>(data.size()) * 8;
    msg.push_back(0x80);
    while (msg.size() % 64 != 56) msg.push_back(0);
    for (int shift = 56; shift >= 0; shift -= 8) msg.push_back(static_cast<uint8_t>(bitLength >> shift));

    for (size_t block = 0; block < msg.size(); block += 64) {
        uint32_t w[64];
        for (int i = 0; i < 16; ++i) {
            const size_t p = block + 4 * static_cast<size_t>(i);
            w[i] = (uint32_t(msg[p]) << 24) | (uint32_t(msg[p + 1]) << 16) |
                   (uint32_t(msg[p + 2]) << 8) | uint32_t(msg[p + 3]);
        }
        for (int i = 16; i < 64; ++i) {
            const uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }

        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 64; ++i) {
            const uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            const uint32_t ch = (e & f) ^ (~e & g);
            const uint32_t t1 = hh + S1 + ch + K[i] + w[i];
            const uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            const uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            const uint32_t t2 = S0 + maj;
            hh = g; g = f; f = e; e = d + t1;
            d = c;  c = b; b = a; a = t1 + t2;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d;
        h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
    }

    Bytes out;
    for (uint32_t word : h)
        for (int shift = 24; shift >= 0; shift -= 8) out.push_back(static_cast<uint8_t>(word >> shift));
    return out;
}

// HMAC-SHA256 (RFC 2104).
Bytes hmacSha256(Bytes key, const Bytes& message) {
    if (key.size() > 64) key = sha256(key);
    key.resize(64, 0);
    Bytes inner(64), outer(64);
    for (size_t i = 0; i < 64; ++i) {
        inner[i] = key[i] ^ 0x36;
        outer[i] = key[i] ^ 0x5c;
    }
    inner.insert(inner.end(), message.begin(), message.end());
    const Bytes innerHash = sha256(inner);
    outer.insert(outer.end(), innerHash.begin(), innerHash.end());
    return sha256(outer);
}

// PBKDF2 with HMAC-SHA256 (RFC 8018): stretches a password into a key of the given length.
Bytes pbkdf2(const string& password, const Bytes& salt, uint32_t iterations, size_t length) {
    const Bytes key(password.begin(), password.end());
    Bytes out;
    for (uint32_t block = 1; out.size() < length; ++block) {
        Bytes data = salt;
        for (int shift = 24; shift >= 0; shift -= 8) data.push_back(static_cast<uint8_t>(block >> shift));
        Bytes u = hmacSha256(key, data);
        Bytes t = u;
        for (uint32_t i = 1; i < iterations; ++i) {
            u = hmacSha256(key, u);
            for (size_t j = 0; j < t.size(); ++j) t[j] ^= u[j];
        }
        out.insert(out.end(), t.begin(), t.end());
    }
    out.resize(length);
    return out;
}

string toHex(const Bytes& bytes) {
    static const char* digits = "0123456789abcdef";
    string text;
    for (uint8_t b : bytes) {
        text += digits[b >> 4];
        text += digits[b & 15];
    }
    return text;
}

Bytes fromHex(const string& text) {
    Bytes out;
    for (size_t i = 0; i + 1 < text.size(); i += 2)
        out.push_back(static_cast<uint8_t>(stoi(text.substr(i, 2), nullptr, 16)));
    return out;
}

}  // namespace crypto

// ===========================================================================
// Password hashing helpers
// ===========================================================================

string newSalt() {
    random_device rd;
    crypto::Bytes salt(16);
    for (auto& byte : salt) byte = static_cast<uint8_t>(rd());
    return crypto::toHex(salt);
}

string hashPassword(const string& salt, const string& password) {
    return crypto::toHex(crypto::pbkdf2(password, crypto::fromHex(salt), crypto::PBKDF2_ITERATIONS, 32));
}

bool sameText(const string& a, const string& b) {
    if (a.size() != b.size()) return false;
    unsigned char difference = 0;
    for (size_t i = 0; i < a.size(); ++i) difference |= static_cast<unsigned char>(a[i] ^ b[i]);
    return difference == 0;
}

// ===========================================================================
// Passport encryption
// HMAC-SHA256 in counter mode, with a separate MAC key (encrypt-then-MAC).
// The master key is random for each run, matching the in-memory data model.
// ===========================================================================
namespace {

crypto::Bytes masterKey() {
    static const crypto::Bytes key = [] {
        random_device rd;
        crypto::Bytes k(32);
        for (auto& b : k) b = static_cast<uint8_t>(rd());
        return k;
    }();
    return key;
}

// Separate encryption and authentication keys, both derived from the master key.
crypto::Bytes deriveKey(const string& label) {
    const crypto::Bytes data(label.begin(), label.end());
    return crypto::hmacSha256(masterKey(), data);
}

// XORs data with a keystream. Applying it twice restores the original data.
crypto::Bytes keystreamXor(const crypto::Bytes& encKey, const crypto::Bytes& nonce, const crypto::Bytes& data) {
    crypto::Bytes out(data.size());
    for (size_t offset = 0; offset < data.size(); offset += 32) {
        const uint64_t counter = offset / 32;
        crypto::Bytes block = nonce;
        for (int shift = 56; shift >= 0; shift -= 8) block.push_back(static_cast<uint8_t>(counter >> shift));
        const crypto::Bytes stream = crypto::hmacSha256(encKey, block);
        for (size_t i = 0; i < 32 && offset + i < data.size(); ++i)
            out[offset + i] = data[offset + i] ^ stream[i];
    }
    return out;
}

}  // namespace

// Stored layout (hex): nonce (16 bytes) + tag (32 bytes) + ciphertext.
string sealPassport(const string& plain) {
    if (plain.empty()) return "";
    random_device rd;
    crypto::Bytes nonce(16);
    for (auto& b : nonce) b = static_cast<uint8_t>(rd());
    const crypto::Bytes plainBytes(plain.begin(), plain.end());
    const crypto::Bytes cipher = keystreamXor(deriveKey("passport-enc"), nonce, plainBytes);
    crypto::Bytes authenticated = nonce;
    authenticated.insert(authenticated.end(), cipher.begin(), cipher.end());
    const crypto::Bytes tag = crypto::hmacSha256(deriveKey("passport-mac"), authenticated);
    return crypto::toHex(nonce) + crypto::toHex(tag) + crypto::toHex(cipher);
}

string openPassport(const string& stored) {
    if (stored.empty()) return "";
    if (stored.size() < 96 || stored.size() % 2 != 0) return "";   // 48-byte header = 96 hex characters
    const crypto::Bytes all = crypto::fromHex(stored);
    const crypto::Bytes nonce(all.begin(), all.begin() + 16);
    const crypto::Bytes cipher(all.begin() + 48, all.end());
    crypto::Bytes authenticated = nonce;
    authenticated.insert(authenticated.end(), cipher.begin(), cipher.end());
    const crypto::Bytes expectedTag = crypto::hmacSha256(deriveKey("passport-mac"), authenticated);
    if (!sameText(crypto::toHex(expectedTag), stored.substr(32, 64))) return "";   // record was altered
    const crypto::Bytes plain = keystreamXor(deriveKey("passport-enc"), nonce, cipher);
    return string(plain.begin(), plain.end());
}

// ===========================================================================
// Masked password input
// ===========================================================================

string readSecret(const string& prompt) {
    cout << prompt << flush;
#ifdef _WIN32
    string password;
    while (true) {
        const int c = _getch();
        if (c == '\r' || c == '\n') break;
        if (c == '\b') {
            if (!password.empty()) {
                password.pop_back();
                cout << "\b \b" << flush;
            }
            continue;
        }
        if (c == 0 || c == 0xE0) { _getch(); continue; }   // special keys send two codes
        cout << '*' << flush;
        password += static_cast<char>(c);
    }
    cout << '\n';
    return password;
#else
    termios original{};
    if (!isatty(STDIN_FILENO) || tcgetattr(STDIN_FILENO, &original) != 0) {
        // Input is not a keyboard (for example a piped file): read a plain line.
        string line;
        if (!getline(cin, line)) {
            cout << "\nInput closed. Exiting.\n";
            exit(0);
        }
        for (size_t i = 0; i < line.size(); ++i) cout << '*';
        cout << '\n';
        return line;
    }

    termios raw = original;
    raw.c_lflag &= ~(ECHO | ICANON);   // character-by-character input, no automatic echo
    tcsetattr(STDIN_FILENO, TCSANOW, &raw);

    string password;
    while (true) {
        const int c = getchar();
        if (c == EOF) {
            tcsetattr(STDIN_FILENO, TCSANOW, &original);
            cout << "\nInput closed. Exiting.\n";
            exit(0);
        }
        if (c == '\n' || c == '\r') break;
        if (c == 27) {                       // escape sequence (arrow keys): skip it
            getchar();
            getchar();
            continue;
        }
        if (c == 127 || c == '\b') {         // backspace
            if (!password.empty()) {
                password.pop_back();
                fputs("\b \b", stdout);
                fflush(stdout);
            }
            continue;
        }
        if (c < 32) continue;                // ignore other control characters
        putchar('*');
        fflush(stdout);
        password += static_cast<char>(c);
    }
    tcsetattr(STDIN_FILENO, TCSANOW, &original);
    putchar('\n');
    return password;
#endif
}

string readSecretRequired(const string& prompt) {
    while (true) {
        const string password = readSecret(prompt);
        if (!password.empty()) return password;
        cout << "  This field is required.\n";
    }
}

// ===========================================================================
// Validation and masking
// ===========================================================================

bool isStrongPassword(const string& p) {
    bool hasLetter = false, hasDigit = false;
    for (char c : p) {
        hasLetter = hasLetter || isalpha(static_cast<unsigned char>(c));
        hasDigit = hasDigit || isdigit(static_cast<unsigned char>(c));
    }
    return static_cast<int>(p.size()) >= MIN_PASSWORD_LENGTH && hasLetter && hasDigit;
}

bool isValidPassport(const string& s) {
    if (static_cast<int>(s.size()) < MIN_PASSPORT_LENGTH || static_cast<int>(s.size()) > MAX_PASSPORT_LENGTH)
        return false;
    for (unsigned char c : s)
        if (!isalnum(c)) return false;
    return true;
}

string maskPassport(const string& p) {
    if (p.empty()) return "(not added)";
    if (p.size() <= 3) return string(p.size(), '*');
    return string(p.size() - 3, '*') + p.substr(p.size() - 3);
}

string maskStoredPassport(const string& stored) {
    if (stored.empty()) return maskPassport("");
    const string plain = openPassport(stored);
    return plain.empty() ? "(unreadable)" : maskPassport(plain);
}

}  // namespace tams
