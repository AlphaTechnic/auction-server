#include <arpa/inet.h>  // htons, htonl
#include <netinet/in.h> // sockaddr_in, INADDR_LOOPBACK
#include <sys/socket.h> // socket, connect, send, recv
                        // AF_INET, SOCK_STREAM
#include <unistd.h>     // close

#include <cstdint> // uint16_t
#include <cstdio>  // std::perror
#include <iostream>
#include <string>

constexpr uint16_t kPort = 9000;

int main()
{
    int fd = socket(AF_INET, SOCK_STREAM, 0); // IPv4 + TCP
    if (fd < 0)
    {
        std::perror("socket");
        return 1;
    }

    // The server's address: 127.0.0.1 (loopback), port 9000.
    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(kPort);
    serverAddr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    // connect() blocks until the connection to the server is ready.
    // The OS picks a free local port for this socket.
    if (connect(fd, reinterpret_cast<sockaddr*>(&serverAddr), sizeof(serverAddr)) < 0)
    {
        std::perror("connect");
        close(fd);
        return 1;
    }
    std::cout << "Connected to 127.0.0.1:" << kPort << " (fd " << fd << ")\n";

    // Read one line from the keyboard (stdin).
    // getline() returns false when there is no more input (for example, Ctrl+D).
    std::string line;
    if (!std::getline(std::cin, line))
    {
        close(fd);
        return 0;
    }
    line += '\n'; // getline() removes the newline. Put it back, like nc does.

    if (send(fd, line.data(), line.size(), 0) < 0)
    {
        std::perror("send");
        close(fd);
        return 1;
    }

    // TCP is a byte stream. The reply can arrive in several pieces.
    // The echo server sends back the same bytes.
    // So keep calling recv() until we have as many bytes as we sent.
    std::string reply;
    char buffer[4096];
    while (reply.size() < line.size())
    {
        ssize_t received = recv(fd, buffer, sizeof(buffer), 0);
        if (received < 0)
        {
            std::perror("recv");
            close(fd);
            return 1;
        }
        if (received == 0)
        {
            std::cout << "Server closed the connection\n";
            close(fd);
            return 1;
        }
        reply.append(buffer, static_cast<size_t>(received)); // Copies exactly 'received' bytes.
    }
    std::cout << "Reply: " << reply;

    close(fd);
    return 0;
}
