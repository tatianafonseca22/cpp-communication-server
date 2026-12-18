#include <iostream>
#include <sys/socket.h>
#include <unistd.h>

int main() {
    int clientSocket = socket(AF_INET, SOCK_STREAM, 0);

    if (clientSocket == -1) {
        std::cerr << "Failed to create socket\n";
        return 1;
    }

    std::cout << "Client socket created\n";

    close(clientSocket);

    return 0;
}