
#include <iostream>
#include <string>
#include <sys/socket.h>
#include <unistd.h>
#include <netinet/in.h>
#include <arpa/inet.h>

int main() {
    int clientSocket = socket(AF_INET, SOCK_STREAM, 0);

    if (clientSocket == -1) {
        std::cerr << "Failed to create socket\n";
        return 1;
    }

    std::cout << "Client socket created\n";

    sockaddr_in serverAddress{};

    serverAddress.sin_family = AF_INET;
    serverAddress.sin_port = htons(8080);

    if (inet_pton(AF_INET, "127.0.0.1",
                  &serverAddress.sin_addr) != 1) {
        std::cerr << "Invalid server address\n";
        close(clientSocket);
        return 1;
    }

    if (connect(clientSocket,
                reinterpret_cast<sockaddr*>(&serverAddress),
                sizeof(serverAddress)) == -1) {
        std::cerr << "Connection failed\n";
        close(clientSocket);
        return 1;
    }

    std::cout << "Connected to server\n";
    std::cout << "Type 'exit' to disconnect\n";

    std::string pendingData;
    bool connected = true;

    while (connected) {
        std::string message;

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

        message += '\n';

        size_t totalSent = 0;

        while (totalSent < message.size()) {
            ssize_t bytesSent = send(
                clientSocket,
                message.data() + totalSent,
                message.size() - totalSent,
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

        std::cout << "Bytes sent: " << totalSent << std::endl;

        size_t position;

        while ((position = pendingData.find('\n'))
               == std::string::npos) {

            char buffer[1024];

            ssize_t bytesReceived = recv(
                clientSocket,
                buffer,
                sizeof(buffer),
                0
            );

            if (bytesReceived > 0) {
                pendingData.append(buffer, bytesReceived);

            } else if (bytesReceived == 0) {
                std::cout << "Server disconnected\n";
                connected = false;
                break;

            } else {
                std::cerr << "Receive failed\n";
                connected = false;
                break;
            }
        }

        if (!connected) {
            break;
        }

        std::string response =
            pendingData.substr(0, position);

        pendingData.erase(0, position + 1);

        std::cout << "Server: " << response << std::endl;
    }

    close(clientSocket);

    std::cout << "Connection closed\n";

    return 0;
}
