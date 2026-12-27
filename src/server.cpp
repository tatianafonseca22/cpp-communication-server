#include <iostream>
#include <string>
#include <thread>
#include <mutex>
#include <vector>
#include <atomic>
#include <memory>
#include <csignal>
#include <cerrno>
#include <exception>
#include <utility>
#include <sys/socket.h>
#include <sys/signalfd.h>
#include <unistd.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <poll.h>
#include <pthread.h>
#include "database.hpp"
#include "protocol.hpp"

constexpr int TCP_PORT = 8080;
constexpr int UDP_PORT = 8081;
constexpr int MAX_CLIENTS = 32;

std::mutex consoleMutex;


void logMessage(const std::string& message) {
    std::lock_guard<std::mutex> lock(consoleMutex);
    std::cout << message << std::endl;
}

void logError(const std::string& message) {
    std::lock_guard<std::mutex> lock(consoleMutex);
    std::cerr << message << std::endl;
}

// RAII socket wrapper
class Socket {
private:
    int fd;

public:
    explicit Socket(int descriptor) : fd(descriptor) {}

    ~Socket() {
        if (fd >= 0) {
            close(fd);
        }
    }

    Socket(const Socket&) = delete;
    Socket& operator=(const Socket&) = delete;

    int get() const {
        return fd;
    }

    void shutdownConnection() const {
        if (fd >= 0) {
            shutdown(fd, SHUT_RDWR);
        }
    }
};

// Resources associated with one TCP client
struct ClientWorker {
    Socket socket;
    std::atomic<bool> finished{false};
    std::thread worker;

    explicit ClientWorker(int descriptor)
        : socket(descriptor) {}
};

// Handle a persistent TCP connection
void handleClient(int clientSocket, Database& database) {
    logMessage("TCP client connected: " +
               std::to_string(clientSocket));

    std::string pendingData;
    bool connected = true;

    while (connected) {
        char buffer[1024];

        ssize_t bytesReceived = recv(
            clientSocket,
            buffer,
            sizeof(buffer),
            0
        );

        if (bytesReceived > 0) {
            pendingData.append(buffer, bytesReceived);

            size_t position;

            while ((position = pendingData.find('\n'))
                   != std::string::npos) {

                std::string message =
                    pendingData.substr(0, position);

                pendingData.erase(0, position + 1);

                std::string messageId;
                std::string content;

                // Validate the incoming message
                if (!Protocol::parseMessage(message, messageId, content)) {
                    logError("Invalid message format");
                    connected = false;
                    break;
                }

                // Persist the message before acknowledging it
                MessageResult result = database.storeMessage(messageId, content);

                if (result == MessageResult::Stored) {
                    logMessage("TCP client " + std::to_string(clientSocket) +
                               " [" + messageId + "]: " + content);
                } else if (result == MessageResult::Duplicate) {
                    logMessage("Duplicate message ignored: " + messageId);
                } else {
                    if (result == MessageResult::Conflict) {
                        logError("Message ID conflict: " + messageId);
                    } else {
                        logError("Database operation failed: " + messageId);
                    }
                    connected = false;
                    break;
                }

                // Acknowledge new and duplicate messages
                const std::string response =
                    Protocol::createAcknowledgment(messageId);

                size_t totalSent = 0;

                while (totalSent < response.size()) {
                    ssize_t bytesSent = send(
                        clientSocket,
                        response.data() + totalSent,
                        response.size() - totalSent,
                        MSG_NOSIGNAL
                    );

                    if (bytesSent == -1 && errno == EINTR) {
                        continue;
                    }

                    if (bytesSent <= 0) {
                        logError("Send failed");
                        connected = false;
                        break;
                    }

                    totalSent += bytesSent;
                }

                if (!connected) {
                    break;
                }
            }

        } else if (bytesReceived == 0) {
            logMessage(
                "TCP client disconnected: " +
                std::to_string(clientSocket)
            );
            break;

        } else if (errno == EINTR) {
            continue;

        } else {
            logError("Receive failed");
            break;
        }
    }
}

