
#include <iostream>
#include <string>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>

constexpr int UDP_PORT = 8081;

int main() {
    int clientSocket = socket(AF_INET, SOCK_DGRAM, 0);

    if (clientSocket == -1) {
        std::cerr << "Failed to create UDP socket\n";
        return 1;
    }

    sockaddr_in serverAddress{};

    serverAddress.sin_family = AF_INET;
    serverAddress.sin_port = htons(UDP_PORT);

    if (inet_pton(
        AF_INET,
        "127.0.0.1",
        &serverAddress.sin_addr
    ) != 1) {
        std::cerr << "Invalid server address\n";
        close(clientSocket);
        return 1;
    }

    std::cout << "UDP telemetry client started\n";
    std::cout << "Type exit to quit\n";

    std::string message;

    while (true) {
        std::cout << "Enter telemetry: ";

        if (!std::getline(std::cin, message)) {
            break;
        }

        if (message == "exit") {
            break;
        }

        if (message.empty()) {
            continue;
        }

        if (message.size() > 1024) {
            std::cerr << "Message exceeds 1024 bytes\n";
            continue;
        }

        ssize_t bytesSent = sendto(
            clientSocket,
            message.data(),
            message.size(),
            0,
            reinterpret_cast<sockaddr*>(&serverAddress),
            sizeof(serverAddress)
        );

        if (bytesSent == -1) {
            std::cerr << "Failed to send datagram\n";
            continue;
        }

        std::cout << "Bytes sent: "
                  << bytesSent << std::endl;
    }

    close(clientSocket);

    std::cout << "UDP client stopped\n";

    return 0;
}
