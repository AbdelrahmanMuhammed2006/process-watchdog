#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <stdio.h>
#include "health.h"

int health_check_tcp(const char *host, int port, int timeout_ms) {
    WSADATA wsa;
    int connect_result, socket_error = 0, error_size = sizeof(socket_error);
    int success = 0;
    if (!host || port < 1 || port > 65535 || timeout_ms < 0) return 0;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        return 0;
    }

    SOCKET sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock == INVALID_SOCKET) {
        WSACleanup();
        return 0;
    }

    u_long mode = 1;
    if (ioctlsocket(sock, FIONBIO, &mode) == SOCKET_ERROR) {
        closesocket(sock);
        WSACleanup();
        return 0;
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons((u_short)port);
    addr.sin_addr.s_addr = inet_addr(host);

    if (addr.sin_addr.s_addr == INADDR_NONE) {
        struct hostent *he = gethostbyname(host);
        if (!he) {
            closesocket(sock);
            WSACleanup();
            return 0;
        }
        memcpy(&addr.sin_addr, he->h_addr_list[0], he->h_length);
    }

    connect_result = connect(sock, (struct sockaddr *)&addr, sizeof(addr));
    if (connect_result == SOCKET_ERROR && WSAGetLastError() != WSAEWOULDBLOCK) {
        closesocket(sock);
        WSACleanup();
        return 0;
    }

    fd_set writefds;
    fd_set exceptfds;
    FD_ZERO(&writefds);
    FD_ZERO(&exceptfds);
    FD_SET(sock, &writefds);
    FD_SET(sock, &exceptfds);

    struct timeval tv;
    tv.tv_sec = timeout_ms / 1000;
    tv.tv_usec = (timeout_ms % 1000) * 1000;

    if (select(0, NULL, &writefds, &exceptfds, &tv) > 0 &&
        FD_ISSET(sock, &writefds) && !FD_ISSET(sock, &exceptfds) &&
        getsockopt(sock, SOL_SOCKET, SO_ERROR, (char *)&socket_error, &error_size) == 0 &&
        socket_error == 0) success = 1;

    closesocket(sock);
    WSACleanup();

    return success;
}
