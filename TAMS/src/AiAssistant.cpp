// AiAssistant.cpp - talks to the local llama-server. The request and response
// handling is shared. Only the network layer differs between Windows and POSIX.
#include "AiAssistant.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <sstream>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#endif

using namespace std;

namespace tams {

namespace {

const char* const SERVER_HOST = "127.0.0.1";
const int SERVER_PORT = 8080;
const int RESPONSE_TIMEOUT_SECONDS = 180;   // CPU generation can take a while

// Appends a Unicode code point as UTF-8 bytes.
void appendUtf8(string& out, unsigned code) {
    if (code < 0x80) {
        out += static_cast<char>(code);
    } else if (code < 0x800) {
        out += static_cast<char>(0xC0 | (code >> 6));
        out += static_cast<char>(0x80 | (code & 0x3F));
    } else if (code < 0x10000) {
        out += static_cast<char>(0xE0 | (code >> 12));
        out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (code & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (code >> 18));
        out += static_cast<char>(0x80 | ((code >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (code & 0x3F));
    }
}

// Reads 4 hex digits at pos. Returns false if they are not valid hex.
bool readHex4(const string& text, size_t pos, unsigned& value) {
    if (pos + 4 > text.size()) return false;
    value = 0;
    for (size_t i = pos; i < pos + 4; ++i) {
        const char c = text[i];
        value <<= 4;
        if (c >= '0' && c <= '9') value |= unsigned(c - '0');
        else if (c >= 'a' && c <= 'f') value |= unsigned(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') value |= unsigned(c - 'A' + 10);
        else return false;
    }
    return true;
}

// Builds the chat request body. The server returns one complete answer (stream = false).
string buildRequestBody(const vector<ChatMessage>& messages, double temperature, int maxTokens) {
    ostringstream body;
    body << "{\"model\":\"local\",\"messages\":[";
    for (size_t i = 0; i < messages.size(); ++i) {
        if (i) body << ',';
        body << "{\"role\":\"" << messages[i].role << "\",\"content\":\"" << jsonEscape(messages[i].content) << "\"}";
    }
    body << "],\"temperature\":" << temperature << ",\"top_p\":0.9,\"repeat_penalty\":1.1"
         << ",\"max_tokens\":" << maxTokens << ",\"stream\":false}";
    return body.str();
}

// Pulls the answer out of a chat completion response, or the error message if the server returned one.
AiReply parseResponse(const string& json) {
    AiReply reply;

    size_t pos = json.find("\"message\"");
    if (pos == string::npos) pos = 0;
    pos = json.find("\"content\"", pos);
    if (pos != string::npos) {
        pos = json.find(':', pos + 9);
        if (pos != string::npos) {
            ++pos;
            while (pos < json.size() && isspace(static_cast<unsigned char>(json[pos]))) ++pos;
            if (pos < json.size() && json[pos] == '"') {
                reply.ok = true;
                reply.text = jsonReadString(json, pos);
                return reply;
            }
        }
    }

    size_t err = json.find("\"error\"");
    if (err != string::npos) {
        size_t msg = json.find("\"message\"", err);
        if (msg != string::npos) {
            size_t quote = json.find('"', json.find(':', msg + 9));
            if (quote != string::npos) reply.text = "AI server error: " + jsonReadString(json, quote);
        }
    }
    if (reply.text.empty()) reply.text = "Unexpected response from the AI server.";
    return reply;
}

#ifdef _WIN32

// Windows transport: WinHTTP. Chunked encoding is handled by WinHTTP itself.
AiReply sendOverWinHttp(const string& body) {
    AiReply reply;
    HINTERNET session = WinHttpOpen(L"TAMS_AI/1.0", WINHTTP_ACCESS_TYPE_NO_PROXY,
                                    WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) {
        reply.text = "Could not open an HTTP session on Windows.";
        return reply;
    }
    WinHttpSetTimeouts(session, 5000, 5000, RESPONSE_TIMEOUT_SECONDS * 1000, RESPONSE_TIMEOUT_SECONDS * 1000);

    HINTERNET connection = WinHttpConnect(session, L"127.0.0.1", SERVER_PORT, 0);
    HINTERNET request = connection ? WinHttpOpenRequest(connection, L"POST", L"/v1/chat/completions",
                                                        nullptr, WINHTTP_NO_REFERER,
                                                        WINHTTP_DEFAULT_ACCEPT_TYPES, 0)
                                   : nullptr;
    const wchar_t* headers = L"Content-Type: application/json; charset=utf-8\r\n";
    BOOL sent = request && WinHttpSendRequest(request, headers, DWORD(-1L), const_cast<char*>(body.data()),
                                              DWORD(body.size()), DWORD(body.size()), 0);
    if (!sent || !WinHttpReceiveResponse(request, nullptr)) {
        reply.text = "AI server is not reachable at 127.0.0.1:8080. Start llama-server first.";
    } else {
        string response;
        char buffer[4096];
        DWORD bytesRead = 0;
        while (WinHttpReadData(request, buffer, sizeof buffer, &bytesRead) && bytesRead > 0)
            response.append(buffer, bytesRead);
        reply = parseResponse(response);
    }

    if (request) WinHttpCloseHandle(request);
    if (connection) WinHttpCloseHandle(connection);
    WinHttpCloseHandle(session);
    return reply;
}

#else

// Decodes "chunked" transfer encoding: hex size line, data, CRLF, repeated; size 0 ends it.
string decodeChunked(const string& data) {
    string out;
    size_t pos = 0;
    while (pos < data.size()) {
        const size_t eol = data.find("\r\n", pos);
        if (eol == string::npos) break;
        const size_t size = strtoul(data.substr(pos, eol - pos).c_str(), nullptr, 16);
        if (size == 0) break;
        pos = eol + 2;
        out.append(data, pos, size);
        pos += size + 2;
    }
    return out;
}

// POSIX transport: a plain HTTP/1.1 request over a TCP socket.
AiReply sendOverSocket(const string& body) {
    AiReply reply;
    const int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        reply.text = "Could not create a socket.";
        return reply;
    }

    timeval timeout{RESPONSE_TIMEOUT_SECONDS, 0};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof timeout);
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof timeout);

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(SERVER_PORT);
    inet_pton(AF_INET, SERVER_HOST, &address.sin_addr);
    if (connect(fd, reinterpret_cast<sockaddr*>(&address), sizeof address) != 0) {
        close(fd);
        reply.text = "AI server is not reachable at 127.0.0.1:8080. Start llama-server first.";
        return reply;
    }

    ostringstream request;
    request << "POST /v1/chat/completions HTTP/1.1\r\n"
            << "Host: 127.0.0.1:" << SERVER_PORT << "\r\n"
            << "Content-Type: application/json; charset=utf-8\r\n"
            << "Content-Length: " << body.size() << "\r\n"
            << "Connection: close\r\n\r\n"
            << body;
    const string requestText = request.str();
    size_t sent = 0;
    while (sent < requestText.size()) {
        const ssize_t n = send(fd, requestText.data() + sent, requestText.size() - sent, 0);
        if (n <= 0) break;
        sent += size_t(n);
    }

    string response;
    char buffer[4096];
    ssize_t n;
    while ((n = recv(fd, buffer, sizeof buffer, 0)) > 0) response.append(buffer, size_t(n));
    close(fd);

    const size_t headerEnd = response.find("\r\n\r\n");
    if (headerEnd == string::npos) {
        reply.text = "No response from the AI server (it may still be loading the model).";
        return reply;
    }
    string headers = response.substr(0, headerEnd);
    string lowered = headers;
    transform(lowered.begin(), lowered.end(), lowered.begin(), [](unsigned char c) { return char(tolower(c)); });
    string payload = response.substr(headerEnd + 4);
    if (lowered.find("transfer-encoding: chunked") != string::npos) payload = decodeChunked(payload);
    return parseResponse(payload);
}

#endif

}  // namespace

string jsonEscape(const string& text) {
    string out;
    out.reserve(text.size() + 8);
    for (unsigned char c : text) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    snprintf(buf, sizeof buf, "\\u%04x", unsigned(c));
                    out += buf;
                } else {
                    out += static_cast<char>(c);
                }
        }
    }
    return out;
}

