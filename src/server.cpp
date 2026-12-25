
#include <iostream>
#include <string>
#include <thread>
#include <sys/socket.h>
#include <unistd.h>
#include <netinet/in.h>

void handleClient(int clientSocket) {
    std::cout << "Client connected: " << clientSocket << std::endl;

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

                std::cout << "Client " << clientSocket
                          << ": " << message << std::endl;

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
                        std::cerr << "Send failed\n";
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
            std::cout << "Client disconnected: "
                      << clientSocket << std::endl;
            break;

        } else {
            std::cerr << "Receive failed\n";
            break;
        }
    }

    close(clientSocket);
}

int main() {
    int serverSocket = socket(AF_INET, SOCK_STREAM, 0);

    if (serverSocket == -1) {
        std::cerr << "Failed to create socket\n";
        return 1;
    }

    std::cout << "Socket created\n";

    sockaddr_in serverAddress{};

    serverAddress.sin_family = AF_INET;
    serverAddress.sin_port = htons(8080);
    serverAddress.sin_addr.s_addr = INADDR_ANY;

    if (bind(serverSocket,
             reinterpret_cast<sockaddr*>(&serverAddress),
             sizeof(serverAddress)) == -1) {
        std::cerr << "Bind failed\n";
        close(serverSocket);
        return 1;
    }

    std::cout << "Socket bound to port 8080\n";

    if (listen(serverSocket, 5) == -1) {
        std::cerr << "Listen failed\n";
        close(serverSocket);
        return 1;
    }

    while (true) {
        std::cout << "Waiting for connections...\n";

        int clientSocket = accept(
            serverSocket,
            nullptr,
            nullptr
        );

        if (clientSocket == -1) {
            std::cerr << "Connection failed\n";
            break;
        }

        std::thread clientThread(handleClient, clientSocket);

        clientThread.detach();
    }

    close(serverSocket);

    return 0;
}
