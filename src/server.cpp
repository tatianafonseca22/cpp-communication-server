
#include <iostream>
#include <string>
#include <thread>
#include <mutex>
#include <sys/socket.h>
#include <unistd.h>
#include <netinet/in.h>

std::mutex consoleMutex;

void logMessage(const std::string& message) {
    std::lock_guard<std::mutex> lock(consoleMutex);
    std::cout << message << std::endl;
}

void logError(const std::string& message) {
    std::lock_guard<std::mutex> lock(consoleMutex);
    std::cerr << message << std::endl;
}

void handleClient(int clientSocket) {
    logMessage("Client connected: " +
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

                logMessage("Client " +
                           std::to_string(clientSocket) +
                           ": " + message);

                const std::string response = "Message received\n";

                size_t totalSent = 0;

                while (totalSent < response.size()) {
                    ssize_t bytesSent = send(
                        clientSocket,
                        response.data() + totalSent,
                        response.size() - totalSent,
                        MSG_NOSIGNAL
                    );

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
            logMessage("Client disconnected: " +
                       std::to_string(clientSocket));
            break;

        } else {
            logError("Receive failed");
            break;
        }
    }

    close(clientSocket);
}

int main() {
    int serverSocket = socket(AF_INET, SOCK_STREAM, 0);

    if (serverSocket == -1) {
        logError("Failed to create socket");
        return 1;
    }

    logMessage("Socket created");

    sockaddr_in serverAddress{};

    serverAddress.sin_family = AF_INET;
    serverAddress.sin_port = htons(8080);
    serverAddress.sin_addr.s_addr = INADDR_ANY;

    if (bind(serverSocket,
             reinterpret_cast<sockaddr*>(&serverAddress),
             sizeof(serverAddress)) == -1) {
        logError("Bind failed");
        close(serverSocket);
        return 1;
    }

    logMessage("Socket bound to port 8080");

    if (listen(serverSocket, 5) == -1) {
        logError("Listen failed");
        close(serverSocket);
        return 1;
    }

    while (true) {
        logMessage("Waiting for connections...");

        int clientSocket = accept(
            serverSocket,
            nullptr,
            nullptr
        );

        if (clientSocket == -1) {
            logError("Connection failed");
            break;
        }

        std::thread clientThread(handleClient, clientSocket);

        clientThread.detach();
    }

    close(serverSocket);

    return 0;
}