// Receive a UDP telemetry datagram
void handleUdpDatagram(int udpSocket) {
    char buffer[1024];

    sockaddr_in senderAddress{};
    socklen_t senderLength = sizeof(senderAddress);

    ssize_t bytesReceived = recvfrom(
        udpSocket,
        buffer,
        sizeof(buffer),
        MSG_TRUNC,
        reinterpret_cast<sockaddr*>(&senderAddress),
        &senderLength
    );

    if (bytesReceived == -1) {
        if (errno != EAGAIN &&
            errno != EWOULDBLOCK &&
            errno != EINTR) {

            logError("UDP receive failed");
        }

        return;
    }

    if (bytesReceived > static_cast<ssize_t>(sizeof(buffer))) {
        logError("UDP datagram exceeds maximum size");
        return;
    }

    char senderIP[INET_ADDRSTRLEN];

    if (inet_ntop(
        AF_INET,
        &senderAddress.sin_addr,
        senderIP,
        sizeof(senderIP)
    ) == nullptr) {
        logError("Failed to identify UDP sender");
        return;
    }

    int senderPort = ntohs(senderAddress.sin_port);

    std::string message(buffer, bytesReceived);

    logMessage(
        "UDP telemetry from " +
        std::string(senderIP) +
        ":" +
        std::to_string(senderPort) +
        " -> " +
        message
    );
}

// Join completed TCP workers and release sockets
void cleanupFinishedClients(
    std::vector<std::unique_ptr<ClientWorker>>& clients
) {
    auto it = clients.begin();

    while (it != clients.end()) {
        if ((*it)->finished.load()) {
            if ((*it)->worker.joinable()) {
                (*it)->worker.join();
            }

            it = clients.erase(it);

        } else {
            ++it;
        }
    }
}

// Interrupt TCP connections and join workers
void shutdownClients(
    std::vector<std::unique_ptr<ClientWorker>>& clients
) {
    logMessage("Shutting down TCP client connections...");

    for (auto& client : clients) {
        client->socket.shutdownConnection();
    }

    for (auto& client : clients) {
        if (client->worker.joinable()) {
            client->worker.join();
        }
    }

    clients.clear();

    logMessage("All client resources released");
}

