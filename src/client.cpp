
#include <iostream>
#include <string>
#include <thread>
#include <chrono>
#include <algorithm>
#include <cerrno>
#include <exception>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include "protocol.hpp"
#include "outbox.hpp"

constexpr int PORT = 8080;
constexpr int INITIAL_RETRY_DELAY = 1;
constexpr int MAX_RETRY_DELAY = 30;

const std::string SERVER_IP = "127.0.0.1";

int connectToServer() {
    int clientSocket = socket(AF_INET, SOCK_STREAM, 0);

    if (clientSocket == -1) {
        return -1;
    }

    sockaddr_in serverAddress{};
    serverAddress.sin_family = AF_INET;
    serverAddress.sin_port = htons(PORT);

    if (inet_pton(AF_INET, SERVER_IP.c_str(),
                  &serverAddress.sin_addr) != 1) {
        close(clientSocket);
        return -1;
    }

    if (connect(clientSocket,
                reinterpret_cast<sockaddr*>(&serverAddress),
                sizeof(serverAddress)) == -1) {
        close(clientSocket);
        return -1;
    }

    return clientSocket;
}

int reconnectToServer() {
    int retryDelay = INITIAL_RETRY_DELAY;

    while (true) {
        std::cout << "Connecting to server...\n";

        int clientSocket = connectToServer();

        if (clientSocket != -1) {
            std::cout << "Connected to server\n";
            return clientSocket;
        }

        std::cout << "Connection failed. Retrying in "
                  << retryDelay << " seconds...\n";

        std::this_thread::sleep_for(
            std::chrono::seconds(retryDelay));

        retryDelay = std::min(
            retryDelay * 2, MAX_RETRY_DELAY);
    }
}

bool sendMessage(int clientSocket,
                 const std::string& message) {
    size_t totalSent = 0;

    while (totalSent < message.size()) {
        ssize_t bytesSent = send(
            clientSocket,
            message.data() + totalSent,
            message.size() - totalSent,
            MSG_NOSIGNAL);

        if (bytesSent == -1 && errno == EINTR) {
            continue;
        }

        if (bytesSent <= 0) {
            return false;
        }

        totalSent += bytesSent;
    }

    return true;
}

bool receiveResponse(int clientSocket,
                     std::string& pendingData,
                     std::string& response) {
    size_t position;

    while ((position = pendingData.find('\n'))
           == std::string::npos) {

        char buffer[1024];

        ssize_t bytesReceived = recv(
            clientSocket, buffer, sizeof(buffer), 0);

        if (bytesReceived == -1 && errno == EINTR) {
            continue;
        }

        if (bytesReceived <= 0) {
            return false;
        }

        pendingData.append(buffer, bytesReceived);
    }

    response = pendingData.substr(0, position);
    pendingData.erase(0, position + 1);

    return true;
}

void deliverMessage(int& clientSocket,
                    std::string& pendingData,
                    Outbox& outbox,
                    const PendingMessage& message) {

    std::string formattedMessage =
        Protocol::createMessage(
            message.messageId, message.content);

    while (true) {
        std::string response;

        if (sendMessage(clientSocket, formattedMessage) &&
            receiveResponse(clientSocket,
                            pendingData, response) &&
            Protocol::isValidAcknowledgment(
                response, message.messageId)) {

            outbox.removeMessage(message.messageId);

            std::cout << "Message acknowledged: "
                      << message.messageId << std::endl;

            std::cout << "Message removed from outbox\n";

            return;
        }

        std::cerr << "Communication failed or invalid acknowledgment\n";
        std::cerr << "Message retained in outbox\n";

        close(clientSocket);
        clientSocket = -1;

        pendingData.clear();

        clientSocket = reconnectToServer();

        std::cout << "Communication restored\n";
        std::cout << "Retransmitting message: "
                  << message.messageId << std::endl;
    }
}

int main() {
    int clientSocket = -1;

    try {
        Outbox outbox("outbox.db");

        auto pendingMessage = outbox.loadMessage();

        if (pendingMessage.has_value()) {
            std::cout << "Recovered pending message: "
                      << pendingMessage->messageId << std::endl;
        }

        clientSocket = reconnectToServer();

        std::string pendingData;
        std::string message;

        if (pendingMessage.has_value()) {
            deliverMessage(
                clientSocket,
                pendingData,
                outbox,
                *pendingMessage);
        }

        std::cout << "Type exit to quit\n";

        while (true) {
            std::cout << "Enter message: ";

            if (!std::getline(std::cin, message)) {
                break;
            }

            if (message == "exit") {
                break;
            }

            if (message.empty()) {
                continue;
            }

            PendingMessage newMessage{
                Protocol::generateMessageId(),
                message
            };

            outbox.saveMessage(newMessage);

            std::cout << "Message saved to outbox: "
                      << newMessage.messageId << std::endl;

            deliverMessage(
                clientSocket,
                pendingData,
                outbox,
                newMessage);
        }

        close(clientSocket);

        std::cout << "Client stopped\n";

        return 0;

    } catch (const std::exception& error) {
        if (clientSocket != -1) {
            close(clientSocket);
        }

        std::cerr << "Client error: "
                  << error.what() << std::endl;

        return 1;
    }
}
