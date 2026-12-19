// AiAssistant.h - client for the local llama.cpp server (llama-server).
// Windows uses WinHTTP. Linux and macOS use POSIX sockets. Both send the same
// OpenAI-style chat request to http://127.0.0.1:8080/v1/chat/completions.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace tams {

// One turn of a chat. Roles: "system", "user" or "assistant".
struct ChatMessage {
    std::string role;
    std::string content;
};

// Result of one request. When ok is false, text holds a message to show the user.
struct AiReply {
    bool ok = false;
    std::string text;
};

// Escapes text for a JSON string: quotes, backslashes and control characters.
// UTF-8 text (such as Bangla) passes through unchanged.
std::string jsonEscape(const std::string& text);

// Reads the JSON string whose opening quote is at position `start`, and decodes
// escapes (\n, \t, \uXXXX, surrogate pairs). If end is given, it receives the
// position after the closing quote.
std::string jsonReadString(const std::string& json, std::size_t start, std::size_t* end = nullptr);

// Sends the messages to the local server and returns the model's answer.
// Temperature near 0 gives steadier answers that follow the facts closely.
AiReply askLocalAI(const std::vector<ChatMessage>& messages, double temperature = 0.3, int maxTokens = 900);

}  // namespace tams