int main() {
    // Block termination signals before creating threads
    sigset_t signals;

    sigemptyset(&signals);
    sigaddset(&signals, SIGINT);
    sigaddset(&signals, SIGTERM);

    if (pthread_sigmask(
        SIG_BLOCK, &signals, nullptr
    ) != 0) {
        logError("Failed to configure signals");
        return 1;
    }

    Socket signalFd(
        signalfd(
            -1,
            &signals,
            SFD_NONBLOCK | SFD_CLOEXEC
        )
    );

    if (signalFd.get() == -1) {
        logError("Failed to create signal descriptor");
        return 1;
    }

    // Create TCP socket
    Socket serverSocket(
        socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0)
    );

    if (serverSocket.get() == -1) {
        logError("Failed to create TCP socket");
        return 1;
    }

    int reuseAddress = 1;

    if (setsockopt(
        serverSocket.get(),
        SOL_SOCKET,
        SO_REUSEADDR,
        &reuseAddress,
        sizeof(reuseAddress)
    ) == -1) {
        logError("Failed to configure TCP socket");
        return 1;
    }

    sockaddr_in serverAddress{};

    serverAddress.sin_family = AF_INET;
    serverAddress.sin_port = htons(TCP_PORT);
    serverAddress.sin_addr.s_addr = INADDR_ANY;

    if (bind(
        serverSocket.get(),
        reinterpret_cast<sockaddr*>(&serverAddress),
        sizeof(serverAddress)
    ) == -1) {
        logError("TCP bind failed");
        return 1;
    }

    if (listen(serverSocket.get(), MAX_CLIENTS) == -1) {
        logError("TCP listen failed");
        return 1;
    }

    // Create UDP socket
    Socket udpSocket(
        socket(AF_INET, SOCK_DGRAM | SOCK_NONBLOCK, 0)
    );

    if (udpSocket.get() == -1) {
        logError("Failed to create UDP socket");
        return 1;
    }

    sockaddr_in udpAddress{};

    udpAddress.sin_family = AF_INET;
    udpAddress.sin_port = htons(UDP_PORT);
    udpAddress.sin_addr.s_addr = INADDR_ANY;

    if (bind(
        udpSocket.get(),
        reinterpret_cast<sockaddr*>(&udpAddress),
        sizeof(udpAddress)
    ) == -1) {
        logError("UDP bind failed");
        return 1;
    }

    std::unique_ptr<Database> database;
    try {
        database = std::make_unique<Database>("messages.db");
    } catch (const std::exception& error) {
        logError(error.what());
        return 1;
    }

    std::vector<std::unique_ptr<ClientWorker>> clients;

    clients.reserve(MAX_CLIENTS);

    logMessage("Communication server running");

    logMessage(
        "TCP listening on port " +
        std::to_string(TCP_PORT)
    );

    logMessage(
        "UDP listening on port " +
        std::to_string(UDP_PORT)
    );

    logMessage(
        "Maximum TCP clients: " +
        std::to_string(MAX_CLIENTS)
    );

    logMessage("Press Ctrl+C to stop the server");

    // Monitor TCP, termination signals and UDP
    pollfd descriptors[3]{};

    descriptors[0].fd = serverSocket.get();
    descriptors[0].events = POLLIN;

    descriptors[1].fd = signalFd.get();
    descriptors[1].events = POLLIN;

    descriptors[2].fd = udpSocket.get();
    descriptors[2].events = POLLIN;

    int exitCode = 0;

    while (true) {
        cleanupFinishedClients(clients);

        int ready = poll(descriptors, 3, 250);

        if (ready == -1) {
            if (errno == EINTR) {
                continue;
            }

            logError("Poll failed");
            exitCode = 1;
            break;
        }

        // Prioritize shutdown
        if (descriptors[1].revents & POLLIN) {
            logMessage("Shutdown requested");
            break;
        }

        if ((descriptors[0].revents |
             descriptors[1].revents |
             descriptors[2].revents) &
            (POLLERR | POLLHUP | POLLNVAL)) {

            logError("Descriptor error");
            exitCode = 1;
            break;
        }

        // Receive UDP telemetry
        if (descriptors[2].revents & POLLIN) {
            handleUdpDatagram(udpSocket.get());
        }

        // Accept incoming TCP connections
        if (descriptors[0].revents & POLLIN) {
            int clientSocket = accept(
                serverSocket.get(),
                nullptr,
                nullptr
            );

            if (clientSocket == -1) {
                if (errno == EAGAIN ||
                    errno == EWOULDBLOCK ||
                    errno == EINTR) {
                    continue;
                }

                logError("TCP connection failed");
                continue;
            }

            cleanupFinishedClients(clients);

            if (clients.size() >= MAX_CLIENTS) {
                logMessage("TCP client rejected: server full");
                close(clientSocket);
                continue;
            }

            std::unique_ptr<ClientWorker> client;

            try {
                client = std::make_unique<ClientWorker>(
                    clientSocket
                );

            } catch (const std::exception&) {
                close(clientSocket);
                logError("Failed to allocate client resources");
                continue;
            }

            ClientWorker* worker = client.get();

            try {
                worker->worker = std::thread([worker, &database]() {
                    try {
                        handleClient(worker->socket.get(), *database);

                    } catch (const std::exception& error) {
                        logError(error.what());

                    } catch (...) {
                        logError("Unexpected worker error");
                    }

                    worker->finished.store(true);
                });

            } catch (const std::exception&) {
                logError("Failed to create client thread");
                continue;
            }

            clients.push_back(std::move(client));
        }
    }

    shutdownClients(clients);

    if (exitCode == 0) {
        logMessage("Server stopped successfully");
    } else {
        logError("Server stopped due to an error");
    }

    return exitCode;
}
