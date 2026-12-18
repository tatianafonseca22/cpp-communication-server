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

    std::string message;

    std::cout << "Enter message: ";
    std::getline(std::cin, message);

    ssize_t bytesSent = send(clientSocket,
                             message.c_str(),
                             message.size(),
                             MSG_NOSIGNAL);

    if (bytesSent == -1) {
        std::cerr << "Send failed\n";
        close(clientSocket);
        return 1;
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
} else {
    std::cerr << "Receive failed\n";
}

    close(clientSocket);

    return 0;
}