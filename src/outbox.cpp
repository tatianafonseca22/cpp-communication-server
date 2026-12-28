#include "outbox.hpp"
#include <stdexcept>
#include <memory>

Outbox::Outbox(const std::string& filename) {
    if (sqlite3_open(filename.c_str(), &db) != SQLITE_OK) {
        sqlite3_close(db);
        throw std::runtime_error("Failed to open outbox database");
    }

    const char* sql =
        "CREATE TABLE IF NOT EXISTS pending_messages ("
        "slot INTEGER PRIMARY KEY CHECK(slot = 1),"
        "message_id TEXT NOT NULL,"
        "content TEXT NOT NULL"
        ");";

    if (sqlite3_exec(db, sql, nullptr, nullptr, nullptr) != SQLITE_OK) {
        sqlite3_close(db);
        throw std::runtime_error("Failed to create outbox table");
    }
}

Outbox::~Outbox() {
    sqlite3_close(db);
}

void Outbox::saveMessage(const PendingMessage& message) {
    const char* sql =
        "INSERT INTO pending_messages (slot, message_id, content) "
        "VALUES (1, ?, ?);";

    sqlite3_stmt* stmt = nullptr;

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        throw std::runtime_error(sqlite3_errmsg(db));
    }

    std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)>
        statement(stmt, sqlite3_finalize);

    if (sqlite3_bind_text(stmt, 1, message.messageId.c_str(),
                          -1, SQLITE_TRANSIENT) != SQLITE_OK ||
        sqlite3_bind_text(stmt, 2, message.content.c_str(),
                          -1, SQLITE_TRANSIENT) != SQLITE_OK) {
        throw std::runtime_error(sqlite3_errmsg(db));
    }

    if (sqlite3_step(stmt) != SQLITE_DONE) {
        throw std::runtime_error(sqlite3_errmsg(db));
    }
}

std::optional<PendingMessage> Outbox::loadMessage() {
    const char* sql =
        "SELECT message_id, content FROM pending_messages;";

    sqlite3_stmt* stmt = nullptr;

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        throw std::runtime_error(sqlite3_errmsg(db));
    }

    std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)>
        statement(stmt, sqlite3_finalize);

    int result = sqlite3_step(stmt);

    if (result == SQLITE_DONE) {
        return std::nullopt;
    }

    if (result != SQLITE_ROW) {
        throw std::runtime_error(sqlite3_errmsg(db));
    }

    PendingMessage message;

    const auto* id = sqlite3_column_text(stmt, 0);
    const auto* content = sqlite3_column_text(stmt, 1);

    if (!id || !content) {
        throw std::runtime_error("Failed to read pending message");
    }

    message.messageId = reinterpret_cast<const char*>(id);
    message.content = reinterpret_cast<const char*>(content);

    return message;
}

void Outbox::removeMessage(const std::string& messageId) {
    const char* sql =
        "DELETE FROM pending_messages WHERE message_id = ?;";

    sqlite3_stmt* stmt = nullptr;

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        throw std::runtime_error(sqlite3_errmsg(db));
    }

    std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)>
        statement(stmt, sqlite3_finalize);

    if (sqlite3_bind_text(stmt, 1, messageId.c_str(),
                          -1, SQLITE_TRANSIENT) != SQLITE_OK) {
        throw std::runtime_error(sqlite3_errmsg(db));
    }

    if (sqlite3_step(stmt) != SQLITE_DONE) {
        throw std::runtime_error(sqlite3_errmsg(db));
    }

    if (sqlite3_changes(db) != 1) {
        throw std::runtime_error("Pending message not found");
    }
}