string jsonReadString(const string& json, size_t start, size_t* end) {
    string out;
    size_t i = start + 1;                       // skip the opening quote
    while (i < json.size() && json[i] != '"') {
        if (json[i] != '\\' || i + 1 >= json.size()) {
            out += json[i++];
            continue;
        }
        const char escape = json[i + 1];
        i += 2;
        switch (escape) {
            case 'n': out += '\n'; break;
            case 't': out += '\t'; break;
            case 'r': out += '\r'; break;
            case 'b': out += '\b'; break;
            case 'f': out += '\f'; break;
            case '"': case '\\': case '/': out += escape; break;
            case 'u': {
                unsigned code = 0;
                if (!readHex4(json, i, code)) break;
                i += 4;
                // Characters outside the Basic Multilingual Plane arrive as a surrogate pair.
                unsigned low = 0;
                if (code >= 0xD800 && code <= 0xDBFF && i + 6 <= json.size() && json[i] == '\\' &&
                    json[i + 1] == 'u' && readHex4(json, i + 2, low) && low >= 0xDC00 && low <= 0xDFFF) {
                    code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
                    i += 6;
                }
                appendUtf8(out, code);
                break;
            }
            default: out += escape;
        }
    }
    if (end) *end = i + 1;                      // position after the closing quote
    return out;
}

AiReply askLocalAI(const vector<ChatMessage>& messages, double temperature, int maxTokens) {
    const string body = buildRequestBody(messages, temperature, maxTokens);
#ifdef _WIN32
    return sendOverWinHttp(body);
#else
    return sendOverSocket(body);
#endif
}

}  // namespace tams
