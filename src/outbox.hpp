#ifndef OUTBOX_HPP
#define OUTBOX_HPP

#include <string>
#include <optional>
#include <sqlite3.h>

struct PendingMessage {
    std::string messageId;
    std::string content;
};

class Outbox {
private:
    sqlite3* db = nullptr;

public:
    explicit Outbox(const std::string& filename);
    ~Outbox();

    Outbox(const Outbox&) = delete;
    Outbox& operator=(const Outbox&) = delete;

    void saveMessage(const PendingMessage& message);

    std::optional<PendingMessage> loadMessage();

    void removeMessage(const std::string& messageId);
};

#endif