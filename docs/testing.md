# Testing

## Overview

The project is tested manually using the TCP client, UDP client, Netcat and SQLite command-line tools.

The main objective is to verify communication reliability, concurrent connections, persistent storage and recovery from unexpected failures.

## Test Environment

- Linux (WSL2)
- C++17
- CMake
- SQLite3
- Netcat

Run all commands from the project root unless otherwise specified.

## Test 1 - TCP Communication

Start the server:

```bash
./build/server
```

Start the client in a separate terminal:

```bash
./build/client
```

Enter a message.

Expected result:

- The server receives the message.
- The client receives a matching acknowledgment.
- The message is stored in the server database.

## Test 2 - Concurrent Clients

Start the server and open multiple TCP client connections using separate terminals.

Netcat can be used to avoid sharing the same client outbox database:

```bash
nc 127.0.0.1 8080
```

Send a message using a different message ID for each connection.

Expected result:

- Multiple clients can remain connected simultaneously.
- The server receives messages from each client.
- Disconnecting one client does not interrupt the other connections.

## Test 3 - UDP Telemetry

Start the server and run:

```bash
./build/udp_client
```

Expected result:

- The server receives and logs the UDP datagram.
- TCP communication remains available.

## Test 4 - Automatic Reconnection

Start the server and TCP client.

1. Stop the server using Ctrl+C.
2. Enter a message in the client.
3. Observe the reconnection attempts.
4. Restart the server.

Expected result:

- The client attempts to reconnect using exponential backoff.
- The pending message is retransmitted using its original ID.
- The server acknowledges the message.

## Test 5 - Duplicate Detection

Connect to the server using Netcat:

```bash
nc 127.0.0.1 8080
```

Send the same message twice:

```
MSG|duplicate001|Testing duplicate detection
MSG|duplicate001|Testing duplicate detection
```

Verify the database:

```bash
sqlite3 messages.db "SELECT COUNT(*) FROM messages WHERE message_id = 'duplicate001';"
```

Expected result:

- Both messages are acknowledged.
- The server identifies the repeated message as a duplicate.
- The database contains one record with that ID.

## Test 6 - Persistent Server Storage

Send a message using Netcat:

```
MSG|persistent001|Testing persistent storage
```

Stop and restart the server, then retransmit the same message.

Verify the database:

```bash
sqlite3 messages.db "SELECT COUNT(*) FROM messages WHERE message_id = 'persistent001';"
```

Expected result:

- The original message survives the server restart.
- The retransmitted message is identified as a duplicate.
- The database contains one record with that ID.

## Test 7 - Persistent Client Storage

Start the server and TCP client.

1. Stop the server.
2. Enter a message in the client.
3. Wait until the client attempts to reconnect.
4. Terminate the client using Ctrl+C.

Inspect the client database:

```bash
sqlite3 outbox.db "SELECT * FROM pending_messages;"
```

Expected result:

- The pending message and its ID remain in the database after the client terminates.

Restart the server and client.

Expected result:

- The client automatically recovers the pending message.
- The original message ID is preserved.
- The server acknowledges the message.
- The client removes the acknowledged message from its outbox.

## Test 8 - Duplicate Prevention During Crash Recovery

This test simulates a failure where the server successfully stores a message but the client terminates before processing its acknowledgment.

Stop the client and identify a previously acknowledged message in the server database:

```bash
sqlite3 messages.db "SELECT message_id, content FROM messages;"
```

With an empty outbox, manually recreate the pending record using the original message ID and content:

```sql
INSERT INTO pending_messages (slot, message_id, content)
VALUES (1, 'original_message_id', 'original_content');
```

Restart the server if necessary, then restart the client.

Expected result:

- The client recovers and retransmits the message.
- The server identifies the message as a duplicate.
- The server sends an acknowledgment without creating another record.
- The client removes the pending message from its outbox.

## Test Results

| Test | Status |
|---|---|
| TCP communication | Passed |
| Concurrent clients | Passed |
| UDP telemetry | Passed |
| Automatic reconnection | Passed |
| Duplicate detection | Passed |
| Persistent server storage | Passed |
| Persistent client storage | Passed |
| Duplicate detection during crash recovery | Passed |

## Future Testing

- Automated unit and integration tests
- Maximum client capacity
- Malformed messages
- Acknowledgment timeouts
- Database failure handling
- Network latency and packet loss
- TLS communication
- Continuous integration using Jenkins

These tests currently require manual execution. Automated testing will be introduced as the project develops.