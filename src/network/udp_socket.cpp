#include "network/udp_socket.h"
#include <iostream>
#include <cstring>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#define INVALID_SOCKET (~0ULL)
#define SOCKET_ERROR (-1)
typedef int SOCKET;
#endif

namespace audiostream::network {

UdpSocket::UdpSocket(std::shared_ptr<logger::Logger> logger)
    : logger_(std::move(logger)) {
#ifdef _WIN32
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) == 0) {
        wsa_initialized_ = true;
    } else {
        if (logger_) logger_->Error("[UdpSocket] WSAStartup failed.");
    }
#endif
}

UdpSocket::~UdpSocket() {
    Close();
#ifdef _WIN32
    if (wsa_initialized_) {
        WSACleanup();
        wsa_initialized_ = false;
    }
#endif
}

bool UdpSocket::Initialize(uint16_t port, const std::string& bindAddress) {
    Close();

    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) {
        if (logger_) logger_->Error("[UdpSocket] Failed to create UDP socket.");
        return false;
    }

    socket_handle_ = static_cast<uint64_t>(s);

    // Allow socket reuse
    int reuse = 1;
    setsockopt(static_cast<SOCKET>(socket_handle_), SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port   = htons(port);

    if (bindAddress.empty() || bindAddress == "0.0.0.0") {
        addr.sin_addr.s_addr = INADDR_ANY;
    } else {
        inet_pton(AF_INET, bindAddress.c_str(), &addr.sin_addr);
    }

    if (bind(static_cast<SOCKET>(socket_handle_), reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        if (logger_) logger_->Error("[UdpSocket] Failed to bind socket to port " + std::to_string(port));
        Close();
        return false;
    }

    bound_port_ = port;
    isOpen_     = true;

    // Set non-blocking mode by default for smooth IO loop handling
    SetNonBlocking(true);
    SetSendBufferSize(262144); // 256 KB send buffer
    SetReceiveBufferSize(262144); // 256 KB receive buffer

    if (logger_) {
        logger_->Info("[UdpSocket] Socket bound successfully to " + bindAddress + ":" + std::to_string(port));
    }
    return true;
}

bool UdpSocket::SendTo(const std::string& destIp, uint16_t destPort, const uint8_t* data, size_t size) {
    if (!isOpen_ || socket_handle_ == ~0ULL || !data || size == 0) {
        return false;
    }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port   = htons(destPort);
    inet_pton(AF_INET, destIp.c_str(), &addr.sin_addr);

    int sentBytes = sendto(static_cast<SOCKET>(socket_handle_),
                           reinterpret_cast<const char*>(data),
                           static_cast<int>(size),
                           0,
                           reinterpret_cast<sockaddr*>(&addr),
                           sizeof(addr));

    return sentBytes == static_cast<int>(size);
}

int UdpSocket::ReceiveFrom(std::string& outSenderIp, uint16_t& outSenderPort, uint8_t* buffer, size_t maxLen) {
    if (!isOpen_ || socket_handle_ == ~0ULL || !buffer || maxLen == 0) {
        return -1;
    }

    sockaddr_in senderAddr{};
    socklen_t addrLen = sizeof(senderAddr);

    int bytesRead = recvfrom(static_cast<SOCKET>(socket_handle_),
                             reinterpret_cast<char*>(buffer),
                             static_cast<int>(maxLen),
                             0,
                             reinterpret_cast<sockaddr*>(&senderAddr),
                             &addrLen);

    if (bytesRead > 0) {
        char ipBuf[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &senderAddr.sin_addr, ipBuf, sizeof(ipBuf));
        outSenderIp   = ipBuf;
        outSenderPort = ntohs(senderAddr.sin_port);
        return bytesRead;
    }

    return -1;
}

bool UdpSocket::SetNonBlocking(bool nonBlocking) {
    if (socket_handle_ == ~0ULL) return false;
#ifdef _WIN32
    u_long mode = nonBlocking ? 1 : 0;
    return ioctlsocket(static_cast<SOCKET>(socket_handle_), FIONBIO, &mode) == 0;
#else
    int flags = fcntl(static_cast<int>(socket_handle_), F_GETFL, 0);
    if (flags == -1) return false;
    flags = nonBlocking ? (flags | O_NONBLOCK) : (flags & ~O_NONBLOCK);
    return fcntl(static_cast<int>(socket_handle_), F_SETFL, flags) == 0;
#endif
}

bool UdpSocket::SetSendBufferSize(int sizeBytes) {
    if (socket_handle_ == ~0ULL) return false;
    return setsockopt(static_cast<SOCKET>(socket_handle_), SOL_SOCKET, SO_SNDBUF, reinterpret_cast<const char*>(&sizeBytes), sizeof(sizeBytes)) == 0;
}

bool UdpSocket::SetReceiveBufferSize(int sizeBytes) {
    if (socket_handle_ == ~0ULL) return false;
    return setsockopt(static_cast<SOCKET>(socket_handle_), SOL_SOCKET, SO_RCVBUF, reinterpret_cast<const char*>(&sizeBytes), sizeof(sizeBytes)) == 0;
}

void UdpSocket::Close() {
    if (socket_handle_ != ~0ULL) {
#ifdef _WIN32
        closesocket(static_cast<SOCKET>(socket_handle_));
#else
        close(static_cast<int>(socket_handle_));
#endif
        socket_handle_ = ~0ULL;
    }
    isOpen_ = false;
}

std::vector<std::string> UdpSocket::GetLocalIPAddresses() {
    std::vector<std::string> ips;
#ifdef _WIN32
    ULONG flags = GAA_FLAG_INCLUDE_PREFIX;
    ULONG bufSize = 15000;
    PIP_ADAPTER_ADDRESSES pAddresses = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(malloc(bufSize));

    if (GetAdaptersAddresses(AF_INET, flags, nullptr, pAddresses, &bufSize) == ERROR_BUFFER_OVERFLOW) {
        free(pAddresses);
        pAddresses = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(malloc(bufSize));
    }

    if (GetAdaptersAddresses(AF_INET, flags, nullptr, pAddresses, &bufSize) == NO_ERROR) {
        for (PIP_ADAPTER_ADDRESSES pCurr = pAddresses; pCurr; pCurr = pCurr->Next) {
            if (pCurr->OperStatus != IfOperStatusUp) continue;
            if (pCurr->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;

            for (PIP_ADAPTER_UNICAST_ADDRESS pUnicast = pCurr->FirstUnicastAddress; pUnicast; pUnicast = pUnicast->Next) {
                if (pUnicast->Address.lpSockaddr->sa_family == AF_INET) {
                    auto* sockaddr_ipv4 = reinterpret_cast<sockaddr_in*>(pUnicast->Address.lpSockaddr);
                    char ipStr[INET_ADDRSTRLEN];
                    inet_ntop(AF_INET, &(sockaddr_ipv4->sin_addr), ipStr, sizeof(ipStr));
                    ips.push_back(ipStr);
                }
            }
        }
    }
    if (pAddresses) free(pAddresses);
#endif

    if (ips.empty()) {
        ips.push_back("127.0.0.1");
    }
    return ips;
}

} // namespace audiostream::network
