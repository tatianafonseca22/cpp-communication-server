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

    while (true) {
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

        ssize_t bytesSent = send(clientSocket,
                                 message.c_str(),
                                 message.size(),
                                 MSG_NOSIGNAL);

        if (bytesSent == -1) {
            std::cerr << "Send failed\n";
            break;
        }

        std::cout << "Bytes sent: " << bytesSent << std::endl;

        char buffer[1024] = {};

        ssize_t bytesReceived = recv(clientSocket,
                                     buffer,
                                     sizeof(buffer) - 1,
                                     0);

        if (bytesReceived > 0) {
            std::cout << "Server: " << buffer << std::endl;

        } else if (bytesReceived == 0) {
            std::cout << "Server disconnected\n";
            break;

        } else {
            std::cerr << "Receive failed\n";
            break;
        }
    }

    close(clientSocket);

    std::cout << "Connection closed\n";

    return 0;
}