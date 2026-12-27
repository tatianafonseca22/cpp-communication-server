#include "database.hpp"

#include <iostream>
#include <stdexcept>
#include <memory>

// Open the database and create the messages table
Database::Database(const std::string& filename) {
    if (sqlite3_open(filename.c_str(), &db) != SQLITE_OK) {
        sqlite3_close(db);
        db = nullptr;

        throw std::runtime_error(
            "Failed to open database"
        );
    }

    const char* sql =
        "CREATE TABLE IF NOT EXISTS messages ("
        "message_id TEXT PRIMARY KEY NOT NULL,"
        "content TEXT NOT NULL,"
        "received_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP"
        ");";

    if (sqlite3_exec(db, sql, nullptr, nullptr, nullptr)
        != SQLITE_OK) {

        sqlite3_close(db);
        db = nullptr;

        throw std::runtime_error(
            "Failed to create messages table"
        );
    }
}

// Automatically close the database
Database::~Database() {
    if (db != nullptr) {
        sqlite3_close(db);
    }
}

// Store a message and detect duplicates
MessageResult Database::storeMessage(
    const std::string& messageId,
    const std::string& content
) {
    std::lock_guard<std::mutex> lock(databaseMutex);

    const char* sql =
        "INSERT INTO messages (message_id, content) "
        "VALUES (?, ?) "
        "ON CONFLICT(message_id) DO NOTHING;";

    sqlite3_stmt* rawStatement = nullptr;

    if (sqlite3_prepare_v2(
        db, sql, -1, &rawStatement, nullptr
    ) != SQLITE_OK) {
        return MessageResult::Error;
    }

    // Automatically finalize the prepared statement
    std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)>
        statement(rawStatement, sqlite3_finalize);

    if (sqlite3_bind_text(
        statement.get(), 1, messageId.c_str(),
        -1, SQLITE_TRANSIENT
    ) != SQLITE_OK ||
        sqlite3_bind_text(
            statement.get(), 2, content.data(),
            static_cast<int>(content.size()), SQLITE_TRANSIENT
        ) != SQLITE_OK) {

        return MessageResult::Error;
    }

    if (sqlite3_step(statement.get()) != SQLITE_DONE) {
        return MessageResult::Error;
    }

    if (sqlite3_changes(db) == 1) {
        return MessageResult::Stored;
    }

    statement.reset();

    // Verify that the existing ID has the same content
    const char* query =
        "SELECT content FROM messages WHERE message_id = ?;";

    rawStatement = nullptr;

    if (sqlite3_prepare_v2(
        db, query, -1, &rawStatement, nullptr
    ) != SQLITE_OK) {
        return MessageResult::Error;
    }

    statement.reset(rawStatement);

    if (sqlite3_bind_text(
        statement.get(), 1, messageId.c_str(),
        -1, SQLITE_TRANSIENT
    ) != SQLITE_OK) {
        return MessageResult::Error;
    }

    if (sqlite3_step(statement.get()) != SQLITE_ROW) {
        return MessageResult::Error;
    }

    const unsigned char* storedContent =
        sqlite3_column_text(statement.get(), 0);

    if (storedContent == nullptr) {
        return MessageResult::Error;
    }

    std::string existingContent(
        reinterpret_cast<const char*>(storedContent),
        sqlite3_column_bytes(statement.get(), 0)
    );

    if (existingContent == content) {
        return MessageResult::Duplicate;
    }

    return MessageResult::Conflict;
}