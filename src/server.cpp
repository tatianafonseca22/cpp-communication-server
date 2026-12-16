#include <iostream>
#include <sys/socket.h>
#include <unistd.h>
#include <netinet/in.h>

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

std::cout << "Waiting for connections...\n";

int clientSocket = accept(serverSocket, nullptr, nullptr);

if (clientSocket == -1) {
    std::cerr << "Connection failed\n";
    close(serverSocket);
    return 1;
}

std::cout << "Client connected\n";

close(clientSocket);

    close(serverSocket);
    return 0;
}