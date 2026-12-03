#include <arpa/inet.h>  // htons, htonl, ntohs, inet_ntop
#include <netinet/in.h> // sockaddr_in, INADDR_LOOPBACK, INET_ADDRSTRLEN
#include <sys/socket.h> // socket, setsockopt, bind, listen, accept, recv, send
                        // AF_INET, SOCK_STREAM, SOL_SOCKET, SO_REUSEADDR, SOMAXCONN
#include <unistd.h>     // close

#include <cstdint> // uint16_t
#include <cstdio>  // std::perror
#include <iostream>

constexpr uint16_t kPort = 9000;

// Sends back everything the client sends.
// Returns when the client closes the connection or an error happens.
void EchoUntilClosed(int clientFd)
{
    char buffer[4096];
    while (true)
    {
        // recv() blocks until data arrives.
        // It returns the number of bytes received.
        // It returns 0 when the client closed the connection, and -1 on error.
        ssize_t received = recv(clientFd, buffer, sizeof(buffer), 0);
        if (received == 0)
        {
            std::cout << "Client disconnected (fd " << clientFd << ")\n";
            return;
        }
        if (received < 0)
        {
            std::perror("recv");
            return;
        }

        // Send the same bytes back.
        // On a blocking socket, send() waits until all bytes are in the kernel's send buffer.
        if (send(clientFd, buffer, static_cast<size_t>(received), 0) < 0)
        {
            std::perror("send");
            return;
        }
    }
}

int main()
{
    int listenFd = socket(AF_INET, SOCK_STREAM, 0); // IPv4 + TCP
    if (listenFd < 0)
    {
        std::perror("socket"); // Prints "socket: <reason>". The reason comes from errno.
        return 1;
    }

    // After a restart, old connections can stay in TIME_WAIT for about 30 s.
    // They still hold port 9000, so bind() fails with "Address already in use".
    // SO_REUSEADDR lets bind() work anyway. Set it before bind().
    int reuse = 1;
    if (setsockopt(listenFd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0)
    {
        std::perror("setsockopt");
        close(listenFd);
        return 1;
    }

    // Address: 127.0.0.1 (loopback), port 9000.
    // Only programs on this computer can connect.
    // The network uses big-endian byte order. htons and htonl convert the numbers.
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(kPort);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    if (bind(listenFd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0)
    {
        std::perror("bind");
        close(listenFd);
        return 1;
    }

    // Now this socket only takes new connections.
    // The backlog is how many new connections can wait for accept().
    // SOMAXCONN is the system maximum (128 on macOS).
    if (listen(listenFd, SOMAXCONN) < 0)
    {
        std::perror("listen");
        close(listenFd);
        return 1;
    }
    std::cout << "Listening on 127.0.0.1:" << kPort << " (fd " << listenFd << ")\n";

    // Serve clients one at a time, forever. Stop the server with Ctrl+C.
    // While one client is connected, new clients wait in the backlog.
    while (true)
    {
        // Wait here until a client connects. This call blocks.
        // accept() returns a new fd for this client only.
        // It also fills clientAddr with the client's IP and port.
        sockaddr_in clientAddr{};
        socklen_t clientAddrLen = sizeof(clientAddr);
        int clientFd = accept(listenFd, reinterpret_cast<sockaddr*>(&clientAddr), &clientAddrLen);
        if (clientFd < 0)
        {
            // Only this connection failed. Keep serving others.
            std::perror("accept");
            continue;
        }

        // inet_ntop turns the 4-byte address into text, like "127.0.0.1".
        char ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &clientAddr.sin_addr, ip, sizeof(ip));
        std::cout << "Client connected: " << ip << ':' << ntohs(clientAddr.sin_port)
                  << " (fd " << clientFd << ")\n";

        EchoUntilClosed(clientFd);
        close(clientFd);
    }
}
