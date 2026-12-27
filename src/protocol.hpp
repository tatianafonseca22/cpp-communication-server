#ifndef PROTOCOL_HPP
#define PROTOCOL_HPP

#include <string>
#include <random>
#include <sstream>
#include <iomanip>

namespace Protocol {

// Generate a random 128-bit message ID
inline std::string generateMessageId() {
    static thread_local std::random_device rd;
    static thread_local std::mt19937_64 generator(rd());

    std::ostringstream id;

    id << std::hex << std::setfill('0')
       << std::setw(16) << generator()
       << std::setw(16) << generator();

    return id.str();
}

// Create a message
inline std::string createMessage(
    const std::string& id,
    const std::string& content
) {
    return "MSG|" + id + "|" + content + "\n";
}

// Create an acknowledgment
inline std::string createAcknowledgment(
    const std::string& id
) {
    return "ACK|" + id + "\n";
}

// Extract the message ID and content
inline bool parseMessage(
    const std::string& message,
    std::string& id,
    std::string& content
) {
    if (message.rfind("MSG|", 0) != 0) {
        return false;
    }

    size_t separator = message.find('|', 4);

    if (separator == std::string::npos) {
        return false;
    }

    id = message.substr(4, separator - 4);
    content = message.substr(separator + 1);

    return !id.empty();
}

// Verify that an acknowledgment matches a message
inline bool isValidAcknowledgment(
    const std::string& response,
    const std::string& id
) {
    return response == "ACK|" + id;
}

}

#endif