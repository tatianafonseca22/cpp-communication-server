# cpp-communication-server

TCP and UDP communication between a server and clients, written in C++ for Linux.

## Why I built this

I wanted to better understand how devices communicate over a network and how a server handles multiple connections at the same time. I also wanted to improve my C++ skills and get more hands-on experience with network programming, multithreading and resource management in Linux.

As the project progressed, I started focusing more on communication reliability and how a system can recover from network interruptions and unexpected failures.

## Features

- Persistent TCP connections
- Concurrent client handling
- Message framing and acknowledgment
- UDP device telemetry
- Thread synchronization using mutexes
- Resource management and graceful shutdown
- Automatic reconnection with exponential backoff
- Automatic retransmission of unacknowledged messages
- Unique message IDs and duplicate detection
- Persistent server-side message storage using SQLite
- Persistent client-side storage and message recovery

## Build Requirements

- Linux
- CMake 3.16 or later
- C++17 compiler
- SQLite3 development library

Install the required dependencies on Ubuntu:

```bash
sudo apt install build-essential cmake sqlite3 libsqlite3-dev
```

## Build

```bash
cmake -S . -B build
cmake --build build
```

## Usage

Run the server:

```bash
./build/server
```

Run the TCP client in a separate terminal:

```bash
./build/client
```

Run the UDP client:

```bash
./build/udp_client
```

Run these commands from the project root.

## Network Configuration

| Protocol | Port | Purpose |
|---|---|---|
| TCP | 8080 | Reliable message communication |
| UDP | 8081 | Device telemetry |

The server supports up to 32 concurrent TCP clients.

## Persistent Storage

The project uses two separate SQLite databases.

| Database | Purpose |
|---|---|
| `messages.db` | Stores received messages and prevents duplicate records |
| `outbox.db` | Stores pending client messages until acknowledgment |

Both databases are created automatically when their respective applications start.

If the connection is interrupted, the client attempts to reconnect and retransmit the pending message using its original message ID. If the client itself terminates, it can recover the pending message from its database when restarted.

The server checks whether the message has already been stored before acknowledging it.

## Inspecting the Databases

View received messages:

```bash
sqlite3 messages.db "SELECT * FROM messages;"
```

View pending client messages:

```bash
sqlite3 outbox.db "SELECT * FROM pending_messages;"
```

Database files are excluded from version control.

## Current Limitations

- One pending message at a time per client outbox
- Each client process requires its own outbox database
- No application-level acknowledgment timeout
- Communication is not yet encrypted


## Documentation

- [Communication Protocol](docs/protocol.md)
- [Testing and Verification](docs/testing.md)