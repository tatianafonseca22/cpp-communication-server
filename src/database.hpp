#ifndef DATABASE_HPP
#define DATABASE_HPP

#include <string>
#include <mutex>
#include <sqlite3.h>

enum class MessageResult {
    Stored,
    Duplicate,
    Conflict,
    Error
};

class Database {
private:
    sqlite3* db = nullptr;
    std::mutex databaseMutex;

public:
    explicit Database(const std::string& filename);
    ~Database();

    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    MessageResult storeMessage(
        const std::string& messageId,
        const std::string& content
    );
};

#endif